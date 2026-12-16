export const SCHEMA_VERSION = 1;
export const MAX_LINE_LENGTH = 4096;

function optionalNumber(value, min, max, field) {
  if (value === undefined || value === null) return null;
  if (typeof value !== 'number' || !Number.isFinite(value) || value < min || value > max) {
    throw new Error(`${field} is outside the supported range`);
  }
  return value;
}

function optionalBoolean(value, field) {
  if (value === undefined || value === null) return null;
  if (typeof value !== 'boolean') throw new Error(`${field} must be a boolean`);
  return value;
}

export function parseTelemetryLine(line, receivedAt = Date.now()) {
  if (typeof line !== 'string' || line.length > MAX_LINE_LENGTH) throw new Error('Packet line is too long');
  let frame;
  try {
    frame = JSON.parse(line);
  } catch {
    throw new Error('Invalid JSON packet');
  }
  if (!frame || typeof frame !== 'object' || Array.isArray(frame)) throw new Error('Packet must be an object');
  if (frame.type !== 'telemetry' || frame.schema !== SCHEMA_VERSION) throw new Error('Unsupported packet type or schema');
  if (typeof frame.device_id !== 'string' || !/^[A-Za-z0-9_-]{1,32}$/.test(frame.device_id)) {
    throw new Error('Invalid device_id');
  }
  if (!Number.isSafeInteger(frame.seq) || frame.seq < 0) throw new Error('Invalid sequence number');
  const sessionId = frame.session_id ?? null;
  if (sessionId !== null && (typeof sessionId !== 'string' || !/^[0-9A-F]{8}$/.test(sessionId) || sessionId === '00000000')) throw new Error('Invalid session ID');
  const hasDeviceTime = typeof frame.time_utc === 'string';
  const timestamp = hasDeviceTime ? Date.parse(frame.time_utc) : null;
  if (frame.time_utc !== null && (!hasDeviceTime || !Number.isFinite(timestamp) || !/^\d{4}-\d\d-\d\dT/.test(frame.time_utc))) {
    throw new Error('Invalid UTC timestamp');
  }
  const gps = frame.gps ?? {};
  const env = frame.env ?? {};
  const imu = frame.imu ?? {};
  const storage = frame.storage ?? {};
  const link = frame.link ?? {};
  const system = frame.system ?? {};
  for (const [name, value] of Object.entries({ gps, env, imu, storage, link, system })) {
    if (!value || typeof value !== 'object' || Array.isArray(value)) throw new Error(`${name} must be an object`);
  }
  const fix = optionalBoolean(gps.fix, 'gps.fix');
  const lat = optionalNumber(gps.lat, -90, 90, 'gps.lat');
  const lon = optionalNumber(gps.lon, -180, 180, 'gps.lon');
  if (fix === true && (lat === null || lon === null)) throw new Error('GPS fix requires coordinates');
  const rtcCalendar = system.rtc_calendar_unverified ?? null;
  if (rtcCalendar !== null && (typeof rtcCalendar !== 'string' || !/^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}$/.test(rtcCalendar))) throw new Error('Invalid RTC calendar');
  return {
    type: 'telemetry',
    schema: SCHEMA_VERSION,
    deviceId: frame.device_id,
    sessionId,
    seq: frame.seq,
    timeUtc: hasDeviceTime ? new Date(timestamp).toISOString() : null,
    receivedAt,
    timeSource: hasDeviceTime ? 'device' : 'computer',
    sequenceSource: 'device',
    source: 'telemetry',
    gps: {
      fix,
      lat,
      lon,
      sats: optionalNumber(gps.sats, 0, 99, 'gps.sats'),
    },
    env: {
      waterTempC: optionalNumber(env.water_temp_c, -55, 125, 'env.water_temp_c'),
      airTempC: optionalNumber(env.air_temp_c, -55, 125, 'env.air_temp_c'),
      humidityPct: optionalNumber(env.humidity_pct, 0, 100, 'env.humidity_pct'),
    },
    imu: {
      headingDeg: optionalNumber(imu.heading_deg, 0, 360, 'imu.heading_deg'),
      rollDeg: optionalNumber(imu.roll_deg, -180, 180, 'imu.roll_deg'),
      pitchDeg: optionalNumber(imu.pitch_deg, -90, 90, 'imu.pitch_deg'),
      accelX: optionalNumber(imu.accel_x_mps2, -10000, 10000, 'imu.accel_x_mps2'),
      accelY: optionalNumber(imu.accel_y_mps2, -10000, 10000, 'imu.accel_y_mps2'),
      accelZ: optionalNumber(imu.accel_z_mps2, -10000, 10000, 'imu.accel_z_mps2'),
      gyroX: optionalNumber(imu.gyro_x_dps, -10000, 10000, 'imu.gyro_x_dps'),
      gyroY: optionalNumber(imu.gyro_y_dps, -10000, 10000, 'imu.gyro_y_dps'),
      gyroZ: optionalNumber(imu.gyro_z_dps, -10000, 10000, 'imu.gyro_z_dps'),
    },
    storage: {
      sdReady: optionalBoolean(storage.sd_ready, 'storage.sd_ready'),
      logging: optionalBoolean(storage.logging, 'storage.logging'),
    },
    link: {
      rssiDbm: optionalNumber(link.rssi_dbm, -160, 30, 'link.rssi_dbm'),
      snrDb: optionalNumber(link.snr_db, -30, 30, 'link.snr_db'),
    },
    system: {
      elapsedMs: optionalNumber(system.elapsed_ms, 0, 4294967295, 'system.elapsed_ms'),
      rtcPresent: optionalBoolean(system.rtc_present, 'system.rtc_present'),
      rtcLostPower: optionalBoolean(system.rtc_lost_power, 'system.rtc_lost_power'),
      rtcCalendarUnverified: rtcCalendar,
    },
  };
}

