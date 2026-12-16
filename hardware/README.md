# Hardware

| Archive revision | Entry point |
| --- | --- |
| Early project snapshots | [Standalone schematics](early-schematics/) |
| Rev C draft | [Shield](shield-rev-c-draft1/01_Shield.kicad_pro), [power](shield-rev-c-draft1/02_System_Power.kicad_pro), [modules](shield-rev-c-draft1/03_System_Modules.kicad_pro) |
| Rev C-D2 closeout | [Shield](shield-rev-c-d2/01_Shield.kicad_pro), [power](shield-rev-c-d2/02_System_Power.kicad_pro), [modules](shield-rev-c-d2/03_System_Modules.kicad_pro) |
| Preliminary motherboard Rev 2 | [Hierarchical project](motherboard-rev2-preliminary/BuoyMotherboard_Rev2.kicad_pro) |

## Hardware revision timeline

1. **Early shield and integrated concept.** The standalone Rev 1 and Rev 2 sheets explored the Nucleo shield, power distribution, and module harnesses. The separate early integrated motherboard schematic covered the MCU and power core.
2. **Rev C draft and C-D2 closeout.** The capstone team fabricated and bench-integrated a two-layer removable Rev C shield on the NUCLEO-F446RE. The C-D2 archive includes the shield layout and companion sheets for power and wiring. An exact fabrication-order match to the archived layout remains unverified.
3. **Integrated motherboard Rev 2.** The next design consolidated the controller and peripherals into a routed board with an eleven-sheet hierarchy below the root. This remains a preliminary design. No physical Rev 2 board or bench result is documented in this archive.

Use KiCad 10 with its standard symbol and footprint libraries. Install its standard 3D model library for the board viewer. The project-local symbol and footprint tables resolve relative to each project folder. Keep the Rev 2 sheet tree and `BuoyRev2.pretty` alongside the project. Earlier standalone sheets are archival. Their original external libraries and PCB files were only retained where supplied as complete projects.

The archive contains two similarly named revision series. Rev 2 of the integrated motherboard is a separate design from the Rev C shield fitted to the Nucleo. See the [review record](../docs/repository-review.md) for KiCad checks.

The local KiCad 10 installation could resolve all Rev C model paths. Six Rev 2 references were missing from the installed standard 3D library. The project preserves their original references for archival fidelity. They affect 3D display and do not prevent editing schematics or running board DRC.

- `Battery.3dshapes/BatteryHolder_Keystone_3002_1x2032.step`
- `Connector_USB.3dshapes/USB_C_Receptacle_HRO_TYPE-C-31-M-12.step`
- `Fuse.3dshapes/Fuse_1812_4532Metric.step`
- `Inductor_SMD.3dshapes/L_Coilcraft_XxL4020.step`
- `Package_SON.3dshapes/Texas_S-PWSON-N10.step`
- `RF_Module.3dshapes/HOPERF_RFM9XW_SMD.step`
