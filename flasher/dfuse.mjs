// STM32 DfuSe transport (ST AN3156). Deliberately no mass erase, option-byte
// access, address picker, or manifestation/reset command.
export const BASE = 0x08000000;
export const FLASH_BYTES = 0x40000;
export const APPLICATION_BYTES = 0x3c000;
export const PAGE = 2048;
export const USB_FILTER = { vendorId: 0x0483, productId: 0xdf11 };
export const RELEASES = {
  zs406: {
    revision: "ZS406 V0.4.6",
    version: "2.3",
    guide: "install.md",
    name: "ReconSA-ZS406-2.3.bin",
    bytes: 235316,
    sha256: "b61f9b60735b9cf11547ad3408abfe69a4ad0e79e2096192c18a0c575af12dad",
  },
  zs405: {
    revision: "ZS405 V0.4.5.1",
    version: "2.3",
    guide: "install-zs405.md",
    name: "ReconSA-ZS405-V0.4.5.1-2.3-exp1.bin",
    bytes: 235364,
    sha256: "ad7d7f46050f3f69d5cef50d3f00c01f7bf14d3f683468e944877899a50d0703",
  },
  zs407: {
    revision: "ZS407 V0.5.4",
    version: "2.3 Experimental",
    guide: "install-zs407.md",
    name: "ReconSA-ZS407-V0.5.4-2.3-exp1.bin",
    bytes: 235340,
    sha256: "3a5d05c66dcd95f8992418e41cfb6ff54bb1755926c5589b856e0388f7c2c857",
  },
};

const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
const request = { DOWNLOAD: 1, UPLOAD: 2, STATUS: 3, CLEAR: 4, STATE: 5, ABORT: 6 };
const state = { IDLE: 2, SYNC: 3, BUSY: 4, DOWNLOAD: 5, UPLOAD: 9, ERROR: 10 };

export function checkLayout(name) {
  if (!/^@Internal Flash\s*\/0x08000000\s*\/\s*0*128\s*\*\s*0*2\s*Kg\s*$/i.test(name ?? "")) {
    throw new Error("Unexpected internal flash layout. Use the USB installation guide.");
  }
}

export function pagePlan(length) {
  if (!Number.isInteger(length) || length < 8 || length > APPLICATION_BYTES || length % 4) {
    throw new Error("Image does not fit the application flash.");
  }
  return Array.from({ length: Math.ceil(length / PAGE) }, (_, page) => BASE + page * PAGE);
}

export function checkReadback(image, backup, after) {
  const end = pagePlan(image.length).length * PAGE;
  if (backup.length !== FLASH_BYTES || after.length !== FLASH_BYTES) {
    throw new Error("Readback was incomplete.");
  }
  for (let i = 0; i < FLASH_BYTES; i++) {
    const expected = i < image.length ? image[i] : i < end ? 0xff : backup[i];
    if (after[i] !== expected) {
      throw new Error(`Readback differs at flash offset 0x${i.toString(16)}.`);
    }
  }
}

export async function fetchFirmware(fetcher = fetch, board = "zs406") {
  if (!Object.hasOwn(RELEASES, board)) throw new Error("Select a supported board.");
  const release = RELEASES[board];
  const response = await fetcher(new URL(release.name, import.meta.url), { cache: "no-cache" });
  if (!response.ok) throw new Error("Could not load the pinned release image.");
  const image = new Uint8Array(await response.arrayBuffer());
  if (image.length !== release.bytes) throw new Error("Firmware size does not match the release.");
  const digest = await crypto.subtle.digest("SHA-256", image);
  const hex = Array.from(new Uint8Array(digest), byte => byte.toString(16).padStart(2, "0")).join("");
  if (hex !== release.sha256) throw new Error("The firmware SHA-256 does not match the release.");
  const vectors = new DataView(image.buffer);
  const stack = vectors.getUint32(0, true);
  const reset = vectors.getUint32(4, true);
  if (stack !== 0x20000200 || !(reset & 1) || reset <= BASE || reset >= BASE + image.length) {
    throw new Error("The firmware does not have the expected STM32 application vectors.");
  }
  pagePlan(image.length);
  return image;
}

