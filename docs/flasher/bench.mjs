import { checkReadback, fetchFirmware, openDfu, USB_FILTER } from "./dfuse.mjs";

// Scroll drives the relevant physical cue, without pinning or hijacking scroll.
const plate = document.querySelector(".instrument");
const steps = Array.from(document.querySelectorAll("[data-step]"));
const caption = document.querySelector(".plate-caption");
const labels = ["Power off", "Press inward", "Power on / black LCD", "Connect data cable"];

if ("IntersectionObserver" in window) {
  const visible = new Set();
  const observer = new IntersectionObserver(entries => {
    for (const entry of entries) {
      if (entry.isIntersecting) visible.add(entry.target);
      else visible.delete(entry.target);
    }
    const step = steps.findLast(item => visible.has(item));
    if (!step) return;
    plate.dataset.phase = step.dataset.step;
    caption.textContent = labels[Number(step.dataset.step) - 1];
  }, { rootMargin: "-22% 0px -45% 0px" });
  for (const step of steps) observer.observe(step);
}

const get = id => document.getElementById(id);
const confirmBoard = get("revision"), connect = get("connect"), backupButton = get("backup");
const backupLink = get("save"), confirmSaved = get("saved"), flash = get("flash");
const status = get("status"), bar = get("progress");
const usb = window.isSecureContext ? navigator.usb : null;
let session, backup, backupUrl, blockedDevice;
let busy = false, writing = false, installed = false;

function message(text, error = false) {
  status.textContent = text;
  status.classList.toggle("bad", error);
}

function controls() {
  confirmBoard.disabled = !usb || busy || Boolean(session);
  connect.disabled = !usb || busy || !confirmBoard.checked;
  connect.textContent = session ? "Disconnect" : "Connect DFU";
  backupButton.disabled = busy || !session || installed;
  confirmSaved.disabled = busy || !session || !backup || installed;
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
  message("Choose the STM32 bootloader in the USB dialog.");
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
  message("DFU connected. Read and save a backup before writing.");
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
    message("Backup ready. Use the download link, then confirm you saved the file.");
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
  const image = await fetchFirmware();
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
  ? "WebUSB is available. Put the unit in DFU mode and connect it by USB."
  : "WebUSB is unavailable here. Open this HTTPS page in desktop Chrome or Edge, or use the USB installation guide.";
controls();
