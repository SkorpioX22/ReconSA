# ReconSA 2.3 Experimental for tinySA Ultra+ ZS407

This build targets devices that stock firmware identifies as **ZS407 V0.5.4**. Use stock device information or the USB console `version` command to confirm the revision. The STM32 DFU bootloader name cannot identify the model. No physical ZS407 has been tested with this build.

1. Run the stock self-test and record the result. Keep a known-good stock tinySA Ultra+ image for your unit ready for recovery.
2. Open the [ReconSA flasher](https://skorpiox22.github.io/ReconSA/) in desktop Chrome or Edge. Choose **Ultra+ ZS407 V0.5.4 (experimental)** and follow the DFU steps. Save the full flash backup before writing and keep it private.
3. After verified readback, power-cycle and rerun the stock self-test. Check wheel and touch navigation, both display orientations, a known RF signal, and microSD settings across a reboot. Also check boot without a card.
4. If boot or self-test fails, turn the unit off and hold the jog wheel inward while powering on. Restore the known-good stock image using the [official tinySA USB recovery guide](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware). Avoid mass erase.

The build uses the pinned tinySA firmware’s ZS407 RF and display setup. ReconSA follows the current stock input limits; high-band presets require Ultra mode.

For manual USB installation, use the [ZS407 application binary](../flasher/ReconSA-ZS407-V0.5.4-2.3-exp1.bin) with the official tinySA Ultra `.bin` instructions. Verify this SHA-256 first:

```text
3a5d05c66dcd95f8992418e41cfb6ff54bb1755926c5589b856e0388f7c2c857
```

## Rebuild

Extract the [complete source archive](../flasher/ReconSA-ZS407-V0.5.4-2.3-exp1-source.tar.gz), including pinned ChibiOS. From its root in Linux or WSL, with GNU Make and Arm GNU Toolchain 11.3.Rel1 (GCC 11.3.1 20220712) on `PATH`, run:

```sh
SOURCE_DATE_EPOCH=1797984000 make -j4 TARGET=F303 RECON_ZS407=1 VERSION=ReconSA_2.3-ZS407-exp1 BUILDDIR=./build-zs407 DEPDIR=./build-zs407-deps
RECON_ZS407=1 bash tests/test-survey.sh
```

The application image is `build-zs407/tinySA4.bin`.
