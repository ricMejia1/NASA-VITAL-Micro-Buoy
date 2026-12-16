# USB telemetry v1

One UTF-8 JSON object per line (`\n`). The receiver prints only telemetry lines at 115200 baud. All angles are degrees; temperatures are Celsius; position is WGS84 decimal degrees; link RSSI/SNR are measured at the shore receiver.

```json
{"type":"telemetry","schema":1,"device_id":"BUOY-01","seq":42,"time_utc":"2026-10-29T15:00:00Z","gps":{"fix":true,"lat":27.7926,"lon":-97.0425,"sats":10},"env":{"water_temp_c":25.8,"air_temp_c":27.3,"humidity_pct":72.0},"imu":{"heading_deg":114.0,"roll_deg":1.1,"pitch_deg":-0.4},"storage":{"sd_ready":true,"logging":true},"link":{"rssi_dbm":-77,"snr_db":8.4}}
```

Required: `type`, `schema`, `device_id`, `seq`, `time_utc`. Nested objects and their individual measurements are optional. Use `null` or omit unavailable measurements. `gps.fix: true` requires both coordinates. The browser rejects malformed JSON, unsupported schemas, invalid units/ranges, and oversized serial lines.

For direct USB bench operation, `time_utc` may explicitly be `null` until the RTC or GPS UTC time has been verified. The browser then uses and labels its own receipt time; it never substitutes that time into the exported device UTC column. The device-generated sequence remains distinct from the computer-generated counter used by the older plain-text probe test.

The simulator produces this expanded USB format directly. In live operation, the Feather expands the compact [LoRa payload](../README.md#stm32-to-shore-packet). It does not invent battery or solar telemetry. The telemetry timestamp originates on the buoy; the browser also records local receipt time for freshness and CSV export.