export function parseFunctionalDescriptor(bytes, number) {
  if (bytes.byteLength < 9 || bytes.getUint8(1) !== 2 ||
      bytes.getUint16(2, true) !== bytes.byteLength) {
    throw new Error("Incomplete USB configuration descriptor.");
  }
  let nameIndex = null, onDfuInterface = false;
  for (let offset = 0; offset + 2 <= bytes.byteLength;) {
    const length = bytes.getUint8(offset);
    const type = bytes.getUint8(offset + 1);
    if (length < 2 || offset + length > bytes.byteLength) break;
    if (type === 4 && length >= 9) {
      onDfuInterface = bytes.getUint8(offset + 2) === number &&
        bytes.getUint8(offset + 5) === 0xfe && bytes.getUint8(offset + 6) === 1 &&
        bytes.getUint8(offset + 7) === 2;
      if (onDfuInterface && bytes.getUint8(offset + 3) === 0) nameIndex = bytes.getUint8(offset + 8);
    }
    if (type === 0x21 && length >= 9 && onDfuInterface && nameIndex !== null) {
      if ((bytes.getUint8(offset + 2) & 3) !== 3) {
        throw new Error("The selected DFU interface does not support both reading and writing.");
      }
      const transfer = bytes.getUint16(offset + 5, true);
      if (bytes.getUint16(offset + 7, true) !== 0x011a ||
          ![256, 512, 1024, 2048].includes(transfer)) {
        throw new Error("Unsupported DfuSe version or transfer size.");
      }
      return { transfer, nameIndex };
    }
    offset += length;
  }
  throw new Error("DFU functional descriptor for internal flash was not found.");
}

// A stalled control operation may still be pending in the OS. Treat a timeout
// as fatal for this session and require a physical reconnect before trying again.
async function usbResult(operation, length, key) {
  let timer;
  try {
    const result = await Promise.race([
      operation,
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(new Error("USB request timed out. Unplug and reconnect before retrying.")), 15000);
      }),
    ]);
    const size = key === "data" ? result.data?.byteLength : result.bytesWritten;
    if (result.status !== "ok" || size !== length) throw new Error("USB transfer stalled or was incomplete.");
    return result[key];
  } finally {
    clearTimeout(timer);
  }
}

async function descriptor(device, type, index, length, language = 0) {
  return usbResult(device.controlTransferIn({
    requestType: "standard", recipient: "device", request: 6, value: type * 256 + index, index: language,
  }, length), length, "data");
}

export async function openDfu(device) {
  if (device.vendorId !== USB_FILTER.vendorId || device.productId !== USB_FILTER.productId) {
    throw new Error("Choose the STM32 DFU device.");
  }
  await device.open();
  try {
    if (!device.configuration) await device.selectConfiguration(1);
    if (device.configuration.configurationValue !== 1) throw new Error("Unexpected USB configuration.");
    const intf = device.configuration.interfaces.find(item => item.alternates.some(alt =>
      alt.alternateSetting === 0 && alt.interfaceClass === 0xfe && alt.interfaceSubclass === 1 &&
      alt.interfaceProtocol === 2));
    if (!intf) throw new Error("No STM32 DFU bootloader interface found. Check the black-screen step.");
    const alt = intf.alternates.find(item => item.alternateSetting === 0);
    const header = await descriptor(device, 2, 0, 9);
    const total = header.getUint16(2, true);
    if (total < 27 || total > 4096) throw new Error("Unexpected USB descriptor size.");
    const { transfer, nameIndex } = parseFunctionalDescriptor(await descriptor(device, 2, 0, total), intf.interfaceNumber);
    let name = alt.interfaceName;
    if (!name && nameIndex) {
      const languageHeader = await descriptor(device, 3, 0, 2);
      const languages = await descriptor(device, 3, 0, languageHeader.getUint8(0));
      const language = languages.getUint16(2, true);
      const nameHeader = await descriptor(device, 3, nameIndex, 2, language);
      const nameBytes = await descriptor(device, 3, nameIndex, nameHeader.getUint8(0), language);
      name = new TextDecoder("utf-16le").decode(new Uint8Array(nameBytes.buffer, nameBytes.byteOffset + 2, nameBytes.byteLength - 2));
    }
    checkLayout(name);
    await device.claimInterface(intf.interfaceNumber);
    await device.selectAlternateInterface(intf.interfaceNumber, 0);
    const session = new DfuSession(device, intf.interfaceNumber, transfer);
    await session.idle();
    return session;
  } catch (error) {
    void device.close().catch(() => {});
    throw error;
  }
}

