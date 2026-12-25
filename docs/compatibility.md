# Compatibility and known limitations

| Hardware | Status |
| --- | --- |
| tinySA Ultra+ ZS406 V0.4.6 | The maintainer’s build was confirmed working on their own unit. |
| tinySA Ultra ZS405 V0.4.5.1 | The ZS405 build was confirmed working on one unit. |
| tinySA Ultra+ ZS407 V0.5.4 | [Experimental](install-zs407.md). A tester reported good results on several bands with an earlier build. |
| tinySA Basic V0.3.1_E | Separate [ReconSA Lite experimental image](install-lite.md). Host-tested; physical install and rollback pending. |
| Other revisions, models, and clones | Unverified. Do not flash these images on them. |

These reports cover earlier firmware on the reported units. v1.0 physical testing is pending. The browser flasher was verified with a simulated USB bootloader.

- **Settings need microSD.** Keep the card inserted at power-on. ReconSA reads the newest valid settings copy (`RSAP0.CFG` or `RSAP1.CFG`). The stock configuration and calibration remain separate. The boot screen and stock interface use their own colors.
- **The FPV view needs the full 5.3–6.0 GHz span.** It refuses to open when the instrument reports a smaller available range. Channel indicators show RF levels; they cannot identify or decode a video signal.
- **All detectors measure RF energy.** The DJI meter cannot distinguish a drone from Wi-Fi or prove that a band is clear. GNSS mode cannot detect spoofing; Wi-Fi percentages describe sampled active bins, not airtime. Individual sweeps can miss short bursts, high-band accuracy is reduced above 5.4 GHz, and unavailable windows are skipped.
- **SD coverage is simulated.** The host harness checks settings restore, short-write recovery, and log/pin operations with temporary files. It does not validate physical cards or removal during writes.

When reporting an issue, include the board revision, firmware version, screen or menu path, and steps to reproduce. Leave serial numbers and device backups out of public reports.
