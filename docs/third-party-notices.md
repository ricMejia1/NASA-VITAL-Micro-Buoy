# Third-party notices and release scope

The team-authored electronics, code, CAD, documentation and media in this repository are kept in private review. The source materials reviewed did not establish a project-wide license. Team, sponsor, university, media and third-party permissions must be resolved for the actual files selected for public distribution.

| Component | Applicable notice or source | Scope |
| --- | --- | --- |
| ST STM32F4xx Nucleo board-support C and header | [Upstream BSD 3-Clause notice](https://raw.githubusercontent.com/STMicroelectronics/stm32f4xx-nucleo/84b99c762908ef56f711acf970ab13d4ec278df6/LICENSE.md) | Both STM32 snapshots carry the notice beside their Nucleo board-support code. The C and header in both snapshots match the upstream files after line-ending normalization. |
| Adafruit CircuitPython RFM9x | [Upstream MIT notice](https://raw.githubusercontent.com/adafruit/Adafruit_CircuitPython_RFM9x/b2a843ddff22cec5a2b6ee79ba0c52e17cbf9dd2/LICENSE) | The bundled module matches the upstream source after line-ending normalization. The license is beside the module. The upstream RadioHead attribution remains in its source. |
| STM32 HAL, CMSIS and FatFs | Supplied license notices and file headers under each STM32 snapshot | Preserve source headers and component notices. HAL and ST device notices describe package-specific terms and fallback licenses. Confirm the original package terms and any additional notices before public redistribution. |
| Mission Control npm dependencies | Dependency lockfile and notices shipped with dependencies | The branch tracks dependency definitions and the lockfile. Review the actual dependency notices if distributing a bundle. |

The separate IMU bench code and earlier integrated firmware are archived project snapshots. Library-specific terms apply to the identified library files. This notice does not assign a license to the team's work.