export class DfuSession {
  constructor(device, number, transfer) {
    this.device = device;
    this.number = number;
    this.transfer = transfer;
  }

  setup(requestCode, value) {
    return { requestType: "class", recipient: "interface", request: requestCode, value, index: this.number };
  }

  async receive(code, length, value = 0) {
    return usbResult(this.device.controlTransferIn(this.setup(code, value), length), length, "data");
  }

  async send(code, bytes = new Uint8Array(), value = 0) {
    await usbResult(this.device.controlTransferOut(this.setup(code, value), bytes), bytes.length, "bytesWritten");
  }

  async idle() {
    const before = (await this.receive(request.STATE, 1)).getUint8(0);
    if (before === state.IDLE) return;
    if (before === state.ERROR) await this.send(request.CLEAR);
    else if ([state.SYNC, state.DOWNLOAD, state.UPLOAD].includes(before)) await this.send(request.ABORT);
    else throw new Error(`DFU is not idle (state ${before}). Power-cycle back into DFU.`);
    if ((await this.receive(request.STATE, 1)).getUint8(0) !== state.IDLE) {
      throw new Error("Could not return the bootloader to idle.");
    }
  }

  async waitForDownload() {
    const deadline = Date.now() + 30000;
    while (Date.now() < deadline) {
      const status = await this.receive(request.STATUS, 6);
      const error = status.getUint8(0), current = status.getUint8(4);
      const wait = status.getUint8(1) + status.getUint8(2) * 256 + status.getUint8(3) * 65536;
      if (error) throw new Error(`Bootloader reported DFU status ${error}.`);
      if (current === state.DOWNLOAD) return;
      if (![state.SYNC, state.BUSY].includes(current) || Date.now() + wait >= deadline) break;
      await delay(Math.max(1, wait));
    }
    throw new Error("Bootloader did not finish the requested operation.");
  }

  async command(code, address) {
    const bytes = new Uint8Array(5);
    bytes[0] = code;
    new DataView(bytes.buffer).setUint32(1, address, true);
    await this.send(request.DOWNLOAD, bytes);
    await this.waitForDownload();
  }

  async readFlash(progress = () => {}) {
    await this.idle();
    await this.command(0x21, BASE);
    await this.idle();
    const flash = new Uint8Array(FLASH_BYTES);
    for (let offset = 0; offset < FLASH_BYTES; offset += this.transfer) {
      const result = await this.receive(request.UPLOAD, this.transfer, 2 + offset / this.transfer);
      flash.set(new Uint8Array(result.buffer, result.byteOffset, result.byteLength), offset);
      progress((offset + this.transfer) / FLASH_BYTES);
    }
    await this.idle();
    return flash;
  }

  async program(image, progress = () => {}) {
    const pages = pagePlan(image.length);
    await this.idle();
    for (let i = 0; i < pages.length; i++) {
      await this.command(0x41, pages[i]);
      progress("Erasing application pages", (i + 1) / pages.length);
    }
    for (let offset = 0; offset < image.length; offset += this.transfer) {
      const chunk = image.subarray(offset, offset + this.transfer);
      await this.command(0x21, BASE + offset);
      await this.send(request.DOWNLOAD, chunk, 2);
      await this.waitForDownload();
      progress("Writing firmware", (offset + chunk.length) / image.length);
    }
    await this.idle();
  }
}
