# Compatibility and known limitations

| Hardware | Status |
| --- | --- |
| tinySA Ultra+ ZS406 V0.4.6 | Intended target. 2.3 passed host tests; 2.1 was the last version verified on a matching unit. |
| Other ZS406 revisions, other Ultra/Ultra+ models, tinySA Basic and clones | Unverified. Do not flash this image on them. |

Hardware testing of 2.3 is outstanding, including boot, touch and jog-wheel behavior, RF measurements, physical SD cards, DFU and rollback.

- **Settings need microSD.** Keep the card inserted at power-on. ReconSA reads the newest valid settings copy (`RSAP0.CFG` or `RSAP1.CFG`). The stock configuration and calibration remain separate. The boot screen and stock interface use their own colors.
- **The FPV view needs the full 5.3–6.0 GHz span.** It refuses to open when the instrument reports a smaller available range. Channel indicators show RF levels; they cannot identify or decode a video signal.
- **All detectors measure RF energy.** The DJI meter cannot distinguish a drone from Wi-Fi or prove that a band is clear. GNSS mode cannot detect spoofing; Wi-Fi percentages describe sampled active bins, not airtime. Individual sweeps can miss short bursts, high-band accuracy is reduced above 5.4 GHz, and unavailable windows are skipped.
- **SD coverage is simulated.** The host harness checks settings restore, short-write recovery, and log/pin operations with temporary files. It does not validate physical cards or removal during writes.

When reporting an issue, include the board revision, firmware version, screen or menu path, and steps to reproduce. Leave serial numbers and device backups out of public reports.
