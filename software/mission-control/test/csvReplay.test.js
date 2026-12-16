import test from 'node:test';
import assert from 'node:assert/strict';
import { csvToFrames } from '../src/csvReplay.js';
import { CSV_HEADER, packetToCsvRow, parseTelemetryLine } from '../src/protocol.js';

const header = 'sample,elapsed_ms,rtc_time,water_temp_c,air_temp_c,humidity_pct,battery_v,solar_w,latitude,longitude';
test('partner log preserves measurements, elapsed time, and unverified RTC without inventing UTC', () => {
  const frame = parseTelemetryLine(csvToFrames(`${header}\r\n3,12000,2026-11-24 14:31:00,21.50,24.25,48.2,,,,\r\n`)[0]);
  assert.equal(frame.seq, 3); assert.equal(frame.system.elapsedMs, 12000);
  assert.equal(frame.system.rtcCalendarUnverified, '2026-11-24T14:31:00');
  assert.equal(frame.timeUtc, null); assert.equal(frame.env.waterTempC, 21.5);
  assert.equal(frame.env.airTempC, 24.25); assert.equal(frame.env.humidityPct, 48.2);
  assert.equal(frame.gps.fix, null); assert.equal(frame.imu.rollDeg, null);
  const roundtrip = parseTelemetryLine(csvToFrames(`${CSV_HEADER}\n${packetToCsvRow(frame)}`)[0]);
  assert.equal(roundtrip.system.elapsedMs, 12000); assert.equal(roundtrip.system.rtcCalendarUnverified, frame.system.rtcCalendarUnverified);
});
test('missing measurements remain null', () => {
  const frame = parseTelemetryLine(csvToFrames(`${header}\n1,1000,,null,,, ,,,`)[0]);
  assert.equal(frame.env.waterTempC, null); assert.equal(frame.env.humidityPct, null); assert.equal(frame.timeUtc, null);
});
test('refuses unsupported populated power fields and malformed records', () => {
  assert.throws(() => csvToFrames(`${header}\n1,1000,,20,25,50,3.7,,,`));
  assert.throws(() => csvToFrames(`${header}\n1,1000,,20,25`));
  assert.throws(() => csvToFrames(`${header}\n1,, ,20,25,50,,,,`));
});

test('imports recorded GPS coordinates and rejects incomplete or invalid positions', () => {
  const frame = parseTelemetryLine(csvToFrames(`${header}\n1,1000,,20,,,,,30.5,-96.3`)[0]);
  assert.equal(frame.gps.fix, true); assert.equal(frame.gps.lat, 30.5); assert.equal(frame.gps.lon, -96.3);
  assert.throws(() => csvToFrames(`${header}\n1,1000,,20,,,,,30.5,`));
  assert.throws(() => csvToFrames(`${header}\n1,1000,,20,,,,,91,-96`));
});

test('partner IMU log replays orientation while retaining unverified time', () => {
  const header='sample,elapsed_ms,rtc_time,roll_deg,pitch_deg,heading_deg,accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps';
  const frame=parseTelemetryLine(csvToFrames(`${header}\n2,5000,,12,-5,90,0,0,-9.81,0,0,0`)[0]);
  assert.equal(frame.imu.rollDeg,12); assert.equal(frame.imu.pitchDeg,-5); assert.equal(frame.imu.headingDeg,90); assert.equal(frame.timeUtc,null);
  const missing=parseTelemetryLine(csvToFrames(`${header}\n${[2,5000,...Array(10).fill('')].join(',')}`)[0]); assert.equal(missing.imu.rollDeg,null);
  assert.throws(() => csvToFrames(`${header}\n2,5000,,12,-5,90,bad,0,0,0,0,0`));
});

test('combined buoy log replays GPS, environmental data, and motion together', () => {
  const h='sample,elapsed_ms,rtc_time,water_temp_c,air_temp_c,humidity_pct,battery_v,solar_w,latitude,longitude,roll_deg,pitch_deg,heading_deg,accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps';
  const frame=parseTelemetryLine(csvToFrames(`${h}\n1,5000,,23.2,24,50,,,30.5,-96.3,12,-5,90,0,0,-9.81,0,0,0`)[0]);
  assert.equal(frame.gps.fix,true); assert.equal(frame.gps.lat,30.5); assert.equal(frame.env.waterTempC,23.2); assert.equal(frame.imu.rollDeg,12); assert.equal(frame.imu.pitchDeg,-5);
  assert.equal(frame.imu.accelZ,-9.81); assert.equal(frame.imu.gyroX,0);
  const empty = [2,10000,...Array(17).fill('')].join(',');
  const missing=parseTelemetryLine(csvToFrames(`${h}\n${empty}`)[0]); assert.equal(missing.gps.fix,null); assert.equal(missing.imu.rollDeg,null);
  assert.throws(()=>csvToFrames(`${h}\n1,5000,,23,24,50,,,30,-96,12,0,90,bad,0,0,0,0,0`));
});
