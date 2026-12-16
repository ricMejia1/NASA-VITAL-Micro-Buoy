# Separate IMU bus bench build

This isolated firmware was flashed and verified for an IMU connected to PC10 (CN7 pin 1, SCL) and PC12 (CN7 pin 3, SDA), with 3.3 V and common ground. It uses a slow software-managed open-drain bus with clock-stretch timeout and reports bus errors independently of I2C1. Keep the IMU off the shared J2 SDA/SCL lines. The SEN0696 must be in I2C mode at address 0x4A.

Bench result: Feather received numeric roll, pitch, heading, accelerometer and gyroscope values; SHT31 values and SD ready/logging were also reported. GPS had no fix during this observation. Magnetic heading remains uncalibrated. This is a prototype; timing, pull-ups, electrical margins, sustained operation, GPS reception while sampling and fault recovery require further hardware verification.

The previously installed GPS-capable firmware was read twice before flashing; matching copies are backup_before_imu.bin and backup_verify.bin. The main STM32_Firmware directory is not this firmware: to reproduce this bench build use this directory's build_integrated.py and do not regenerate CubeMX.

SD stop did not respond before flashing, so no clean close of the previous log was confirmed. Latest packets report SD ready and logging; stop logging before removing power or the SD card.
