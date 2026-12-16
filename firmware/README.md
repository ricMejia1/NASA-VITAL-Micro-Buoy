# Firmware

- [STM32 separate IMU bus](stm32-imu-separate-bus/) is the source identified by the final package as last flashed for the CN7 PC10/PC12 IMU bench setup. Follow the [bench notes](stm32-imu-separate-bus/README_IMU_BUS.md), including the wiring and calibration limits.
- [Prior STM32 integration](stm32-prior/) preserves the STM32CubeIDE project, IOC, linker scripts, HAL, CMSIS, and historical source. Keep CubeMX regeneration disabled until its generated configuration and handwritten initialization have been reconciled.
- [Feather receiver](feather-receiver/) runs on CircuitPython on the Feather RP2040/RFM95. It also needs the compatible CircuitPython `adafruit_bus_device` library. See the [telemetry protocol](../docs/telemetry-protocol.md) for frame and serial behavior.

For bring-up status and limitations, see [known integration issues](../docs/known-issues.md) and the [test evidence](../docs/testing-evidence.md). The latest bench observation and older integrations used different configurations.

Each STM32 snapshot includes `build_integrated.py`. Run it with Python and GNU Arm Embedded 11 or later with newlib-nano available. Put `arm-none-eabi-gcc` on PATH or set `ARM_NONE_EABI_GCC` to the compiler executable. The build writes an ELF beneath the snapshot's ignored `build/` directory. Third-party source headers and supplied license files remain with their code.
