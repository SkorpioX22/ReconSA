import test from "node:test";
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import {
  APPLICATION_BYTES, BASE, FLASH_BYTES, PAGE, DfuSession,
  checkLayout, checkReadback, fetchFirmware, pagePlan, parseFunctionalDescriptor,
} from "../flasher/dfuse.mjs";

test("rejects other STM32 flash layouts and rounds up only within application flash", () => {
  assert.doesNotThrow(() => checkLayout("@Internal Flash  /0x08000000/128*0002Kg"));
  for (const layout of ["@Option Bytes /0x1FFFF800/01*016 e", "@Internal Flash /0x08000000/64*2Kg", null]) {
    assert.throws(() => checkLayout(layout), /layout/i);
  }
  assert.deepEqual(pagePlan(PAGE + 4), [BASE, BASE + PAGE]);
  assert.equal(pagePlan(APPLICATION_BYTES).at(-1), BASE + APPLICATION_BYTES - PAGE);
  assert.throws(() => pagePlan(APPLICATION_BYTES + 4), /application/i);
});

test("recognizes only a readable and writable DfuSe descriptor on alt 0", () => {
  const bytes = Uint8Array.of(9, 2, 27, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 0, 0xfe, 1, 2, 5, 9, 0x21, 3, 0, 0, 0, 8, 0x1a, 1);
  assert.deepEqual(parseFunctionalDescriptor(new DataView(bytes.buffer), 0), { transfer: 2048, nameIndex: 5 });
  const wrong = bytes.slice();
  wrong[20] = 1;
  assert.throws(() => parseFunctionalDescriptor(new DataView(wrong.buffer), 0), /read/i);
  assert.throws(() => parseFunctionalDescriptor(new DataView(bytes.buffer, 0, 26), 0), /descriptor/i);
  const alternateBeforeFunctional = Uint8Array.of(
    ...bytes.slice(0, 18), 9, 4, 0, 1, 0, 0xfe, 1, 2, 6, ...bytes.slice(18));
  alternateBeforeFunctional[2] = alternateBeforeFunctional.length;
  assert.deepEqual(parseFunctionalDescriptor(new DataView(alternateBeforeFunctional.buffer), 0),
    { transfer: 2048, nameIndex: 5 });
});

test("loads only the pinned release image and rejects altered bytes", async () => {
  const binary = await readFile(new URL("../flasher/ReconSA-ZS406-2.3.bin", import.meta.url));
  const load = bytes => fetchFirmware(async () => new Response(bytes));
  assert.equal((await load(binary)).length, 235316);
  const modified = Uint8Array.from(binary);
  modified[100] ^= 1;
  await assert.rejects(load(modified), /SHA-256/);
});

test("loads the experimental ZS405 image only for the ZS405 selection", async () => {
  const name = "ReconSA-ZS405-V0.4.5.1-2.3-exp1.bin";
  const binary = await readFile(new URL(`../flasher/${name}`, import.meta.url));
  const selected = await fetchFirmware(async url => {
    assert.equal(url.pathname.split("/").at(-1), name);
    return new Response(binary);
  }, "zs405");
  assert.deepEqual(selected, Uint8Array.from(binary));
  await assert.rejects(fetchFirmware(async () => new Response(binary), "zs406"), /size/);
  await assert.rejects(fetchFirmware(async () => assert.fail("Unexpected download"), ""), /board/i);
  binary[100] ^= 1;
  await assert.rejects(fetchFirmware(async () => new Response(binary), "zs405"), /SHA-256/);
});

test("pins the ZS407 image and keeps every erase below stock settings", async () => {
  const name = "ReconSA-ZS407-V0.5.4-2.3-exp1.bin";
  const binary = await readFile(new URL(`../flasher/${name}`, import.meta.url));
  const image = await fetchFirmware(async url => {
    assert.equal(url.pathname.split("/").at(-1), name);
    return new Response(binary);
  }, "zs407");
  assert.deepEqual(image, Uint8Array.from(binary));
  assert.ok(pagePlan(image.length).at(-1) + PAGE <= BASE + APPLICATION_BYTES);
  await assert.rejects(fetchFirmware(async () => new Response(binary), "zs406"), /size/);
  binary[100] ^= 1;
  await assert.rejects(fetchFirmware(async () => new Response(binary), "zs407"), /SHA-256/);
});

test("readback rejects changed firmware, erased padding, or data above the erase span", () => {
  const backup = new Uint8Array(FLASH_BYTES).fill(0xa5);
  const image = new Uint8Array(PAGE + 4).fill(0x42);
  const after = backup.slice();
  after.fill(0xff, 0, 2 * PAGE);
  after.set(image);
  assert.doesNotThrow(() => checkReadback(image, backup, after));
  for (const offset of [1, PAGE + 4, PAGE * 2, APPLICATION_BYTES]) {
    const corrupted = after.slice();
    corrupted[offset] ^= 1;
    assert.throws(() => checkReadback(image, backup, corrupted), /readback/i);
  }
});

test("DfuSe writes addressed application pages and reads back without manifestation", async () => {
  const memory = new Uint8Array(FLASH_BYTES).fill(0x31);
  const erases = [];
  let state = 2, address = BASE;
  const device = {
    async controlTransferOut({ request, value }, bytes) {
      if (request === 6) {
        state = 2;
      } else {
        assert.equal(request, 1);
        assert.ok(bytes.length, "must not manifest/reboot before verification");
        if (value === 0) {
          const target = new DataView(bytes.buffer, bytes.byteOffset).getUint32(1, true);
          if (bytes[0] === 0x21) address = target;
          else {
            assert.equal(bytes[0], 0x41);
            erases.push(target);
            memory.fill(0xff, target - BASE, target - BASE + PAGE);
          }
        } else {
          assert.equal(value, 2);
          memory.set(bytes, address - BASE);
        }
        state = 5;
      }
      return { status: "ok", bytesWritten: bytes.length };
    },
    async controlTransferIn({ request, value }, length) {
      let bytes;
      if (request === 5) bytes = Uint8Array.of(state);
      else if (request === 3) bytes = Uint8Array.of(0, 0, 0, 0, state, 0);
      else {
        assert.equal(request, 2);
        const offset = address - BASE + (value - 2) * PAGE;
        bytes = memory.slice(offset, offset + length);
        state = 9;
      }
      return { status: "ok", data: new DataView(bytes.buffer) };
    },
  };
  const session = new DfuSession(device, 0, PAGE);
  const before = await session.readFlash();
  assert.deepEqual(before, memory);
  const image = new Uint8Array(PAGE + 4).fill(0x50);
  await session.program(image);
  assert.deepEqual(erases, [BASE, BASE + PAGE]);
  checkReadback(image, before, await session.readFlash());
});
