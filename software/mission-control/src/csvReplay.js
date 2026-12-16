// Supported schemas: Mission Control export and partner's BUOY.CSV logger.
const COMBINED_HEADER = 'sample,elapsed_ms,rtc_time,water_temp_c,air_temp_c,humidity_pct,battery_v,solar_w,latitude,longitude,roll_deg,pitch_deg,heading_deg,accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps';
const IMU_HEADER = 'sample,elapsed_ms,rtc_time,roll_deg,pitch_deg,heading_deg,accel_x_mps2,accel_y_mps2,accel_z_mps2,gyro_x_dps,gyro_y_dps,gyro_z_dps';
const PARTNER_HEADER = 'sample,elapsed_ms,rtc_time,water_temp_c,air_temp_c,humidity_pct,battery_v,solar_w,latitude,longitude';
export function csvToFrames(text) {
  const lines = text.replace(/^\uFEFF/, '').split(/\r?\n/).filter((line) => line.trim());
  if (lines.length < 2) throw new Error('CSV has no data rows');
  const headers = lines[0].split(',').map((value) => value.trim());
  const partner = headers.join(',') === PARTNER_HEADER;
  const imuLog = headers.join(',') === IMU_HEADER;
  const combined = headers.join(',') === COMBINED_HEADER;
  if (!partner && !imuLog && !combined) for (const name of ['device_id', 'seq', 'time_utc']) if (!headers.includes(name)) throw new Error(`Unrecognized CSV: missing ${name} column`);
  if (new Set(headers).size !== headers.length) throw new Error('CSV contains duplicate columns');
  const num = (value, name) => {
    if (value === '' || value === undefined || value.toLowerCase() === 'null') return null;
    const parsed = Number(value);
    if (!Number.isFinite(parsed)) throw new Error(`Invalid number in ${name}`);
    return parsed;
  };
  const bool = (value, name) => {
    if (value === '' || value === undefined) return null;
    if (value === 'true') return true;
    if (value === 'false') return false;
    throw new Error(`Invalid boolean in ${name}`);
  };
  return lines.slice(1).map((line, index) => {
    if (line.includes('"')) throw new Error(`Quoted CSV is not supported (row ${index + 2})`);
    const cells = line.split(',');
    if (cells.length !== headers.length) throw new Error(`Incorrect column count (row ${index + 2})`);
    const row = Object.fromEntries(headers.map((header, i) => [header, cells[i].trim()]));
    if (partner || imuLog || combined) {
      const sample = num(row.sample, 'sample');
      const elapsed = num(row.elapsed_ms, 'elapsed_ms');
      if (!Number.isSafeInteger(sample) || sample < 0 || !Number.isSafeInteger(elapsed) || elapsed < 0 || elapsed > 4294967295) throw new Error(`Invalid sample or elapsed_ms (row ${index + 2})`);
      const rtc = row.rtc_time ? row.rtc_time.replace(' ', 'T') : null;
      if (rtc && !/^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}$/.test(rtc)) throw new Error(`Invalid RTC text (row ${index + 2})`);
      if (imuLog) {
        // Raw motion values stay in IMU.CSV; the current dashboard visualizes orientation only.
        for (const key of ['accel_x_mps2','accel_y_mps2','accel_z_mps2','gyro_x_dps','gyro_y_dps','gyro_z_dps']) num(row[key], key);
        return JSON.stringify({type:'telemetry', schema:1, device_id:'BUOY-01', seq:sample, time_utc:null,
          imu:{roll_deg:num(row.roll_deg,'roll_deg'), pitch_deg:num(row.pitch_deg,'pitch_deg'), heading_deg:num(row.heading_deg,'heading_deg'), ...Object.fromEntries(['accel_x_mps2','accel_y_mps2','accel_z_mps2','gyro_x_dps','gyro_y_dps','gyro_z_dps'].map(key => [key,num(row[key],key)]))},
          system:{elapsed_ms:elapsed, rtc_calendar_unverified:rtc}});
      }
      if (['battery_v', 'solar_w'].some((key) => row[key] && row[key].toLowerCase() !== 'null')) throw new Error(`Unsupported populated power fields (row ${index + 2}); format needs review`);
      const lat = num(row.latitude, 'latitude');
      const lon = num(row.longitude, 'longitude');
      if ((lat === null) !== (lon === null) || (lat !== null && (Math.abs(lat) > 90 || Math.abs(lon) > 180))) throw new Error(`Invalid GPS coordinates (row ${index + 2})`);
      if (combined) for (const key of ['accel_x_mps2','accel_y_mps2','accel_z_mps2','gyro_x_dps','gyro_y_dps','gyro_z_dps']) num(row[key], key);
      return JSON.stringify({ type: 'telemetry', schema: 1, device_id: 'BUOY-01', seq: sample, time_utc: null,
        imu: combined ? { roll_deg:num(row.roll_deg,'roll_deg'), pitch_deg:num(row.pitch_deg,'pitch_deg'), heading_deg:num(row.heading_deg,'heading_deg'), ...Object.fromEntries(['accel_x_mps2','accel_y_mps2','accel_z_mps2','gyro_x_dps','gyro_y_dps','gyro_z_dps'].map(key => [key,num(row[key],key)])) } : undefined,
        gps: { fix: lat === null ? null : true, lat, lon, sats: null },
        env: { water_temp_c: num(row.water_temp_c, 'water_temp_c'), air_temp_c: num(row.air_temp_c, 'air_temp_c'), humidity_pct: num(row.humidity_pct, 'humidity_pct') },
        system: { elapsed_ms: elapsed, rtc_calendar_unverified: rtc },
      });
    }
    const seq = num(row.seq, 'seq');
    if (seq === null || !Number.isSafeInteger(seq) || seq < 0) throw new Error(`Invalid sequence (row ${index + 2})`);
    return JSON.stringify({
      type: 'telemetry', schema: 1, device_id: row.device_id, seq, time_utc: row.time_utc || null, session_id: row.session_id || null,
      gps: { fix: bool(row.gps_fix, 'gps_fix'), lat: num(row.lat, 'lat'), lon: num(row.lon, 'lon'), sats: num(row.sats, 'sats') },
      env: { water_temp_c: num(row.water_temp_c, 'water_temp_c'), air_temp_c: num(row.air_temp_c, 'air_temp_c'), humidity_pct: num(row.humidity_pct, 'humidity_pct') },
      imu: { roll_deg: num(row.roll_deg, 'roll_deg'), pitch_deg: num(row.pitch_deg, 'pitch_deg'), heading_deg: num(row.heading_deg, 'heading_deg'), ...Object.fromEntries(['accel_x_mps2','accel_y_mps2','accel_z_mps2','gyro_x_dps','gyro_y_dps','gyro_z_dps'].map(key => [key,num(row[key],key)])) },
      storage: { sd_ready: bool(row.sd_ready, 'sd_ready'), logging: bool(row.logging, 'logging') },
      link: { rssi_dbm: num(row.rssi_dbm, 'rssi_dbm'), snr_db: num(row.snr_db, 'snr_db') },
      system: { elapsed_ms: num(row.elapsed_ms, 'elapsed_ms'), rtc_calendar_unverified: row.rtc_calendar_unverified || null },
    });
  });
}
