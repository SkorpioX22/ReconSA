# ReconSA v1.0

ReconSA is unofficial, receive-focused firmware for the **tinySA Ultra+ ZS406 V0.4.6** and **tinySA Ultra ZS405 V0.4.5.1**. It adds a survey and waterfall, ten RF detector profiles, and analog FPV channel meters on ZS406. The stock analyzer interface remains available.

**Hardware history:** Earlier builds worked on one ZS405 V0.4.5.1 and the maintainer’s ZS406 V0.4.6. A tester reported good results on several bands with the earlier ZS407 build. Physical testing of the v1.0 binaries is pending.

**Experimental:** The flasher also offers **tinySA Ultra+ ZS407 V0.5.4**.

**ReconSA Lite:** The original **tinySA Basic V0.3.1_E** has a separate [experimental build and feature list](docs/install-lite.md). Select Basic in the flasher to open its download and installation guide.

[Web Flasher](https://skorpiox22.github.io/ReconSA/) (tested on Chrome)

**[Download v1.0](https://github.com/SkorpioX22/ReconSA/releases/tag/v1.0)** · **[Install and recover](docs/install.md)** · [Compatibility](docs/compatibility.md)

![ReconSA 2.3 DJI Recon dashboard in landscape and portrait using synthetic data](docs/images/reconsa-2.3-cover.png)

| Survey and waterfall | Detector menu |
| --- | --- |
| ![Landscape spectrum, waterfall and ranked peaks](docs/images/survey.png) | ![Menu showing the Wi-Fi, Bluetooth and other RF detector profiles](docs/images/detectors.png) |

See the [full screenshot gallery](docs/menus.md). All screens are firmware host renders using synthetic data.

## Web flasher and illustrated DFU guide

**[Open the live web flasher](https://skorpiox22.github.io/ReconSA/)** in desktop Chrome or Edge. Choose your model and click **Flash ReconSA** to open the illustrated DFU walkthrough.

GitHub Pages serves [`index.html`](index.html) from `main` → `/ (root)`. For a local preview, run `python -m http.server 8000` from the repository root and open `http://localhost:8000/`.

The flasher requires a backup and explicit confirmation of the selected revision. It verifies that model’s pinned image, writes only its application pages, and reads back the complete flash before showing success. The browser flashing flow was tested with a simulated USB bootloader. See manual installation and recovery for [ZS406](docs/install.md), [ZS405](docs/install-zs405.md), or [ZS407](docs/install-zs407.md).

Run its protocol and safety checks with Node.js 22 or later: `node --test tests/web-flasher.test.mjs`.

## What’s new

- **Jog Step:** In **Menu → Settings**, scroll to **Jog step**. Choose Auto (one sweep bin), 1, 5, 10, 12.5, 25, or 100 kHz. Holding a direction repeats the same step. The marker still snaps to a measured sweep bin.
- **Band Recall:** Bands reopens on the last successfully selected preset. Jog Step and Band Recall survive reboot with a writable microSD card.
- **Peak History:** **Menu → Journal** holds up to 16 recent Survey peaks across band changes. Select a row to revisit it in Hunt. Scroll to **Clear history** to reset it. The journal lasts until power-off; use Pins to keep individual frequencies.
- **Boot screen:** Shows v1.0 and the target model.

- **DJI Recon:** compares activity in model-dependent 2.4, 5.1, and 5.8 GHz windows to a learned local background. The likelihood meter rates RF compatibility. Even **High** cannot identify a drone or rule out Wi-Fi.
- **Detectors:** Wi-Fi, Bluetooth, LoRa/IoT, wireless microphones, walkie-talkies, cellular, remote controls, wireless cameras, and GNSS interference. Auto Survey samples one supported window per detector.
- **microSD:** settings restore after a power cycle, with an alternate copy if a write is interrupted. Optional detector logs go to `RSADET.CSV`.

## Build and test

Use Linux or WSL with Git, GNU Make, and [Arm GNU Toolchain 11.3.Rel1](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (`arm-none-eabi-gcc` 11.3.1, dated 2022-07-12). Put the compiler's `bin` directory on `PATH`.

```sh
git clone --recurse-submodules https://github.com/SkorpioX22/ReconSA.git
cd ReconSA
git checkout v1.0
git submodule update --init --recursive
SOURCE_DATE_EPOCH=1798156800 make -j4 TARGET=F303 VERSION=ReconSA_1.0-ZS406 BUILDDIR=./build/ZS406 DEPDIR=./.dep/ZS406
```

The build writes `build/ZS406/tinySA4.bin`. For ZS405 or ZS407, replace `ZS406` in the command and add `RECON_ZS405=1` or `RECON_ZS407=1`, respectively. The release’s complete source archive already includes ChibiOS.

To run host assertions with AddressSanitizer and UndefinedBehaviorSanitizer, install native GCC and run:

```sh
bash tests/test-survey.sh
```

The test uses synthetic sweeps, emulated controls, and temporary files in place of an SD card. It covers the original survey, detector navigation and DJI scoring, microSD boot restore, and interrupted settings writes. To regenerate the pictures, install Pillow and run:

```sh
bash tests/test-survey.sh frames
python3 tests/render-previews.py frames docs/images
```

## Source and licenses

Based on [tinySA at `bc116a4`](https://github.com/erikkaashoek/tinySA/commit/bc116a4cb0b3178e7be64a22c181c76201b92109). ReconSA modifies the F303 build, boot, sweep, plotting, and UI integration, and adds the `recon*` sources. The upstream [README and credits](UPSTREAM-README.md) are preserved. The firmware uses the [GNU GPL](COPYING) per its source notices; the pinned [ChibiOS tree](https://github.com/edy555/ChibiOS/tree/ade76dea89cd093650552328e881252a06486094) retains its own notices. FatFs notices are in [`FatFs/ff.c`](FatFs/ff.c). The font data is derived from JetBrains Mono Medium under the [SIL Open Font License](JetBrains-OFL.txt).
