# ReconSA Lite: tinySA Basic V0.3.1_E

**Experimental.** This image targets the original tinySA Basic V0.3.1_E. It has been built and host-tested; no physical V0.3.1_E has passed installation and rollback yet.

| Included | Left out |
| --- | --- |
| Stock 320×240 spectrum, touch, jog, self-test, calibration, configuration, and USB control | Ultra survey screen, waterfall, portrait, and themes |
| Separate LOW (100 kHz–350 MHz) and HIGH (240–960 MHz) inputs, with four presets per input | Ultra RF ranges, detectors, Auto Survey, and analog FPV |
| Marker jog steps: Auto, 5, 10, 12.5, 25, and 100 kHz; last preset per input until power-off | Persistent presets or Lite preferences beyond the stock instrument's own settings |
| Eight-entry session Journal across LOW/HIGH sweeps; frequency, input, and strongest recorded level | microSD logging, permanent journal, and pins |
| ReconSA Lite boot screen | Ultra boot graphics |

Open **Menu → ReconSA Lite**. `JOG` cycles through the step sizes for stock marker movement. Holding a direction repeats the same step. The marker snaps to the nearest measured bin, so several small steps may be needed on a wide sweep. `BANDS` uses the current input; `JOURNAL` shows the strongest qualifying peak from each sweep, merges repeat sightings, and keeps the eight most recent entries. The journal is cleared at power-off or with `CLEAR`. A quiet sweep or a sweep without a qualifying peak adds nothing.

## Experimental install and recovery

1. Confirm the rear label reads **V0.3.1_E**, record the stock firmware version and self-test, and keep the matching [stock Basic image](https://tinysa.org/wiki/pmwiki.php?n=Main.UpdatingTheFirmware) ready. Save a complete backup with a tool that can read and verify internal flash; keep it private.
2. Download `ReconSA-Lite-Basic-V0.3.1_E-v0.1-exp1.bin` and `SHA256SUMS.txt` from the [Lite experimental release](https://github.com/SkorpioX22/ReconSA/releases/tag/lite-v0.1-exp1). Verify the binary against the checksum.
3. On the Basic, use the stock **CONFIG → DFU** menu (look under **MORE** if needed). Follow the official tinySA **Basic** `.bin` instructions. Use an application-only write and verify afterward. Do not use the Ultra jog-wheel procedure or a mass erase.
4. Power-cycle and repeat the stock self-test. Verify touch, jog, calibration, and known signals on both LOW and HIGH inputs. Restore the matching stock image if anything regresses. If the instrument will not boot to the menu, follow the official Basic BOOT0 recovery procedure.

The [ReconSA web flasher](https://skorpiox22.github.io/ReconSA/) lists Lite and its download. Browser writing for Basic remains disabled until installation and stock rollback are verified on physical V0.3.1_E hardware.

## Rebuild

Use the complete source archive from the release, GNU Make, and Arm GNU Toolchain 11.3.Rel1 (GCC 11.3.1 20220712):

```sh
SOURCE_DATE_EPOCH=1798156800 make -j6 TARGET=F072 RECON_LITE=1 VERSION=ReconSA_Lite_0.1-exp1 BUILDDIR=./build/lite-1 DEPDIR=./.dep/lite-1
bash tests/test-lite.sh
```

The image is `build/lite-1/tinySA.bin`. In the pinned source the Basic application area ends at `0x0801D000`, where `flash.c` starts saving stock configuration. The older `flash7` linker alias starts at `0x0801B000`; no output section is allocated through it. The physical device's DFU geometry still needs verification.
