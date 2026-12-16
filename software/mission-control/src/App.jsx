import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import L from 'leaflet';
import {
  Activity, AlertTriangle, ArrowDownToLine, Cable, Check, ChevronDown, CircleHelp,
  Clock3, Compass, Cpu, Database, FileUp, Gauge, MapPin, Pause, Play, Radio,
  RotateCcw, Settings2, ShieldCheck, Signal, Thermometer, Waves, WifiOff,
} from 'lucide-react';
import { Line, LineChart, CartesianGrid, ResponsiveContainer, Tooltip, XAxis, YAxis } from 'recharts';
import { CSV_HEADER, packetToCsvRow, parseProbeBenchLine, parseTelemetryLine } from './protocol.js';
import { makeSimulatedFrame } from './simulator.js';
import { csvToFrames } from './csvReplay.js';
import BuoyModel from './BuoyModel.jsx';
import { openSerial, serialSupported } from './serial.js';

const MAX_PACKETS = 2000;
const NAV = [
  { id: 'overview', label: 'Overview', Icon: Activity },
  { id: 'telemetry', label: 'Telemetry', Icon: Gauge },
  { id: 'packets', label: 'Packets', Icon: Database },
  { id: 'settings', label: 'Settings', Icon: Settings2 },
];
const TIME_FMT = new Intl.DateTimeFormat('en-US', { hour: '2-digit', minute: '2-digit', second: '2-digit', hour12: false, timeZone: 'UTC' });
const LOCAL_TIME_FMT = new Intl.DateTimeFormat('en-US', { hour: '2-digit', minute: '2-digit', second: '2-digit', hour12: false });

function fmt(value, digits = 1, suffix = '') {
  return value === null || value === undefined ? '—' : `${Number(value).toFixed(digits)}${suffix}`;
}

function timeLabel(iso) {
  return iso ? TIME_FMT.format(new Date(iso)) : '—';
}

function ago(ms) {
  if (ms === null) return 'No packets';
  const sec = Math.max(0, Math.floor(ms / 1000));
  return sec < 60 ? `${sec}s ago` : `${Math.floor(sec / 60)}m ${sec % 60}s ago`;
}

