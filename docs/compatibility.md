# Compatibility and known limitations

| Hardware | Status |
| --- | --- |
| tinySA Ultra+ ZS406 V0.4.6 | Intended target. 2.2 passed host tests; 2.1 was the last version installed on a matching unit. |
| Other ZS406 revisions, other Ultra/Ultra+ models, tinySA Basic and clones | Unverified. Do not flash this image on them. |

No hardware defects have been confirmed for 2.2. Hardware testing is still outstanding, including boot, touch calibration, jog-wheel behavior, display orientation, RF measurements, physical SD cards, DFU and rollback.

- **Display settings do not persist.** Theme and portrait mode reset when the firmware restarts. The boot screen and stock interface use their own colors; backlight brightness is separate.
- **The FPV view needs the full 5.3–6.0 GHz span.** It refuses to open when the instrument reports a smaller available range. Channel indicators show RF levels; they cannot identify or decode a video signal.
- **SD coverage is simulated.** The host harness checks log and pin operations on temporary files. It does not validate card formats, intermittent writes or card removal on the instrument.

When reporting an issue, include the board revision, firmware version, screen or menu path, and steps to reproduce. Leave serial numbers and device backups out of public reports.
