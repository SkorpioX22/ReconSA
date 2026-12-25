import { checkReadback, fetchFirmware, openDfu, RELEASES, USB_FILTER } from "./dfuse.mjs";

const get = id => document.getElementById(id);
const start = get("start"), wizard = get("wizard"), exit = get("close");
const board = get("board");
const lite = get("lite-panel");
const wizardTitle = get("wizard-title"), guide = get("tutorial"), panel = get("usb-panel");
const drawing = get("device"), previous = get("previous"), next = get("next"), review = get("review-guide");
const steps = [
  ["Turn it off", "Slide the power switch to Off."],
  ["Hold the jog wheel in", "Press it straight inward like a button. Don’t turn it."],
  ["Turn it on", "Keep the wheel pressed while switching on, then release it. The screen stays black."],
  ["Plug in USB-C", "Use a data cable. Next, choose STM32 BOOTLOADER in the USB dialog."],
];
let step = 0;

function showGuide(index) {
  const changedPanel = guide.hidden;
  guide.hidden = false;
  panel.hidden = true;
  wizardTitle.textContent = "Enter DFU mode";
  step = index;
  drawing.dataset.step = String(step + 1);
  drawing.querySelector("svg").setAttribute("viewBox", step === steps.length - 1 ? "60 190 990 350" : "60 -12 990 648");
  get("step-count").textContent = `${step + 1} of ${steps.length}`;
  get("step-title").textContent = steps[step][0];
  get("step-copy").textContent = steps[step][1];
  previous.disabled = step === 0;
  next.textContent = step === steps.length - 1 ? "Continue to flasher" : "Next";
  if (changedPanel) wizardTitle.focus();
}

function showUsb() {
  guide.hidden = true;
  panel.hidden = false;
  wizardTitle.textContent = `Flash ReconSA ${RELEASES[board.value].version}`;
  wizardTitle.focus();
}

const confirmBoard = get("revision"), connect = get("connect"), backupButton = get("backup");
const backupLink = get("save"), confirmSaved = get("saved"), flash = get("flash");
const status = get("status"), bar = get("progress");
const usb = window.isSecureContext ? navigator.usb : null;
let session, backup, backupUrl, blockedDevice;
let busy = false, writing = false, installed = false;

board.addEventListener("change", () => {
  const release = RELEASES[board.value];
  const isBasic = board.value === "basic";
  start.textContent = isBasic ? "Open ReconSA Lite" : "Flash ReconSA";
  installed = false;
  confirmBoard.checked = false;
  discardBackup();
  get("revision-name").textContent = release?.revision ?? "";
  const diagramNote = get("diagram-note");
  diagramNote.hidden = !release || board.value === "zs406";
  diagramNote.textContent = release ? `Illustration: Ultra+ ZS406. Follow the steps on your ${release.revision}.` : "";
  const help = `https://github.com/SkorpioX22/ReconSA/blob/main/docs/${isBasic ? "install-lite.md" : release?.guide ?? "install.md"}`;
  get("manual").href = help;
  get("usb-help").href = help;
  backupLink.download = `ReconSA-${board.value}-before-flash.bin`;
  message("Confirm your board to start.");
  controls();
});
start.addEventListener("click", () => {
  lite.hidden = board.value !== "basic";
  if (!lite.hidden) {
    guide.hidden = panel.hidden = true;
    wizardTitle.textContent = "ReconSA Lite (experimental)";
  } else if (session || installed) showUsb();
  else showGuide(0);
  wizard.showModal();
  wizardTitle.focus();
});
exit.addEventListener("click", () => { if (!busy) wizard.close(); });
wizard.addEventListener("cancel", event => { if (busy) event.preventDefault(); });
review.addEventListener("click", () => showGuide(0));
previous.addEventListener("click", () => showGuide(Math.max(0, step - 1)));
next.addEventListener("click", () => {
  if (step === steps.length - 1) showUsb();
  else showGuide(step + 1);
});

function message(text, error = false) {
  status.textContent = text;
  status.classList.toggle("bad", error);
}

function controls() {
  board.disabled = busy || Boolean(session);
  start.disabled = board.value !== "basic" && !Object.hasOwn(RELEASES, board.value);
  exit.disabled = busy;
  review.disabled = busy;
  confirmBoard.disabled = !usb || busy || Boolean(session);
  connect.disabled = !usb || busy || !confirmBoard.checked;
  connect.textContent = session ? "Disconnect" : "Connect DFU";
  backupButton.hidden = !session || installed;
  backupButton.disabled = busy || !session || installed;
  confirmSaved.closest("label").hidden = !session || !backup || installed;
  confirmSaved.disabled = busy || !session || !backup || installed;
  flash.hidden = !session || !backup || installed;
  flash.disabled = busy || !session || !backup || !confirmSaved.checked || installed;
}

