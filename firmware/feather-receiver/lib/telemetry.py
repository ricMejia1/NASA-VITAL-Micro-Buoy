import time
from nmea_rmc import parse_rmc

def expand(raw, rssi, snr):
    if not isinstance(raw, dict):
        raise ValueError("Packet must be an object")
    if not ((raw.get("v") == 1 and raw.get("type") is None) or (raw.get("v") == 2 and raw.get("type") == "main") or (raw.get("v") == 3 and raw.get("k") == "a" and 'type' not in raw)) or raw.get("id") != "BUOY-01":
        raise ValueError("Unsupported packet")
    if not isinstance(raw.get("n"), int) or isinstance(raw.get("n"), bool) or raw["n"] < 0:
        raise ValueError("Missing or invalid sequence")
    timestamp = raw.get("t")
    if isinstance(timestamp, str):
        if len(timestamp) != 20 or timestamp[4] != '-' or timestamp[7] != '-' or timestamp[10] != 'T' or timestamp[13] != ':' or timestamp[16] != ':' or timestamp[19] != 'Z' or not (timestamp[:4]+timestamp[5:7]+timestamp[8:10]+timestamp[11:13]+timestamp[14:16]+timestamp[17:19]).isdigit(): raise ValueError('Invalid UTC time')
        try:
            y, m, d = int(timestamp[:4]), int(timestamp[5:7]), int(timestamp[8:10])
            h, minute, sec = int(timestamp[11:13]), int(timestamp[14:16]), int(timestamp[17:19])
            days = (31, 29 if y % 4 == 0 and (y % 100 != 0 or y % 400 == 0) else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)
            if not (2000 <= y <= 2099 and 1 <= m <= 12 and 1 <= d <= days[m-1] and h < 24 and minute < 60 and sec < 60): raise ValueError('Invalid UTC time')
        except (ValueError, IndexError): raise ValueError('Invalid UTC time')
        utc = timestamp
    elif timestamp is None:
        utc = None
    elif isinstance(timestamp, int) and not isinstance(timestamp, bool) and timestamp >= 0:
        utc = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(timestamp))
    else: raise ValueError('Invalid UTC time')
    fix = raw.get("gf")
    if fix is not None and (isinstance(fix, bool) or not isinstance(fix, int) or fix not in (0, 1)):
        raise ValueError("Invalid GPS fix status")
    if fix == 1 and (raw.get("lat") is None or raw.get("lon") is None):
        raise ValueError("GPS fix requires coordinates")
    for key, limit in (("lat",90), ("lon",180)):
        value = raw.get(key)
        if value is not None and (isinstance(value, bool) or not isinstance(value, (int, float)) or not -limit <= value <= limit): raise ValueError('Invalid GPS coordinates')
    if fix != 1 and (raw.get('lat') is not None or raw.get('lon') is not None): raise ValueError('Coordinates without fix')
    sat = raw.get('sat')
    if sat is not None and (isinstance(sat, bool) or not isinstance(sat, int) or not 0 <= sat <= 99 or fix != 1): raise ValueError('Invalid satellite count')
    for key in ('sd','lg'):
        if raw.get(key) is not None and (isinstance(raw[key], bool) or raw[key] not in (0,1)): raise ValueError('Invalid storage status')
    gps_data = {"fix": bool(fix) if fix is not None else None,
                "lat": raw.get("lat"), "lon": raw.get("lon"), "sats": raw.get("sat")}
    if "rmc" in raw:
        try:
            gps_data.update(parse_rmc(raw["rmc"]))
        except (ValueError, TypeError, OverflowError):
            # Do not discard a real water reading when GPS data is malformed.
            gps_data.update({"fix": None, "lat": None, "lon": None})
    return {
        "type": "telemetry",
        "schema": 1,
        "device_id": raw["id"],
        "seq": raw["n"],
        "session_id": raw.get("sid") if raw.get("v") == 3 else None,
        "time_utc": utc,
        "gps": gps_data,
        "gps_diagnostic": {"bytes": raw.get("gb"), "rmc_seen": raw.get("gr"), "uart_errors": raw.get("ge"), "dropped": raw.get("gd"), "pin_high_samples": raw.get("gh"), "pin_low_samples": raw.get("gl")},
        "env": {
            "water_temp_c": raw.get("wt"),
            "air_temp_c": raw.get("at"),
            "humidity_pct": raw.get("rh"),
        },
        "imu": {
            "heading_deg": raw.get("hd"),
            "roll_deg": raw.get("rl"),
            "pitch_deg": raw.get("pt"),
        },
        "storage": {
            "sd_ready": bool(raw["sd"]) if "sd" in raw else None,
            "logging": bool(raw["lg"]) if "lg" in raw else None,
        },
        "link": {
            "rssi_dbm": rssi,
            "snr_db": snr,
        },
    }


