# NASA VITAL Micro Buoy

**Texas A&M University · ESET 419/420 capstone · 2026**<br>
**Ricardo Mejia · Hardware Engineer**

A student engineering team built a modular, solar-assisted freshwater monitoring buoy for the NASA VITAL research use case. The prototype combined a 3D-printed hull with a removable electronics core, onboard microSD logging, and a 915 MHz LoRa link to a laptop dashboard.

<p>
  <img src="media/prototype-assembled.jpg" alt="Assembled black micro buoy with a solar panel on the superstructure" width="280">
  <img src="media/prototype-sensor-core.jpg" alt="Installed sensor electronics, cabling and carrier viewed from above" width="300">
</p>

*Assembled capstone prototype and installed sensor core. Photographs from the final technical presentation.*

## My hardware contributions

I worked on the KiCad shield and motherboard iterations, power and sensor interfaces, and the integration between the electronics, STM32 firmware, and shore telemetry. I helped bring up and troubleshoot the sensor core, supported Mission Control development and team testing, and contributed buoyancy and ballast calculations using measured subassembly weights. The hull, firmware, dashboard, and validation were team deliverables.

## System architecture

```mermaid
flowchart LR
    Solar["Solar panels"] --> Power["Charge controller and battery"]
    Power --> Core["STM32 NUCLEO-F446RE + Rev C shield"]
    Sensors["Water temperature, air temperature and humidity, GPS, IMU, RTC"] --> Core
    Core --> SD["microSD logging"]
    Core --> Radio["915 MHz LoRa"]
    Radio --> Feather["Feather RP2040 shore receiver"]
    Feather -->|"USB serial"| MC["Mission Control dashboard"]
    SD -. "CSV replay" .-> MC
```

The shield routed power and signal connections between the Nucleo and the breakout modules. The integrated source collected samples approximately every five seconds in prototype operation. It was designed to record a fuller sample locally and send selected fields over LoRa. The shore receiver translated radio frames for the browser over USB serial. Mission Control supports live serial input, simulation, and CSV replay. The final package runs locally and contains no separately deployed backend. [Telemetry protocol](docs/telemetry-protocol.md) · [Dashboard setup](software/README.md)

## PCB development

| Design | What it shows |
| --- | --- |
| [Early schematics](hardware/early-schematics/) | Shield, power, and module wiring iterations plus the early integrated motherboard concept. |
| [Rev C and C-D2](hardware/README.md) | Design history for the removable Nucleo shield. The final archive preserves the two-layer layout, system-power sheets, and module harness schematics. The report lists a nominal 55 × 62 mm board. |
| [Preliminary motherboard Rev 2](hardware/motherboard-rev2-preliminary/) | A separate integration study for the MCU, USB, power, Wi-Fi, LoRa, storage, sensing, and expansion. The project includes its own symbols, footprints, and design rules. The demonstrated prototype used the Rev C shield. |

<p>
  <img src="media/rev-c-shield-on-nucleo.jpg" alt="Fabricated purple Rev C shield fitted to the STM32 Nucleo" width="280">
  <img src="media/motherboard-rev2-front-layout.png" alt="Front layout of the preliminary integrated Rev 2 motherboard" width="420">
</p>

*Fabricated Rev C shield on the Nucleo and the preliminary Rev 2 layout. [Rev C KiCad render](media/rev-c-shield-render.jpg).*

![Mission Control overview with simulated position, environmental readings, radio status, and buoy orientation](media/mission-control-simulated.png)

*Mission Control running in Simulator mode. All telemetry shown is synthetic.* [Simulator and replay setup](software/README.md)

## Buoyancy and ballast

An early 30%-scale float trial rolled an open hull onto its side. Later trials with the superstructure installed and a different ballast configuration showed upright flotation. Both variables changed between trials, so the observations could not isolate the effect of ballast.

For the Rev 9 analysis, I used measured subassembly weights and evaluated how loose BB ballast low in the hull affected the righting arm. In the recovered model, **3.0 lb** was the lowest sampled added mass with a positive righting arm at both 15° and 30°. The **3.5 lb** case increased the modeled righting arm and used roughly 98% of estimated compartment capacity. Those results describe the modeled configuration. The final installed ballast mass and full-scale self-righting performance remain unverified. [CAD and ballast evidence](mechanical/README.md)

## Prototype testing

| Evidence | What it establishes |
| --- | --- |
| Scale flotation and final demonstration | The early trials exposed a stability issue. The final report records basic flotation of the assembled prototype during the demonstration. |
| Scale water ingress trial | After more than 27 hours with approximately 90% of the coated scale enclosure submerged in tap water, the paper towel inside was dry on inspection. |
| Telemetry and dashboard | The November 30 closeout records dashboard readings and map movement during a short walk. The separate IMU-bus bench handoff reports motion, environmental readings, and an SD logging state at the receiver, with no GPS fix during that bench observation. |
| Open validation | Controlled full-load flotation, timed 45° self-righting, calibrated heading, repeated cold starts, sustained logging and radio performance, and environmental endurance require further evidence. |

[Test evidence and source references](docs/testing-evidence.md) · [Known integration issues](docs/known-issues.md)

## Repository guide

| Directory | Contents |
| --- | --- |
| [hardware](hardware/) | KiCad shield revisions and preliminary integrated motherboard |
| [firmware](firmware/) | STM32 sources and CircuitPython shore receiver |
| [software](software/) | Mission Control dashboard, protocol parsing, and replay tests |
| [mechanical](mechanical/) | Rev 9 CAD, Rev 7 geometry, and recovered ballast calculations |
| [docs](docs/) | Technical evidence, telemetry reference, and repository review notes |
| [media](media/) | Prototype photographs and PCB visuals |

This is a Texas A&M team capstone case study. Project ownership and third-party notices are tracked in the [repository review](docs/repository-review.md). [Engineering portfolio](https://ricardomejia.dev)
