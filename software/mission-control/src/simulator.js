const ORIGIN = { lat: 27.7926, lon: -97.0425 };

export function makeSimulatedFrame(seq, now = new Date()) {
  const t = seq / 9;
  const jitter = (n) => Math.sin(t * n) * 0.00018;
  const lat = ORIGIN.lat + seq * 0.000006 + jitter(0.36);
  const lon = ORIGIN.lon + seq * 0.000003 + jitter(0.25);
  return {
    type: 'telemetry', schema: 1, device_id: 'BUOY-01', seq,
    time_utc: now.toISOString(),
    gps: { fix: true, lat: +lat.toFixed(6), lon: +lon.toFixed(6), sats: 9 + (seq % 3) },
    env: {
      water_temp_c: +(25.8 + Math.sin(t * 0.15) * 0.8).toFixed(2),
      air_temp_c: +(27.3 + Math.sin(t * 0.28) * 1.1).toFixed(2),
      humidity_pct: +(72 + Math.sin(t * 0.17) * 5).toFixed(1),
    },
    imu: { roll_deg: +(Math.sin(t * 1.5) * 18).toFixed(1), pitch_deg: +(Math.sin(t * 1.1) * 10).toFixed(1), heading_deg: +((210 + t * 3) % 360).toFixed(1) },
    storage: { sd_ready: true, logging: true },
    link: { rssi_dbm: -74 - (seq % 7), snr_db: +(8.5 - (seq % 5) * 0.4).toFixed(1) },
  };
}