function saveFile(name, contents, type) {
  const url = URL.createObjectURL(new Blob([contents], { type }));
  const anchor = document.createElement('a');
  anchor.href = url;
  anchor.download = name;
  anchor.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function TrackMap({ packets, mode, now, staleSeconds }) {
  const element = useRef(null);
  const map = useRef(null);
  const path = useRef(null);
  const marker = useRef(null);
  const centered = useRef(false);
  const latest = packets.at(-1);
  const current = latest?.gps.fix && latest.gps.lat !== null && latest.gps.lon !== null && (mode !== 'serial' || now - latest.receivedAt <= staleSeconds * 1000) ? latest : null;
  const points = useMemo(() => packets
    .filter((packet) => packet.gps.fix && packet.gps.lat !== null && packet.gps.lon !== null)
    .map((packet) => [packet.gps.lat, packet.gps.lon]), [packets]);

  useEffect(() => {
    if (!element.current || map.current) return undefined;
    map.current = L.map(element.current, { zoomControl: false, attributionControl: true }).setView([20, -90], 3);
    L.tileLayer('https://tile.openstreetmap.org/{z}/{x}/{y}.png', {
      maxZoom: 18,
      attribution: '&copy; OpenStreetMap contributors',
    }).addTo(map.current);
    L.control.zoom({ position: 'bottomright' }).addTo(map.current);
    path.current = L.polyline([], { color: '#087f72', weight: 3, opacity: 0.85 }).addTo(map.current);
    marker.current = L.circleMarker([0, 0], {
      radius: 8, color: '#fff', weight: 3, fillColor: '#d84f3c', fillOpacity: 1,
    }).addTo(map.current);
    marker.current.setStyle({ opacity: 0, fillOpacity: 0 });
    return () => { map.current?.remove(); map.current = null; };
  }, []);

  useEffect(() => {
    if (!map.current) return;
    path.current.setLatLngs(points);
    if (!current) { marker.current.setStyle({ opacity: 0, fillOpacity: 0 }); return; }
    marker.current.setLatLng([current.gps.lat, current.gps.lon]);
    marker.current.setStyle({ opacity: 1, fillOpacity: 1 });
    if (!centered.current) {
      map.current.setView(points.at(-1), 11);
      centered.current = true;
    } else {
      map.current.panTo(points.at(-1), { animate: true, duration: 0.8 });
    }
  }, [points, current]);

  useEffect(() => { centered.current = false; }, [mode]);

  const last = current;
  return (
    <section className="surface map-surface" aria-label="Buoy track map">
      <div className="surface-heading map-heading">
        <div><span className="eyebrow">POSITION</span><h2>Buoy track</h2></div>
        <span className="minor-tag"><MapPin size={14} /> {points.length ? `${points.length} fixes` : 'No GPS fix'}</span>
      </div>
      <div className="map-body" ref={element} />
      <div className="map-footer">
        <span>{last ? `${Math.abs(last.gps.lat).toFixed(5)}° ${last.gps.lat < 0 ? 'S' : 'N'}, ${Math.abs(last.gps.lon).toFixed(5)}° ${last.gps.lon < 0 ? 'W' : 'E'}` : 'Current position unavailable'}</span>
        <span>{mode === 'sim' ? 'SIMULATED TRACK' : last ? `UTC ${timeLabel(last.timeUtc)}` : 'AWAITING POSITION'}</span>
      </div>
    </section>
  );
}

function Metric({ icon: Icon, label, value, sub, tone = 'normal' }) {
  return (
    <div className={`metric metric-${tone}`}>
      <div className="metric-top"><span>{label}</span><Icon size={17} strokeWidth={1.8} /></div>
      <div className="metric-value">{value}</div>
      <div className="metric-sub">{sub}</div>
    </div>
  );
}

function TrendChart({ packets, large = false }) {
  const data = useMemo(() => packets.slice(-90).map((packet) => ({
    time: packet.system.elapsedMs != null ? `${(packet.system.elapsedMs / 1000).toFixed(1)}s` : timeLabel(packet.timeUtc ?? new Date(packet.receivedAt).toISOString()),
    timeSource: packet.system.elapsedMs != null ? 'elapsed' : packet.timeSource,
    water: packet.env.waterTempC,
    air: packet.env.airTempC,
    humidity: packet.env.humidityPct,
    seq: packet.seq,
  })), [packets]);
  return (
    <section className={`surface chart-surface ${large ? 'chart-large' : ''}`}>
      <div className="surface-heading">
        <div><span className="eyebrow">ENVIRONMENT</span><h2>Temperature history</h2></div>
        <div className="chart-legend"><span><i className="legend-water" /> Water</span><span><i className="legend-air" /> Air</span></div>
      </div>
      <div className="chart-body">
        {data.length < 2 ? <div className="empty-chart">Waiting for telemetry</div> : (
          <ResponsiveContainer width="100%" height="100%">
            <LineChart data={data} margin={{ top: 15, right: 12, bottom: 2, left: -18 }}>
              <CartesianGrid stroke="#e8eeed" vertical={false} />
              <XAxis dataKey="time" tick={{ fill: '#72817d', fontSize: 11 }} tickLine={false} axisLine={false} minTickGap={45} />
              <YAxis tick={{ fill: '#72817d', fontSize: 11 }} tickLine={false} axisLine={false} unit="°" domain={['dataMin - 2', 'dataMax + 2']} />
              <Tooltip contentStyle={{ border: '1px solid #dce5e2', borderRadius: 6, fontSize: 12 }} labelFormatter={(label, payload) => `${payload?.[0]?.payload?.timeSource === 'elapsed' ? 'Elapsed since startup' : payload?.[0]?.payload?.timeSource === 'computer' ? 'Computer receipt UTC' : 'Device UTC'} ${label} · Sample ${payload?.[0]?.payload?.seq ?? ''}`} />
              <Line type="monotone" dataKey="water" name="Water °C" stroke="#087f72" strokeWidth={2.5} dot={false} isAnimationActive={false} connectNulls={false} />
              <Line type="monotone" dataKey="air" name="Air °C" stroke="#dc6a43" strokeWidth={2} dot={false} isAnimationActive={false} connectNulls={false} />
            </LineChart>
          </ResponsiveContainer>
        )}
      </div>
    </section>
  );
}

function EventList({ events, compact = false }) {
  return (
    <div className="event-list">
      {events.length === 0 ? <div className="empty-list">No events in this session</div> : events.slice(0, compact ? 5 : 50).map((event) => (
        <div className="event-row" key={event.id}>
          <span className={`event-dot event-${event.level}`} />
          <div className="event-copy"><strong>{event.title}</strong><span>{event.detail}</span></div>
          <time>{timeLabel(event.time)}</time>
        </div>
      ))}
    </div>
  );
}

function MotionGauge({ label, value }) {
  const position = value == null ? null : 50 + Math.max(-45, Math.min(45, value)) / 45 * 45;
  return <div className="motion-gauge"><div className="motion-gauge-title"><span>{label}</span><strong>{fmt(value, 1, '°')}</strong></div><div className="motion-gauge-track"><span className="motion-gauge-center" />{position != null && <span className="motion-gauge-marker" style={{ left: `${position}%` }} />}</div><div className="motion-gauge-scale"><span>−45°</span><span>0°</span><span>+45°</span></div></div>;
}

function MotionView({ latest, mode }) {
  const imu = latest?.imu;
  const available = imu?.rollDeg != null && imu?.pitchDeg != null;
  return <section className="surface motion-panel">
    <div className="surface-heading"><div><span className="eyebrow">MOTION / ATTITUDE</span><h2>Buoy motion</h2></div><span className="minor-tag">{mode === 'sim' ? 'DEMO · simulated' : available ? mode === 'replay' ? 'REPLAY · file data' : 'LIVE · received' : 'No orientation data'}</span></div>
    <div className="motion-content"><div className="motion-views">
      {['front', 'isometric'].map((view) => <div className="motion-scene" key={view}>
        <BuoyModel key={`${view}-camera-3`} view={view} roll={available ? imu.rollDeg : null} pitch={available ? imu.pitchDeg : null} heading={available ? imu.headingDeg : null} />
        <span className="cad-view-label">{view === 'front' ? 'FRONT VIEW' : 'ISOMETRIC VIEW'}</span>
        {!available && <div className="motion-empty">Static model · waiting for roll and pitch</div>}
        <span className="cad-hint">Drag to orbit · scroll to zoom</span>
      </div>)}
    </div><div className="motion-readings"><MotionGauge label="ROLL" value={imu?.rollDeg} /><MotionGauge label="PITCH" value={imu?.pitchDeg} /><div><span>HEADING</span><strong>{fmt(imu?.headingDeg, 0, '°')}</strong></div><p>Acceleration X / Y / Z (m/s²): {fmt(imu?.accelX, 2)} / {fmt(imu?.accelY, 2)} / {fmt(imu?.accelZ, 2)}</p><p>Gyroscope X / Y / Z (°/s): {fmt(imu?.gyroX, 2)} / {fmt(imu?.gyroY, 2)} / {fmt(imu?.gyroZ, 2)}</p><p>Both views follow the same orientation. Gauge markers are limited to ±45°; numeric values show the full reading. IMU calibration remains to be verified.</p></div></div>
  </section>;
}

function Overview({ packets, events, mode, now, settings }) {
  const latest = packets.at(-1);
  const stale = latest && now - latest.receivedAt > settings.staleSeconds * 1000;
  return (
    <div className="view-stack">
      <div className="view-title-row"><div><span className="eyebrow">OPERATIONS / BUOY-01</span><h1>Overview</h1></div><div className="view-date">Local {LOCAL_TIME_FMT.format(new Date(now))}</div></div>
      <div className="status-strip">
        <div><span className="status-label">DATA SOURCE</span><strong>{mode === 'sim' ? 'Simulator' : mode === 'serial' ? latest?.source === 'probe-bench' ? 'Nucleo USB bench' : 'USB telemetry' : 'File replay'}</strong></div>
        <div><span className="status-label">LAST PACKET</span><strong>{latest ? ago(now - latest.receivedAt) : 'None'}</strong></div>
        <div className={latest && latest.gps.fix !== true ? 'strip-alert' : ''}><span className="status-label">GPS</span><strong>{latest?.gps.fix == null ? 'Unavailable' : latest.gps.fix ? `${latest.gps.sats ?? '—'} satellites` : 'No fix'}</strong></div>
        <div><span className="status-label">SESSION</span><strong>{packets.length.toLocaleString()} packets</strong></div>
        <div className={stale ? 'strip-alert' : ''}><span className="status-label">LINK</span><strong>{stale ? 'Stale' : latest ? 'Current' : 'Waiting'}</strong></div>
      </div>
      <div className="overview-grid">
        <TrackMap packets={packets} mode={mode} now={now} staleSeconds={settings.staleSeconds} />
        <div className="readings-panel">
          <div className="section-heading"><span className="eyebrow">LATEST READINGS</span><span>{latest ? `Packet ${latest.seq}` : 'No packet'}</span></div>
          <div className="metric-grid">
            <Metric icon={Waves} label="Water temp" value={fmt(latest?.env.waterTempC, 1, ' °C')} sub="DS18B20 probe" tone="water" />
            <Metric icon={Thermometer} label="Air temp" value={fmt(latest?.env.airTempC, 1, ' °C')} sub="SHT31 sensor" tone="air" />
            <Metric icon={Activity} label="Humidity" value={fmt(latest?.env.humidityPct, 0, ' %')} sub="Relative humidity" />
            <Metric icon={Compass} label="Heading" value={fmt(latest?.imu.headingDeg, 0, '°')} sub={mode === 'sim' ? 'Simulated orientation' : 'IMU orientation'} />
            <Metric icon={Signal} label="RSSI" value={fmt(latest?.link.rssiDbm, 0, ' dBm')} sub={`SNR ${fmt(latest?.link.snrDb, 1, ' dB')}`} />
            <Metric icon={Database} label="SD logging" value={latest?.storage.logging === null || latest?.storage.logging === undefined ? '—' : latest.storage.logging ? 'Active' : 'Off'} sub={latest?.storage.sdReady === false ? 'Card not ready' : 'On-buoy storage'} tone={latest?.storage.sdReady === false ? 'warning' : 'normal'} />
          </div>
          <div className="power-note"><CircleHelp size={16} /><span>Battery and solar measurements are not wired on the Rev C shield.</span></div>
        </div>
      </div>
      <MotionView latest={latest} mode={mode} />
      <div className="lower-grid">
        <TrendChart packets={packets} />
        <section className="surface events-surface"><div className="surface-heading"><div><span className="eyebrow">SYSTEM</span><h2>Recent events</h2></div><span className="count-label">{events.length}</span></div><EventList events={events} compact /></section>
      </div>
    </div>
  );
}

function TelemetryView({ packets, now, settings }) {
  const latest = packets.at(-1);
  return <div className="view-stack">
    <div className="view-title-row"><div><span className="eyebrow">SENSOR STREAM</span><h1>Telemetry</h1></div><span className="minor-tag"><Clock3 size={14} /> {latest ? ago(now - latest.receivedAt) : 'No packets'}</span></div>
    <TrendChart packets={packets} large />
    <div className="telemetry-lower">
      <section className="surface detail-panel"><div className="surface-heading"><div><span className="eyebrow">ENVIRONMENT</span><h2>Sensor values</h2></div></div><dl className="detail-list">
        <div><dt>Water temperature</dt><dd>{fmt(latest?.env.waterTempC, 2, ' °C')}</dd></div>
        <div><dt>Air temperature</dt><dd>{fmt(latest?.env.airTempC, 2, ' °C')}</dd></div>
        <div><dt>Relative humidity</dt><dd>{fmt(latest?.env.humidityPct, 1, ' %')}</dd></div>
        <div><dt>Water high alert</dt><dd>{settings.waterHighC.toFixed(1)} °C</dd></div>
      </dl></section>
      <section className="surface detail-panel"><div className="surface-heading"><div><span className="eyebrow">NAVIGATION / MOTION</span><h2>Position and attitude</h2></div></div><dl className="detail-list">
        <div><dt>Latitude</dt><dd>{fmt(latest?.gps.lat, 6, '°')}</dd></div>
        <div><dt>Longitude</dt><dd>{fmt(latest?.gps.lon, 6, '°')}</dd></div>
        <div><dt>Satellites</dt><dd>{latest?.gps.sats ?? '—'}</dd></div>
        <div><dt>Wave IMU</dt><dd>Integration requires hardware validation</dd></div>
      </dl></section>
      <section className="surface detail-panel"><div className="surface-heading"><div><span className="eyebrow">SYSTEM</span><h2>Telemetry availability</h2></div></div><dl className="detail-list">
        <div><dt>Radio RSSI / SNR</dt><dd>{fmt(latest?.link.rssiDbm, 0, ' dBm')} / {fmt(latest?.link.snrDb, 1, ' dB')}</dd></div>
        <div><dt>SD card ready</dt><dd>{latest?.storage.sdReady == null ? '—' : latest.storage.sdReady ? 'Yes' : 'No'}</dd></div>
        <div><dt>RTC detected</dt><dd>{latest?.system.rtcPresent == null ? '—' : latest.system.rtcPresent ? 'Yes' : 'No'}</dd></div>
        <div><dt>RTC calendar (unverified)</dt><dd>{latest?.system.rtcCalendarUnverified ?? '—'}</dd></div>
        <div><dt>Elapsed since startup</dt><dd>{latest?.system.elapsedMs == null ? '—' : `${(latest.system.elapsedMs / 1000).toFixed(1)} s`}</dd></div>
        <div><dt>RTC oscillator stopped</dt><dd>{latest?.system.rtcLostPower == null ? '—' : latest.system.rtcLostPower ? 'Yes' : 'No'}</dd></div>
        <div><dt>Battery voltage</dt><dd>Not instrumented</dd></div>
        <div><dt>Solar input</dt><dd>Not instrumented</dd></div>
      </dl></section>
    </div>
  </div>;
}

function PacketView({ packets, events, invalidCount, onImport, onExport, onClear, replayRunning, onReplayToggle, mode }) {
  const input = useRef(null);
  return <div className="view-stack">
    <div className="view-title-row"><div><span className="eyebrow">SESSION RECORD</span><h1>Packets</h1></div><div className="action-row">
      <input ref={input} type="file" accept=".ndjson,.jsonl,.txt,.csv" hidden onChange={(event) => { const file = event.target.files?.[0]; if (file) onImport(file); event.target.value = ''; }} />
      <button className="button secondary" onClick={() => input.current?.click()}><FileUp size={16} /> Import</button>
      <button className="button secondary" onClick={onExport} disabled={!packets.length}><ArrowDownToLine size={16} /> CSV</button>
      <button className="icon-button" title="Clear session" aria-label="Clear session" onClick={onClear}><RotateCcw size={17} /></button>
    </div></div>
    <div className="packet-summary"><span><strong>{packets.length}</strong> valid packets</span><span><strong>{invalidCount}</strong> rejected lines</span><span><strong>{events.filter((event) => event.level === 'warning').length}</strong> warnings</span>{mode === 'replay' && <button className="text-button" onClick={onReplayToggle}>{replayRunning ? <Pause size={15} /> : <Play size={15} />}{replayRunning ? 'Pause replay' : 'Resume replay'}</button>}</div>
    <section className="surface table-surface"><div className="surface-heading"><div><span className="eyebrow">RECEIVED DATA</span><h2>Packet log</h2></div><span className="count-label">Newest first</span></div>
      <div className="table-wrap"><table><thead><tr><th>UTC / source</th><th>Seq</th><th>Device</th><th>Position</th><th>Water</th><th>Air</th><th>RSSI</th><th>Storage</th></tr></thead><tbody>
        {packets.length ? [...packets].reverse().slice(0, 200).map((packet, index) => <tr key={`${packet.deviceId}-${packet.seq}-${index}`}><td>{packet.timeSource === 'computer' ? `${timeLabel(new Date(packet.receivedAt).toISOString())} (PC)` : timeLabel(packet.timeUtc)}</td><td>{packet.seq}{packet.sequenceSource === 'computer' ? ' (PC)' : ''}</td><td>{packet.deviceId}</td><td>{packet.gps.fix ? `${packet.gps.lat?.toFixed(4)}, ${packet.gps.lon?.toFixed(4)}` : packet.gps.fix === false ? 'No fix' : '—'}</td><td>{fmt(packet.env.waterTempC, 1, ' °C')}</td><td>{fmt(packet.env.airTempC, 1, ' °C')}</td><td>{fmt(packet.link.rssiDbm, 0, ' dBm')}</td><td>{packet.storage.logging == null ? '—' : packet.storage.logging ? 'Logging' : 'Off'}</td></tr>) : <tr><td colSpan="8" className="table-empty">No packets in this session</td></tr>}
      </tbody></table></div>
    </section>
    <section className="surface events-full"><div className="surface-heading"><div><span className="eyebrow">DIAGNOSTICS</span><h2>Event log</h2></div></div><EventList events={events} /></section>
  </div>;
}

function SettingsView({ settings, setSettings, mode, supported }) {
  const setNumber = (key, min, max) => (event) => {
    const value = Number(event.target.value);
    if (Number.isFinite(value)) setSettings((previous) => ({ ...previous, [key]: Math.min(max, Math.max(min, value)) }));
  };
  return <div className="view-stack">
    <div className="view-title-row"><div><span className="eyebrow">LOCAL CONSOLE</span><h1>Settings</h1></div></div>
    <div className="settings-grid">
      <section className="surface settings-section"><div className="surface-heading"><div><span className="eyebrow">ALERTS</span><h2>Thresholds</h2></div></div>
        <label className="field"><span>Stale link after</span><div className="input-unit"><input type="number" min="5" max="600" step="5" value={settings.staleSeconds} onChange={setNumber('staleSeconds', 5, 600)} /><span>seconds</span></div></label>
        <label className="field"><span>Water temperature high</span><div className="input-unit"><input type="number" min="-20" max="100" step="0.5" value={settings.waterHighC} onChange={setNumber('waterHighC', -20, 100)} /><span>°C</span></div></label>
        <label className="field"><span>Weak link below</span><div className="input-unit"><input type="number" min="-150" max="-30" step="1" value={settings.rssiLowDbm} onChange={setNumber('rssiLowDbm', -150, -30)} /><span>dBm</span></div></label>
      </section>
      <section className="surface settings-section"><div className="surface-heading"><div><span className="eyebrow">RECEIVER</span><h2>USB Serial</h2></div></div>
        <dl className="detail-list"><div><dt>Mode</dt><dd>{mode === 'serial' ? 'USB' : mode === 'sim' ? 'Simulator' : 'Replay'}</dd></div><div><dt>Baud</dt><dd>115200</dd></div><div><dt>Browser support</dt><dd>{supported ? 'Available' : 'Unavailable here'}</dd></div><div><dt>Packet format</dt><dd>NDJSON v1 or DS18B20 bench</dd></div></dl>
        <p className="settings-note">USB is read-only. Bench readings use the computer's receipt time and sample counter; other sensor values remain unavailable.</p>
      </section>
      <section className="surface settings-section hardware-section"><div className="surface-heading"><div><span className="eyebrow">PLATFORM</span><h2>Rev C shield</h2></div></div>
        <div className="hardware-content"><img src="/pcb-3d.png" alt="KiCad rendering of the Rev C micro buoy shield PCB" /><div><p>For the bench test, connect the Nucleo directly over USB. The planned shore station uses a Feather RP2040 RFM95 receiver.</p><p className="settings-note">IMU orientation and mounting require hardware validation. Heading requires magnetometer calibration.</p></div></div>
      </section>
    </div>
  </div>;
}

export default function App() {
  const [view, setView] = useState('overview');
  const [mode, setMode] = useState('sim');
  const [simRunning, setSimRunning] = useState(true);
  const [replayRunning, setReplayRunning] = useState(false);
  const [replayFrames, setReplayFrames] = useState([]);
  const [serialConnected, setSerialConnected] = useState(false);
  const [packets, setPackets] = useState([]);
  const [events, setEvents] = useState([]);
  const [invalidCount, setInvalidCount] = useState(0);
  const [now, setNow] = useState(Date.now());
  const [settings, setSettings] = useState({ staleSeconds: 30, waterHighC: 32, rssiLowDbm: -105 });
  const serialHandle = useRef(null);
  const seqRef = useRef(0);
  const benchSeqRef = useRef(0);
  const lastSeqRef = useRef(new Map());
  const lastPacketRef = useRef(null);
  const replayIndexRef = useRef(0);
  const eventIdRef = useRef(0);

  const pushEvent = useCallback((level, title, detail) => {
    setEvents((previous) => [{ id: ++eventIdRef.current, level, title, detail, time: new Date().toISOString() }, ...previous].slice(0, 300));
  }, []);

  const acceptPacket = useCallback((packet) => {
    const sequenceKey = `${packet.deviceId}:${packet.sessionId ?? 'legacy'}`;
    const lastSeq = lastSeqRef.current.get(sequenceKey);
    const previousPacket = lastPacketRef.current;
    if (lastSeq !== undefined && packet.seq > lastSeq + 1) pushEvent('warning', 'Sequence gap', `${packet.deviceId}: expected ${lastSeq + 1}, received ${packet.seq}`);
    if (lastSeq !== undefined && packet.seq <= lastSeq) pushEvent('warning', 'Out-of-order packet', `${packet.deviceId}: received sequence ${packet.seq}`);
    lastSeqRef.current.set(sequenceKey, Math.max(lastSeq ?? -1, packet.seq));
    lastPacketRef.current = packet;
    setPackets((previous) => [...previous, packet].slice(-MAX_PACKETS));
    if (packet.gps.fix === false && previousPacket?.gps.fix !== false) pushEvent('warning', 'GPS fix lost', `${packet.deviceId} has no current fix`);
    if (packet.gps.fix === null && previousPacket?.gps.fix !== null) pushEvent('warning', 'GPS status unavailable', `${packet.deviceId} is not reporting a GPS status`);
    if (packet.storage.sdReady === false && previousPacket?.storage.sdReady !== false) pushEvent('warning', 'SD card unavailable', `${packet.deviceId} reports storage not ready`);
    if (packet.env.waterTempC !== null && packet.env.waterTempC > settings.waterHighC && (previousPacket?.env.waterTempC ?? -Infinity) <= settings.waterHighC) pushEvent('warning', 'High water temperature', `${packet.env.waterTempC.toFixed(1)} °C from ${packet.deviceId}`);
    if (packet.link.rssiDbm !== null && packet.link.rssiDbm < settings.rssiLowDbm && (previousPacket?.link.rssiDbm ?? Infinity) >= settings.rssiLowDbm) pushEvent('warning', 'Weak radio link', `${packet.link.rssiDbm.toFixed(0)} dBm from ${packet.deviceId}`);
  }, [pushEvent, settings.waterHighC, settings.rssiLowDbm]);

  const ingestLine = useCallback((line) => {
    try { acceptPacket(parseTelemetryLine(line)); }
    catch (error) { setInvalidCount((n) => n + 1); pushEvent('warning', 'Packet rejected', error.message); }
  }, [acceptPacket, pushEvent]);

  const ingestSerialLine = useCallback((line) => {
    if (line.startsWith('DS18B20 ')) {
      try { acceptPacket(parseProbeBenchLine(line, Date.now(), benchSeqRef.current++)); }
      catch (error) { setInvalidCount((n) => n + 1); pushEvent('warning', 'Probe reading rejected', error.message); }
    } else if (line.startsWith('NO SENSOR:') || line.startsWith('ERROR:')) {
      pushEvent('warning', 'Probe diagnostic', line);
    } else if (line.startsWith('{')) {
      ingestLine(line);
    }
    // The Nucleo's startup text is informational, not a malformed packet.
  }, [acceptPacket, ingestLine, pushEvent]);

  useEffect(() => {
    const timer = setInterval(() => setNow(Date.now()), 1000);
    return () => clearInterval(timer);
  }, []);

  useEffect(() => {
    if (mode !== 'sim' || !simRunning) return undefined;
    const send = () => ingestLine(JSON.stringify(makeSimulatedFrame(seqRef.current++)));
    if (!packets.length && seqRef.current === 0) send();
    const timer = setInterval(send, 1000);
    return () => clearInterval(timer);
  }, [mode, simRunning, ingestLine]);

  useEffect(() => {
    if (mode !== 'replay' || !replayRunning || replayFrames.length === 0) return undefined;
    const timer = setInterval(() => {
      if (replayIndexRef.current >= replayFrames.length) { setReplayRunning(false); pushEvent('info', 'Replay complete', `${replayFrames.length} lines processed`); return; }
      ingestLine(replayFrames[replayIndexRef.current++]);
    }, 550);
    return () => clearInterval(timer);
  }, [mode, replayRunning, replayFrames, ingestLine, pushEvent]);

  useEffect(() => () => { serialHandle.current?.close(); }, []);

  const changeMode = async (next) => {
    if (next === mode) return;
    setSimRunning(false);
    setReplayRunning(false);
    if (serialHandle.current) { await serialHandle.current.close(); serialHandle.current = null; }
    setSerialConnected(false);
    setPackets([]);
    setInvalidCount(0);
    lastSeqRef.current.clear();
    lastPacketRef.current = null;
    benchSeqRef.current = 0;
    setMode(next);
    if (next === 'sim') { seqRef.current = 0; setSimRunning(true); pushEvent('info', 'Simulator selected', 'Synthetic buoy data is active'); }
    if (next === 'serial') pushEvent('info', 'USB mode selected', 'Waiting for Nucleo bench data or shore receiver');
  };

  const connect = async () => {
    if (serialHandle.current) { await serialHandle.current.close(); serialHandle.current = null; setSerialConnected(false); return; }
    try {
      const handle = await openSerial(ingestSerialLine, (error) => pushEvent('warning', 'Serial error', error.message), () => { setSerialConnected(false); serialHandle.current = null; });
      serialHandle.current = handle;
      setSerialConnected(true);
      pushEvent('info', 'USB connected', 'Nucleo bench or shore receiver at 115200 baud');
    } catch (error) {
      if (error.name !== 'NotFoundError') pushEvent('warning', 'Connection failed', error.message);
    }
  };

  const importFile = async (file) => {
    let lines;
    try {
      const text = await file.text();
      lines = file.name.toLowerCase().endsWith('.csv') ? csvToFrames(text) : text.split(/\r?\n/).map((line) => line.trim()).filter(Boolean);
    } catch (error) { pushEvent('warning', 'Replay import failed', error.message); return; }
    if (!lines.length) { pushEvent('warning', 'Empty replay', file.name); return; }
    if (lines.length > 10000) { pushEvent('warning', 'Replay too large', 'Limit is 10,000 lines per file'); return; }
    await changeMode('replay');
    setPackets([]); setInvalidCount(0); lastSeqRef.current.clear(); lastPacketRef.current = null;
    replayIndexRef.current = 0;
    setReplayFrames(lines);
    setReplayRunning(true);
    pushEvent('info', 'Replay loaded', `${file.name} · ${lines.length} lines`);
    setView('packets');
  };

  const clearSession = () => { setPackets([]); setEvents([]); setInvalidCount(0); lastSeqRef.current.clear(); lastPacketRef.current = null; seqRef.current = 0; };
  const exportCsv = () => saveFile(`vital-buoy-${new Date().toISOString().replace(/[:.]/g, '-')}.csv`, [CSV_HEADER, ...packets.map(packetToCsvRow)].join('\n'), 'text/csv;charset=utf-8');
  const latest = packets.at(-1);
  const stale = latest && now - latest.receivedAt > settings.staleSeconds * 1000;
  const alerts = [
    stale && 'Telemetry stale',
    latest?.gps.fix === false && 'GPS fix lost',
    latest && latest.gps.fix === null && 'GPS status unavailable',
    latest?.storage.sdReady === false && 'SD card unavailable',
    latest?.env.waterTempC != null && latest.env.waterTempC > settings.waterHighC && 'Water temperature high',
    latest?.link.rssiDbm != null && latest.link.rssiDbm < settings.rssiLowDbm && 'Weak radio link',
  ].filter(Boolean);
  const status = mode === 'sim' ? simRunning ? 'Simulating' : 'Paused' : mode === 'serial' ? serialConnected ? 'USB connected' : 'USB disconnected' : replayRunning ? 'Replaying' : 'Replay paused';

  return <div className="app-shell">
    <aside className="sidebar">
      <div className="brand"><div><strong>MICRO BUOY</strong></div></div>
      <div className="sidebar-group-label">NAVIGATION</div>
      <nav className="side-nav" aria-label="Main navigation">{NAV.map(({ id, label, Icon }) => <button key={id} className={`nav-item ${view === id ? 'active' : ''}`} onClick={() => setView(id)}><Icon size={18} strokeWidth={1.9} /><span>{label}</span></button>)}</nav>
      <div className="sidebar-bottom"><div className="station-icon"><Radio size={18} /></div><div><strong>BUOY-01</strong><span>Rev C shield</span></div><ChevronDown size={15} /></div>
    </aside>

    <div className="main-column">
      <header className="topbar">
        <div className="topbar-left"><span className="topbar-title">Micro Buoy Mission Control</span><span className="topbar-divider" /><span className="topbar-sub">NASA VITAL · Shore station</span></div>
        <div className="topbar-right"><span className={`mode-pill ${mode === 'sim' ? 'mode-sim' : mode === 'serial' && serialConnected ? 'mode-live' : ''}`}><span className="pulse-dot" />{mode === 'sim' ? 'SIMULATION' : mode === 'replay' ? 'REPLAY' : serialConnected ? 'LIVE USB' : 'USB IDLE'}</span><span className="topbar-clock">{LOCAL_TIME_FMT.format(new Date(now))} Local</span></div>
      </header>
      <div className="controlbar"><div className="segmented" aria-label="Data source"><button className={mode === 'sim' ? 'selected' : ''} onClick={() => changeMode('sim')}><Activity size={15} /> Simulator</button><button className={mode === 'serial' ? 'selected' : ''} onClick={() => changeMode('serial')}><Cable size={15} /> USB Serial</button><button className={mode === 'replay' ? 'selected' : ''} onClick={() => changeMode('replay')}><FileUp size={15} /> Replay</button></div><div className="controlbar-right"><span className="control-status"><span className={`control-dot ${status === 'USB connected' || status === 'Simulating' || status === 'Replaying' ? 'is-on' : ''}`} />{status}</span>{mode === 'sim' && <button className="button primary" onClick={() => setSimRunning((value) => !value)}>{simRunning ? <Pause size={15} /> : <Play size={15} />}{simRunning ? 'Pause' : 'Resume'}</button>}{mode === 'serial' && <button className="button primary" onClick={connect} title={serialSupported() ? 'Open the USB serial port' : 'Use Chrome or Edge on localhost for Web Serial'} disabled={!serialSupported() && !serialConnected}>{serialConnected ? <WifiOff size={15} /> : <Cable size={15} />}{serialConnected ? 'Disconnect' : 'Connect USB'}</button>}{mode === 'replay' && <button className="button primary" onClick={() => setView('packets')}><FileUp size={15} /> Open packets</button>}</div></div>
      <main className="content">
        {alerts.length > 0 && <div className="alert-banner" role="status"><AlertTriangle size={17} /><strong>{alerts.length} active alert{alerts.length > 1 ? 's' : ''}</strong><span>{alerts.join(' · ')}</span></div>}
        {view === 'overview' && <Overview packets={packets} events={events} mode={mode} now={now} settings={settings} />}
        {view === 'telemetry' && <TelemetryView packets={packets} now={now} settings={settings} />}
        {view === 'packets' && <PacketView packets={packets} events={events} invalidCount={invalidCount} onImport={importFile} onExport={exportCsv} onClear={clearSession} replayRunning={replayRunning} onReplayToggle={() => setReplayRunning((value) => !value)} mode={mode} />}
        {view === 'settings' && <SettingsView settings={settings} setSettings={setSettings} mode={mode} supported={serialSupported()} />}
      </main>
      <footer className="app-footer"><span><ShieldCheck size={14} /> Local session</span><span>Telemetry v1 · {packets.length} packets · {invalidCount} rejected</span></footer>
    </div>
  </div>;
}
