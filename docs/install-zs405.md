# ReconSA v1.0 for tinySA Ultra ZS405

Use this build only on the original **tinySA Ultra ZS405 V0.4.5.1**. An earlier build worked on one unit; physical testing of v1.0 is pending. Confirm the exact revision in the stock device information before updating; STM32 BOOTLOADER does not identify the board revision.

1. Run the stock self-test and record the result. Have a known-good stock tinySA **Ultra** image for your unit ready for recovery.
2. Open the [ReconSA flasher](https://skorpiox22.github.io/ReconSA/) in desktop Chrome or Edge. Select **Ultra ZS405 V0.4.5.1** and follow the DFU steps. Save the full flash backup before writing and keep it private.
3. After the flasher verifies readback, power-cycle normally and rerun the self-test. Verify the screen, touch and jog wheel, a known signal in the stock analyzer, and microSD settings across a reboot.
4. If the build fails to boot or the self-test regresses, turn the instrument off, hold the jog wheel inward while powering on, and use the [official USB recovery instructions](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware) to restore its stock firmware. Avoid mass erase; keep the original backup for recovery of unit-specific settings and calibration.

For a manual USB install, download `ReconSA-ZS405-1.0.bin` and `SHA256SUMS.txt` from the [v1.0 release](https://github.com/SkorpioX22/ReconSA/releases/tag/v1.0). Verify its SHA-256 and follow the official tinySA Ultra `.bin` installation steps.

ReconSA limits surveys and detectors to 5.3 GHz or the current stock input limit, whichever is lower. The 5.8 GHz windows and analog FPV are unavailable. Stock Big Number is available under **Menu → Settings → Advanced (stock) → Display → Big Number**.

[Rebuild instructions](../README.md#build-and-test)
