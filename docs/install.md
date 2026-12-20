# Install or recover ReconSA

Use this preview only on a **tinySA Ultra+ ZS406 V0.4.6**. Check the board revision from your existing device information or purchase documentation; the USB DFU device name alone does not identify the board. If you cannot confirm the revision, keep the installed firmware.

## 1. Prepare

1. Run the stock self-test and record its results for comparison.
2. Get a verified [stock tinySA Ultra/Ultra+ image](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware) for your exact unit. Back up configuration or calibration data you cannot recreate. Keep device backups private.
3. Download `ReconSA-ZS406-2.3.bin` and `SHA256SUMS.txt` from the [same GitHub release](https://github.com/SkorpioX22/ReconSA/releases/tag/v2.3). Compare the hash with the entry for the `.bin`:

   - **PowerShell:** `Get-FileHash .\ReconSA-ZS406-2.3.bin -Algorithm SHA256`
   - **Linux:** `sha256sum ReconSA-ZS406-2.3.bin`
   - **macOS:** `shasum -a 256 ReconSA-ZS406-2.3.bin`

## 2. Enter DFU and flash

1. Use a USB **data** cable. Switch the tinySA off, press and hold the jog wheel inward, then power it on. Release the wheel. The display stays black in DFU mode.
2. Use **one** of the following methods:

   **Windows GUI:** In [tinySA-App](https://tinysa.org/wiki/pmwiki.php?n=Main.TinySAApp#firmware), open **Tools → Firmware update**, browse to the downloaded `.bin`, upload it, and click **Leave DFU** after success. Refer to the linked guide if the DFU driver is missing.

   **Windows, Linux or macOS CLI:** Install [dfu-util](https://dfu-util.sourceforge.net/). Run `dfu-util -l` first. Proceed only if the intended device appears as STM32 DFU `0483:df11`, `alt=0`, with **Internal Flash**. Disconnect other DFU devices. From the folder containing the downloaded `.bin`, run:

   ```sh
   dfu-util -d 0483:df11 -a 0 -s 0x08000000 -D ReconSA-ZS406-2.3.bin
   ```

   Wait for a successful upload or download result before disconnecting or switching the device off. Use the application image above; do not select a mass erase or write a full flash dump.

## 3. Verify the first boot

1. Power off and on normally, without holding the wheel. Confirm the ReconSA 2.3 splash and repeat the self-test. If results differ, resolve that before relying on measurements.
2. With a readable, writable microSD installed, change the theme or sweep range. Power-cycle with that card still inserted and confirm the change was restored.
3. To try DJI Recon, scroll down in **Menu → DJI Recon**. Select **Learn** with the test transmitter off. On a completed baseline, compare the meter with the transmitter on and off. This is an RF activity comparison, not proof of device identity.

## Recovery

Power off, hold the jog wheel inward, and power on to re-enter DFU. If the computer cannot see it, try another data cable or USB port and follow the [official DFU recovery guide](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware). Flash your verified stock image using the same application-only method, or restore a backup from **this same instrument** using the tool that made it. Never restore another device’s backup.

The public release contains an application image, hashes, and source. It does not contain a bundled flasher, stock firmware, or device-specific backups. Hardware installation and rollback of 2.3 remain unverified.

## Can I flash from a browser?

The [GitHub Pages source](index.html) includes an illustrated walkthrough and an experimental [WebUSB](https://developer.mozilla.org/en-US/docs/Web/API/WebUSB_API) flasher. See the [README](../README.md#web-flasher-and-illustrated-dfu-guide) for Pages setup and local preview. Use desktop Chrome or Edge; Windows may need a WinUSB DFU driver. The shared STM32 USB ID and flash layout do not prove the board revision, so the site asks you to confirm it before writing. Browser flashing has not been validated on physical hardware; the manual USB methods above remain the fallback.
