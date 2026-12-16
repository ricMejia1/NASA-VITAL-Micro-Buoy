# Change log — incomplete

Baseline copied from `MissionControl_SensorsIntegrated`, excluding build outputs and node_modules. Originals remain unchanged. `checkpoint_before_continuation.zip` preserves the prior modified files (its flattened roots must be inspected when restoring).

Modified: STM32_Firmware/.project (name), build_integrated.py (tool selection), Core/Src/main.c (motion frame, nonfatal GPS init, draining and counters), Core/Src/buoy_log.c (unmount result and diagnostics), Core/Src/sd_spi_disk.c (diagnostics); Feather_Receiver/code.py (assembly); Mission_Control/src/protocol.js, csvReplay.js, App.jsx (motion fields and export); Mission_Control/test/csvReplay.test.js (assertions). Created Feather_Receiver/lib/telemetry.py, tests/test_telemetry.py, this documentation and review. Build generated STM32_Firmware/build and Mission_Control/dist; they are outputs, not evidence of hardware operation.


## Session hardening

- STM32_Firmware/Core/Inc/session.h and Core/Src/session.c: new append-only SD journal counter.
- STM32_Firmware/Core/Src/main.c: starts session journal, formats v3 session ID in both packets, selects explicit v2 fallback, bounds sensor values and blanks invalid CSV measurements.
- Feather_Receiver/lib/telemetry.py and Feather_Receiver/code.py: v3 session pairing, legacy isolation and updated description.
- Mission_Control/src/protocol.js, csvReplay.js, App.jsx: session parsing, export/replay and per-session sequence tracking.
- STM32_Firmware/tests/session/FatFs/ff.h, test_session.c, run_imu_format.py: session filesystem mocks and actual IMU formatter test. Generated C/executable test outputs may also exist in this directory.
- tests/test_pipeline.py and tests/test_telemetry.py: v3 packet, session ordering, fallback and formatter bounds tests; generated fixture C/executable are test outputs.
- Mission_Control/test/telemetry.test.js: session CSV round trip.
- INTEGRATION_REVIEW.md, TELEMETRY_PROTOCOL.md, KNOWN_ISSUES.md, FILE_CHANGELOG.md: current behavior and limits.


## Safety audit

- STM32_Firmware/Core/Src/main.c: main-only fallback when session creation fails, with motion disabled and explicit diagnostic.
- Feather_Receiver/lib/telemetry.py: v1/v2 main-only compatibility; sessionless motion discarded.
- tests/test_pipeline.py, tests/test_telemetry.py: safe fallback and receiver regressions.
- STM32_Firmware/tests/session/test_session.c: mocked read and partial-write failures.
- tools/serial-console.ps1: Windows serial monitor and explicit stop-command helper; syntax checked only.
- STARTUP_GUIDE_WINDOWS.md, TELEMETRY_PROTOCOL.md, INTEGRATION_REVIEW.md, KNOWN_ISSUES.md, FILE_CHANGELOG.md: audit and startup documentation.
