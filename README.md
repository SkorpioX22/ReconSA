# ReconSA 2.2

ReconSA is an unofficial tinySA firmware fork with a survey display for the **tinySA Ultra+ ZS406 V0.4.6**. It adds a spectrum and waterfall view, band presets, peak inspection, saved frequencies, and optional SD logging. The stock analyzer interface remains available.

**2.2 is a preview (December 18, 2026).** The firmware builds and the host tests pass, but 2.2 has not been installed or tested on the target instrument. No other hardware revision is verified.

| Main menu · host render | Bands · host render |
| --- | --- |
| ![ReconSA main menu](docs/images/menu.png) | ![ReconSA Bands menu](docs/images/bands.png) |

See [menu pictures](docs/menus.md), [compatibility and known limitations](docs/compatibility.md), and [installation and recovery](docs/install.md).

## Build and test

Use Linux or WSL with Git, GNU Make, and [Arm GNU Toolchain 11.3.Rel1](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc` 11.3.1, dated 2022-07-12). Put the compiler's `bin` directory on `PATH`.

```sh
git clone --recurse-submodules https://github.com/SkorpioX22/ReconSA.git
cd ReconSA
SOURCE_DATE_EPOCH=1797552000 make -j4 TARGET=F303 VERSION=ReconSA_2.2-bc116a4
```

The build writes `build/tinySA4.bin` and `build/tinySA4.elf`. The release build fixes the embedded build timestamp to 2026-12-18 00:00 UTC. If working from the release's complete source archive, ChibiOS is already included; run the build command from the extracted directory.

To run host assertions with AddressSanitizer and UndefinedBehaviorSanitizer, install native GCC and run:

```sh
bash tests/test-survey.sh
```

The test uses synthetic sweeps, emulated controls, and temporary files in place of an SD card. It covers peak selection, sweep sizes, menu navigation, portrait rotation, waterfall wrap, frequency entry, and pin/log handling. To regenerate the pictures, install Pillow and run:

```sh
bash tests/test-survey.sh frames
python3 tests/render-previews.py frames docs/images
```

## Source and licenses

Based on [tinySA at `bc116a4`](https://github.com/erikkaashoek/tinySA/commit/bc116a4cb0b3178e7be64a22c181c76201b92109). ReconSA modifies the F303 build, boot, sweep, plotting, and UI integration, and adds the `recon*` sources. The upstream [README and credits](UPSTREAM-README.md) are preserved. The firmware uses the [GNU GPL](COPYING) per its source notices; the pinned [ChibiOS tree](https://github.com/edy555/ChibiOS/tree/ade76dea89cd093650552328e881252a06486094) retains its own notices. FatFs notices are in [`FatFs/ff.c`](FatFs/ff.c). The font data is derived from JetBrains Mono Medium under the [SIL Open Font License](JetBrains-OFL.txt).