class Assembler:
    # At most one sample is held; old or duplicate frames cannot be paired.
    def __init__(self, timeout=3.0):
        self.timeout = timeout
        self.pending = {}
        self.emitted = -1
        self.last_input = None
        self.active_session = None
        self.highest_session = 0

    def expire(self, now):
        output = []
        for key in list(self.pending):
            entry = self.pending[key]
            if now - entry['at'] >= self.timeout:
                if entry.get('main') and key > self.emitted:
                    output.append(entry['main'])
                    self.emitted = key
                del self.pending[key]
        return output

    def ingest(self, raw, now, rssi, snr):
        if self.last_input is not None and now - self.last_input > 30.0 and self.active_session is None:
            self.pending.clear()
            self.emitted = -1
        out = self.expire(now)
        if not isinstance(raw, dict) or raw.get('id') != 'BUOY-01':
            raise ValueError('invalid device')
        n = raw.get('n')
        if isinstance(n, bool) or not isinstance(n, int) or n < 0 or n > 4294967295:
            raise ValueError('invalid sample')
        version = raw.get('v')
        kind = raw.get('type')
        if version == 3 and 'type' not in raw:
            kind = {'a':'main','b':'motion'}.get(raw.get('k'))
        if version == 1 and kind is None:
            frame = expand(raw, rssi, snr); part = 'legacy'
        elif version in (2,3) and kind == 'main':
            frame = expand(raw, rssi, snr); part = 'main'
        elif version in (2,3) and kind == 'motion':
            part = 'motion'; frame = {}
            for short, long in (('ax','accel_x_mps2'),('ay','accel_y_mps2'),('az','accel_z_mps2'),('gx','gyro_x_dps'),('gy','gyro_y_dps'),('gz','gyro_z_dps')):
                if short not in raw: raise ValueError('missing motion field')
                v = raw[short]
                if v is not None and (isinstance(v, bool) or not isinstance(v, (int,float)) or not -10000 <= v <= 10000): raise ValueError('invalid motion')
                frame[long] = v
        else: raise ValueError('unsupported packet')
        if version == 3:
            sid = raw.get('sid')
            if not isinstance(sid,str) or len(sid)!=8 or any(c not in '0123456789ABCDEF' for c in sid) or sid=='00000000': raise ValueError('invalid session')
            number = int(sid,16)
            if number < self.highest_session: return out
            if self.active_session != sid:
                if number <= self.highest_session: return out
                self.highest_session=number; self.active_session=sid
                self.pending.clear(); self.emitted=-1
        else:
            if 'sid' in raw: raise ValueError('unexpected legacy session')
            if self.active_session is not None:
                if self.last_input is None or now-self.last_input <= 30.0: return out
                self.active_session=None; self.pending.clear(); self.emitted=-1
        if n <= self.emitted: return out
        self.last_input = now
        if version == 2 and part == 'motion':
            # No boot identity: never attach this to a main sample.
            return out
        if part == 'legacy' or (version == 2 and part == 'main'):
            # Sessionless main frames are standalone, with no motion merging.
            out.append(frame); self.emitted = n
            for old in list(self.pending):
                if old <= n: del self.pending[old]
            return out
        entry = self.pending.setdefault(n, {'at':now})
        if part in entry: return out
        entry[part] = frame
        if 'main' in entry and 'motion' in entry:
            entry['main']['imu'].update(entry['motion'])
            out.append(entry['main'])
            self.emitted = n
            for old in list(self.pending):
                if old <= n: del self.pending[old]
        # Bound memory even under a stream of unmatched packet numbers.
        while len(self.pending) > 8:
            del self.pending[min(self.pending)]
        return out
