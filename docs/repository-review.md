# Repository release review

Ricardo Mejia approved the selected repository contents for public release. The capstone team produced the shared electronics, firmware, dashboard, mechanical geometry, test records, and media. This repository preserves third-party notices and excludes the dashboard's sponsor and university logo assets. See the [component notices and release scope](third-party-notices.md).

The simulator screenshot is a genuine browser capture from the reviewed source. It uses generated telemetry and omits sponsor marks. Media provenance is recorded separately from engineering test evidence.

## Source disposition

The recursive inventory covers 18 top-level files and 27,098 inventory rows, including loose files, archive entries and nested archive contents. The original archive inventory and source records are retained separately.

| Source | Included in the review commit | Held outside the commit |
| --- | --- | --- |
| Schematics and ESET 420 archives | Early source sheets, complete Rev C/C-D2 project sources and Rev 2 project with its hierarchical sheets, rules and local libraries. Selected board visuals. | Duplicate PCB ZIP, exported schematic PDFs, redundant artifacts and legacy exports. |
| Research Buoy Final Version | Prior and separate-IMU-bus STM32 snapshots, required vendor source, CircuitPython receiver, final Mission Control app with dependency lockfile and tests, selected handoff documentation. | Compiled firmware, standalone launch profiles, machine-specific scripts and internal integration notes. Older dashboard archives were inventoried, then superseded by this bundle. |
| Mechanical and ballast archives | Rev 9 STEP files, selected print meshes, Rev 7 STEP history, recovered ballast notes, tables, and calculation script. | Native SolidWorks files containing workstation metadata, duplicate exports, alternate slicer copies, course drawing packages and private recovery notes. |
| Final report, presentations, Testing and Classwork archives | Project evidence summarized in Markdown. Selected equipment photographs and renders with provenance. | Full team reports, test workbooks and records, branded slides, procurement and order workbooks, feedback, personal details, staff or teammate portraits, audio, and raw video. These sources can contain review comments, personal information, sponsor material or third-party contributions. |
| ESET 419, NASA VITAL, and other top-level files | Selected fabricated-board photo from the NASA VITAL archive. | Early class administration, unrelated sample reports from other teams, stakeholder and sponsor material, duplicate media, and unreviewed team imagery. |
| Generated or operational files across the archives | Dependency lockfile, source project configuration, and selected render and manufacturing formats needed to review the engineering work. | Bundled dependencies, built web assets, compiler output, recovery images, scratch files, real-device log exports where present, and large archives and recordings. |

The archived end-to-end path uses an embedded Feather bridge and local Web Serial. The sources reviewed did not provide a verified standalone backend deployment. The earlier archives labeled incomplete or test builds were retained in the original inventory for provenance.

## Screening and verification

- Staged files were checked for common credential patterns, contact addresses, private-key headers, machine-specific paths, and confidentiality markers. Matches in HAL comments describe chip security features. A machine-specific path in the firmware changelog was generalized. Selected photographs were re-encoded and visually reviewed. A second pass inspected the native SolidWorks streams and found workstation paths. The public candidate retains the portable STEP designs and excludes the eight native binaries throughout its reachable history.
- KiCad 10 exported 14 schematic entry points, including the Rev 2 hierarchy. Both PCB DRC runs returned zero violations, unconnected pads, or footprint errors using their archived project settings. The Rev C project has five excluded DRC categories, including missing courtyards and symbol footprint-filter mismatches.
- Mission Control installed from its lockfile, passed all 10 Node tests, and built. Vite reported a large bundle warning. Live serial, radio, and sensor operation were outside these local checks.
- The installed GNU Arm Embedded 7.2.1 toolchain rejects the archived linker scripts' `READONLY` directive. Both snapshots built in temporary copies after that directive was removed, with the two unused-code warnings already called out in the handoff. Repository linker scripts retain the archived settings and specify a current toolchain in the setup notes.
- The ballast reproduction script matched the packaged calculation CSV. Native SolidWorks assembly references were not opened in SolidWorks.
- Original Office documents, order sheets, and raw records remain outside the release. The release does not establish permission to redistribute excluded materials or grant a license to the team's work.
