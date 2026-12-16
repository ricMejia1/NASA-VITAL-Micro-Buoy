# Known integration issues

| Area | Current status |
| --- | --- |
| STM32 pin configuration | GPS RX on PB7 is initialized by hand. Historical CubeMX regeneration introduced conflicting GPIO, interrupt, or FatFs definitions. Keep auto-regeneration disabled until the hand-edited paths and project configuration are reconciled. PA9 clearance on the physical shield remains unverified. |
| GPS and timing | GPS UTC is forwarded when validated. The separate IMU-bus bench observation had no fix. Same-second conflicting fixes, UART HAL recovery, and sustained tracking with the complete sensor load still need validation. |
| IMU and heading | Bench packets included motion values. Calibration, mounting orientation, pull-ups, and timing margins still need verification. |
| SD storage and shutdown | The team observed ready/logging states and earlier FatFs initialization errors. Repeat cold starts, storage integrity, and safe shutdown still need measured checks. Shutdown requires a direct STM32 USB connection. The Feather receiver does not issue a logger-stop command. |
| Session and packet pairing | Version 3 uses a committed SD journal. Card replacement, rollback, exhaustion, or damaged storage can still repeat session IDs. Feather high-water state is volatile. The current receiver treats sessionless v1/v2 mains independently and drops v2 motion frames. |
| Radio and browser | Closeout evidence shows short-range telemetry and dashboard activity. Controlled link range, sustained operation, runtime compatibility on the deployed Feather, and repeatable live Web Serial tests remain open. |
| Builds | The dashboard tests and production build passed, with a large-bundle warning. Both archived STM32 snapshots linked in temporary compatibility copies during the prior review. Two unused-code warnings remain. |

The [test record](testing-evidence.md) distinguishes observed behavior from formal acceptance. The [archived integration notes](history/integration-notes.md) retain the sequence of earlier diagnostics and superseded statements.
