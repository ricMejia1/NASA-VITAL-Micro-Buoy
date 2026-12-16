# Mission Control

From `software/mission-control`, run:

```sh
npm ci
node --test test/*.test.js
npm run dev
```

Open the local URL Vite prints. **Simulator** provides synthetic readings. For **USB Serial**, connect the Feather receiver and select its port in Chrome or Edge. **Replay** accepts compatible buoy CSV files. Use `npm run build` for a production bundle. The final archive contains the browser application and the [Feather receiver](../firmware/feather-receiver/). There is no standalone backend service in this package.

[See the simulator screenshot](../media/mission-control-simulated.png). The screenshot was captured from the local dashboard with synthetic values and network access blocked for external map tiles.

[Telemetry details](mission-control/docs/telemetry-v1.md) · [CSV and motion replay](mission-control/docs/motion-replay.md) · [Synthetic packet](../docs/simulated-packet.json)