// The existing Nucleo bench sketch has no clock or packet counter. Those
// values must never be misrepresented as coming from the buoy.
export function parseProbeBenchLine(line, receivedAt, sequence) {
  const match = /^DS18B20 ([0-9A-F]{2}(?::[0-9A-F]{2}){7}) \| (-?\d+(?:\.\d+)?) C \| (-?\d+(?:\.\d+)?) F$/i.exec(line);
  if (!match) throw new Error('Invalid DS18B20 bench reading');
  const waterTempC = optionalNumber(Number(match[2]), -55, 125, 'water temperature');
  const packet = parseTelemetryLine(JSON.stringify({
    type: 'telemetry', schema: 1, device_id: 'BUOY-01', seq: sequence,
    time_utc: new Date(receivedAt).toISOString(), env: { water_temp_c: waterTempC },
  }), receivedAt);
  return { ...packet, timeUtc: null, timeSource: 'computer', sequenceSource: 'computer', source: 'probe-bench', sensorAddress: match[1].toUpperCase() };
}

export function packetToCsvRow(packet) {
  return [
    packet.timeUtc, packet.receivedAt ? new Date(packet.receivedAt).toISOString() : '', packet.deviceId,
    packet.seq, packet.gps.fix, packet.gps.lat, packet.gps.lon, packet.gps.sats,
    packet.env.waterTempC, packet.env.airTempC, packet.env.humidityPct,
    packet.imu.headingDeg, packet.imu.rollDeg, packet.imu.pitchDeg,
    packet.imu.accelX, packet.imu.accelY, packet.imu.accelZ, packet.imu.gyroX, packet.imu.gyroY, packet.imu.gyroZ,
    packet.storage.sdReady, packet.storage.logging, packet.link.rssiDbm, packet.link.snrDb,
    packet.timeSource, packet.sequenceSource, packet.source,
    packet.system.rtcPresent, packet.system.rtcLostPower, packet.system.rtcCalendarUnverified, packet.system.elapsedMs, packet.sessionId,
  ].map((value) => value ?? '').join(',');
}

export const CSV_HEADER = 'time_utc,received_utc,device_id,seq,gps_fix,lat,lon,sats,water_temp_c,air_temp_c,humidity_pct,heading_deg,roll_deg,pitch_deg,accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps,sd_ready,logging,rssi_dbm,snr_db,time_source,sequence_source,source,rtc_present,rtc_lost_power,rtc_calendar_unverified,elapsed_ms,session_id';
