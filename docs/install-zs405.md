# ReconSA 2.3 Experimental for tinySA Ultra ZS405

Use this build only on the original **tinySA Ultra ZS405 V0.4.5.1**. It has not been tested on a physical unit. Confirm the exact revision in the stock device information before updating; STM32 BOOTLOADER does not identify the board revision.

1. Run the stock self-test and record the result. Have a known-good stock tinySA **Ultra** image for your unit ready for recovery.
2. Open the [ReconSA flasher](https://skorpiox22.github.io/ReconSA/) in desktop Chrome or Edge. Select **Ultra ZS405 V0.4.5.1 (experimental)** and follow the DFU steps. Save the full flash backup before writing and keep it private.
3. After the flasher verifies readback, power-cycle normally and rerun the self-test. Verify the screen, touch and jog wheel, a known signal in the stock analyzer, and microSD settings across a reboot.
4. If the build fails to boot or the self-test regresses, turn the instrument off, hold the jog wheel inward while powering on, and use the [official USB recovery instructions](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware) to restore its stock firmware. Avoid mass erase; keep the original backup for recovery of unit-specific settings and calibration.

For a manual USB install, download the [experimental application binary](../flasher/ReconSA-ZS405-V0.4.5.1-2.3-exp1.bin), verify the SHA-256 below, and follow the official tinySA Ultra `.bin` installation steps.

```text
ad7d7f46050f3f69d5cef50d3f00c01f7bf14d3f683468e944877899a50d0703
```

ReconSA limits surveys and detectors to 5.3 GHz or the current stock input limit, whichever is lower. The 5.8 GHz windows and analog FPV are unavailable. Stock Big Number is available under **Menu → Settings → Advanced (stock) → Display → Big Number**.

[Complete corresponding source and rebuild instructions](../flasher/ReconSA-ZS405-V0.4.5.1-2.3-exp1-source.tar.gz)
