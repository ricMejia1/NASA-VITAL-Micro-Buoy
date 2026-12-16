# Rev C Nucleo firmware integration

This document refers to the existing Rev C NUCLEO-F446RE shield, not the separate Rev 2 motherboard. It reflects the schematic and BOM; actual purchased modules, wiring, power and firmware behavior must be checked at the bench. The wave IMU is not available and is excluded from the initial scope.

## Proposed development setup

Arduino IDE 2 with the STM32duino Nucleo-F446RE target and the existing ST-LINK is the shortest path from the already working DS18B20 sketch. Mission Control is the existing local React/Vite app. The first integration step reads the existing sketch's output over USB. The full buoy program and radio link still need implementation and module-by-module testing.

## Schematic interface map

| Function | Shield | STM32 / connection | Status |
|---|---|---|---|
| Waterproof DS18B20 | J5 | PB5, 3.3 V; R3 4.7 kΩ pull-up | Temperature and CRC verified previously on bench |
| Air sensor SEN0385 / SHT31 | J1 | I²C SDA PB9, SCL PB8, 3.3 V | Exact connected hardware and readings not yet confirmed |
| Compass / motion connector | J2 | I²C PB9/PB8 | Wave IMU excluded; clarify whether a separate compass is available |
| DS3231 RTC breakout | J3 | I²C PB9/PB8, 3.3 V | Presence and valid time not yet confirmed |
| GPS | J4 | USART2 RX PA3, TX PA2; +5V_EXT | Actual GPS model, power compatibility, pinout and UART settings need confirmation |
| microSD breakout | J6 | SPI1 SCK PA5, MISO PA6, MOSI PA7, CS PB6; +5V_EXT | Module/card and electrical levels need confirmation |
| LoRa breakout | J7 | SPI1 shared, CS PC7, reset PB3, IRQ PA10; +5V_EXT | Radio and receiver presence, exact variants, wiring and link unverified |
| Module power | J8 | External 5 V through F1 | Shield module rail is separate from Nucleo USB power; verify power-path setup before connecting |

R1/R2 are designated DNP initially because the specified RTC breakout supplies I²C pull-ups. Confirm the actual I²C network has appropriate 3.3 V pull-ups before use, including if the RTC is absent. Do not assume that all purchased breakouts have the wiring, level shifting, logic voltage or power characteristics of the BOM references.

## Critical UART interaction

The schematic connects GPS to PA2/PA3, the same USART2 signals normally used by the Nucleo ST-LINK virtual COM port. The current USB bench console and an attached GPS TX can conflict. Leave GPS disconnected for USB-probe testing. Before integrating GPS, decide how to provide a separate debug interface or switch modes and check the actual board's solder-bridge configuration; do not connect both transmitters blindly.

## Time and telemetry

The DS18B20-only sketch reports no absolute clock or sequence number. For direct USB bench readings, the browser uses receipt time and a local sample count marked `(PC)`; the CSV device UTC field is empty and includes source fields. Missing sensor data is null/blank, never fabricated. Device UTC and independent radio sequence numbers must come from verified RTC/GNSS and firmware before deployment.

## Remaining work

1. Confirm what hardware is physically present, exact module identities and whether direct USB or two LoRa radios are available.
2. Agree on the GPS/debug UART arrangement and power setup before connecting those modules.
3. Add and verify air sensor, RTC/time, GPS, SD and LoRa one at a time; continue logging the already tested water probe.
4. Verify the actual Nucleo-to-Feather radio packet interoperability, antennas and receiver firmware before any field use.
5. Test failure recovery, sensor disconnects, power interruption and long-duration operation. No field readiness is implied by simulator or build tests.
