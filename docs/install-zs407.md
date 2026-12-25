# ReconSA v1.0 Experimental for tinySA Ultra+ ZS407

This build targets devices that stock firmware identifies as **ZS407 V0.5.4**. Use stock device information or the USB console `version` command to confirm the revision. The STM32 DFU bootloader name cannot identify the model. No physical ZS407 has been tested with this build.

1. Run the stock self-test and record the result. Keep a known-good stock tinySA Ultra+ image for your unit ready for recovery.
2. Open the [ReconSA flasher](https://skorpiox22.github.io/ReconSA/) in desktop Chrome or Edge. Choose **Ultra+ ZS407 V0.5.4 (experimental)** and follow the DFU steps. Save the full flash backup before writing and keep it private.
3. After verified readback, power-cycle and rerun the stock self-test. Check wheel and touch navigation, both display orientations, a known RF signal, and microSD settings across a reboot. Also check boot without a card.
4. If boot or self-test fails, turn the unit off and hold the jog wheel inward while powering on. Restore the known-good stock image using the [official tinySA USB recovery guide](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware). Avoid mass erase.

The build uses the pinned tinySA firmware’s ZS407 RF and display setup. ReconSA follows the current stock input limits; high-band presets require Ultra mode.

For a manual USB install, download `ReconSA-ZS407-1.0.bin` and `SHA256SUMS.txt` from the [v1.0 release](https://github.com/SkorpioX22/ReconSA/releases/tag/v1.0). Verify its SHA-256 and follow the official tinySA Ultra `.bin` installation steps.

[Rebuild instructions](../README.md#build-and-test)
