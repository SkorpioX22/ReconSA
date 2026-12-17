# Installation and recovery

ReconSA 2.2 is experimental firmware for the **tinySA Ultra+ ZS406 V0.4.6**. Confirm the exact revision before using it. If you cannot confirm it, keep the existing firmware.

1. Run the stock self-test first and record its result. Keep a copy of any settings or calibration data you need. Save a verified stock image for your model before flashing. Keep any device backup private.
2. Get the 2.2 `.bin` and checksum from the same [GitHub release](https://github.com/SkorpioX22/ReconSA/releases/tag/v2.2). Check the file with `sha256sum` on Linux or `Get-FileHash` in PowerShell.
3. Follow the [official tinySA Ultra/Ultra+ firmware update guide](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware) for its USB `.bin` method, selecting the ReconSA file. To enter DFU on an Ultra, power off, hold the jog wheel inward and power on. The screen stays black in DFU. Confirm the computer detects the intended device before writing; keep USB and power connected until the updater finishes.
4. Power-cycle normally. Check the firmware version and rerun the self-test. Compare it with the result you recorded before updating.

## If the instrument does not boot

Power off and use the same jog-wheel procedure to re-enter DFU. If the computer does not detect DFU, check the data cable, USB port and driver using the official guide. Recover with verified stock firmware that matches the exact instrument, or restore a verified backup from **that same device** using the method that made it. Never restore another instrument's backup.

ReconSA 2.2 installation and rollback have not been exercised on hardware. The release has no bundled flasher, stock image, or device backup.