function meter(label, fraction) {
  if (status.textContent !== label) message(label);
  bar.hidden = false;
  bar.value = fraction;
}

function discardBackup() {
  if (backupUrl) URL.revokeObjectURL(backupUrl);
  backupUrl = undefined;
  backup = undefined;
  confirmSaved.checked = false;
  backupLink.hidden = true;
  backupLink.removeAttribute("href");
}

function keepBackup(bytes) {
  discardBackup();
  backup = bytes;
  backupUrl = URL.createObjectURL(new Blob([backup], { type: "application/octet-stream" }));
  backupLink.href = backupUrl;
  backupLink.hidden = false;
}

async function operate(work) {
  if (busy) return;
  busy = true;
  controls();
  try {
    await work();
  } catch (error) {
    message(error.message || "USB operation failed. Check the connection.", true);
  } finally {
    bar.hidden = true;
    busy = false;
    controls();
  }
}

confirmBoard.addEventListener("change", controls);
confirmSaved.addEventListener("change", controls);
connect.addEventListener("click", () => operate(async () => {
  if (session) {
    const device = session.device;
    session = undefined;
    confirmBoard.checked = false;
    discardBackup();
    await device.close();
    message(installed ? "Disconnected. Power-cycle normally and run the self-test." : "Disconnected.");
    return;
  }
  if (!confirmBoard.checked) return;
  installed = false;
  message("Choose STM32 BOOTLOADER.");
  let device;
  try {
    device = await usb.requestDevice({ filters: [USB_FILTER] });
  } catch (error) {
    if (error.name !== "NotFoundError") throw error;
    message("No device selected. Check DFU mode and the USB data cable, then try again.");
    return;
  }
  if (device === blockedDevice) throw new Error("Unplug the device and re-enter DFU before reconnecting.");
  message("Checking the STM32 DFU interface and flash layout…");
  session = await openDfu(device);
  discardBackup();
  message("DFU connected. Read a backup before writing.");
}));

backupButton.addEventListener("click", () => operate(async () => {
  const active = session;
  if (!active) return;
  discardBackup();
  meter("Reading internal flash backup…", 0);
  try {
    const bytes = await active.readFlash(progress => meter("Reading internal flash backup…", progress));
    if (active !== session) throw new Error("USB disconnected before the backup completed.");
    keepBackup(bytes);
    message("Download the backup, then confirm you saved it.");
  } catch (error) {
    blockedDevice = active.device;
    session = undefined;
    confirmBoard.checked = false;
    void active.device.close().catch(() => {});
    throw error;
  }
}));

flash.addEventListener("click", () => operate(async () => {
  const active = session, before = backup;
  if (!active || !before || !confirmBoard.checked || !confirmSaved.checked || installed) return;
  message("Checking the release image and SHA-256…");
  const image = await fetchFirmware(fetch, board.value);
  if (session !== active || !active.device.opened) throw new Error("Device disconnected. No write was started.");
  writing = true;
  try {
    meter("Erasing application pages", 0);
    await active.program(image, meter);
    const after = await active.readFlash(progress => meter("Verifying flash readback…", progress));
    checkReadback(image, before, after);
    installed = true;
    message("Verified. Power-cycle normally and run the self-test. Keep your backup.");
  } catch (error) {
    blockedDevice = active.device;
    session = undefined;
    confirmBoard.checked = false;
    void active.device.close().catch(() => {});
    throw new Error(`${error.message} Verification did not complete. Re-enter DFU and follow the recovery guide if needed.`);
  } finally {
    writing = false;
  }
}));

usb?.addEventListener("disconnect", ({ device }) => {
  if (device === blockedDevice) blockedDevice = undefined;
  if (device !== session?.device) return;
  session = undefined;
  confirmBoard.checked = false;
  if (!busy && !installed) message("USB disconnected. Reconnect in DFU and take a fresh backup.", true);
  controls();
});

window.addEventListener("beforeunload", event => {
  if (!writing) return;
  event.preventDefault();
  event.returnValue = true;
});

get("support").textContent = usb
  ? "Confirm the board version. The USB ID can’t check it."
  : "WebUSB is unavailable here. Use desktop Chrome or Edge, or open the recovery guide.";
controls();
