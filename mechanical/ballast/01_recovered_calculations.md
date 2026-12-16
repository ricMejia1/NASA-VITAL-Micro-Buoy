# Recovered engineering analysis

## 1. Objective

Determine how much additional low-mounted ballast may be needed to counteract the top-heavy mass distribution of the NASA VITAL Micro Buoy. Evaluate upright flotation and restoring tendency as the buoy tilts. The BB compartment is physically separate from electronics; the loose BBs are poured through a circular opening and are permitted to redistribute when tilted.

## 2. Measured assembly masses (user-reported, November 18, 2026)

The following measurements exclude added counterweight. The lower assembly was called the ballast/lower assembly in the original discussion; its measured mass is not the added BB mass.

| Assembly | Measured weight (lb/oz) | Converted lb | Converted kg |
|---|---|---:|---:|
| Superstructure | 1 lb 4.5 oz | 1.28125 | 0.581165 |
| Lower assembly | 1 lb 14.6 oz | 1.91250 | 0.867495 |
| Total | 3 lb 3.1 oz | 3.19375 | 1.448661 |

Conversion: 1 lb = 16 oz; 1 lb mass = 0.45359237 kg. The total is the sum of the two measured assemblies. The kilogram values are derived, not separately measured.

## 3. Preliminary sealed freshwater hydrostatic model (November 19, 01:48 UTC)

### Equations and interpretation

These are standard hydrostatic relations used to explain the reported model outputs; the original complete CAD geometry and calculation implementation have not been recovered.

- Archimedes' principle: F_B = rho_water * g * V_displaced.
- Floating equilibrium: F_B = m_total * g, so V_displaced = m_total / rho_water.
- Composite vertical center of gravity: KG = sum(m_i * z_i) / sum(m_i), for a common datum K.
- KB: elevation of the center of buoyancy above K, the centroid of submerged volume.
- BM = I_waterplane / V_displaced, for small-angle transverse stability.
- KM = KB + BM.
- GM = KB + BM - KG.
- At small angles for a fixed mass distribution, GZ ≈ GM * sin(theta).
- Hydrostatic restoring moment = m_total * g * GZ (signed here: positive restoring, negative overturning).

Assume freshwater density 1000 kg/m^3 for the displacement conversion and sealed flotation as in the preliminary model. Standard gravity 9.80665 m/s^2 is used only for derived moment conversions in this package.

Initial displaced volume = 1.44866 kg / (1000 kg/m^3) = 0.00144866 m^3 = 1.44866 L, or approximately 1.449 L.

### Reported model outputs

| Quantity | Value | Status |
|---|---:|---|
| Initial draft | 5.31 in | Modeled |
| KG | 8.39 in | Estimated |
| KB | 2.94 in | Estimated |
| BM | 1.01 in | Estimated |
| KM | 3.95 in | Derived from rounded KB and BM |
| GM | -4.44 in | Modeled; arithmetic reproduced |

GM = 2.94 + 1.01 - 8.39 = -4.44 in. A negative initial GM suggests unstable upright equilibrium for the preliminary model. These values are not directly measured and the original reference datum and geometric derivation have not been recovered.

### Reported preliminary ballast targets

The earlier analysis assumed added ballast CG at 1 in above the model's datum. Reported targets:

| Target GM | Added ballast |
|---:|---:|
| 0 in | 2.04 lb |
| +0.5 in | 2.54 lb |
| +1.0 in | 3.11 lb |

These are historical model results, not reproducible from only the recovered scalar outputs. Changing ballast can change draft, waterplane geometry, KB and BM; do not assume a fixed KM and present it as the original solver. GM = 0 is neutral in the linearized initial-stability model, not a robust design target.

## 4. Advanced CAD-based Rev. 9 quasi-static loose-BB model (November 19, 04:52 UTC)

The next analysis incorporated the Rev. 9 CAD geometry and allowed loose BBs to redistribute as the buoy tilted. This is different from treating ballast as a rigid mass fixed at a prescribed CG. The original solver, CAD mesh, exact bulk density, packing assumptions, integration details and full angle sweep are not available in this reconstruction.

| Added BB mass (lb) | GZ at 15 deg (mm) | GZ at 30 deg (mm) | Interpretation at sampled angles |
|---:|---:|---:|---|
| 0 | -27.0 | -53.1 | Overturning tendency |
| 2.0 | -4.2 | -8.7 | Overturning tendency |
| 2.5 | -1.8 | -2.5 | Overturning tendency |
| 3.0 | +0.9 | +3.1 | Positive restoring tendency |
| 3.5 | +3.4 | +8.3 | Positive restoring tendency |

The recovered model estimated approximately 84% compartment fill at 3.0 lb and 98% at 3.5 lb. These are model estimates, not actual measured fill percentages.

### Interpretation

Among the sampled configurations, 3.0 lb was the lowest tested added ballast mass with positive modeled GZ at both angles. 3.5 lb had larger modeled righting arms but occupied almost all estimated ballast compartment capacity. The modeled candidate range was about 3.0–3.5 lb (1.361–1.588 kg). Total mass for those configurations is approximately 6.194–6.694 lb (2.809–3.036 kg), requiring approximately 2.809–3.036 L displacement in freshwater, assuming sealed flotation and no change in other assembly mass. These mass and displacement conversions are newly derived from the recovered inputs; they are not additional simulation runs.

A positive GZ at two angles does not establish a positive GM near upright, adequate freeboard, dynamic stability, reserve buoyancy, self-righting from arbitrary angles, watertightness, or field readiness. No final installed mass is verified. A large added ballast mass can reduce freeboard and alter flooding risk. Confirm actual assembled weight, CG, waterline, capacity and behavior before adopting the result as an as-built specification.

## 5. Proposed validation (newly organized, not a historical test record)

1. Recover the exact Rev. 9 CAD geometry and ballast compartment volume; compare with final/as-built revision.
2. Weigh the complete buoy and individual assemblies, including all electronics, batteries, enclosure, and installed BBs; confirm the datum and mass centroids.
3. Measure loose-BB bulk density and fill fraction for the actual material and packing method.
4. Recompute upright equilibrium, freeboard and righting arms across the relevant heel-angle range; account for redistribution and potential flooding.
5. Compare modeled draft and heel response with controlled freshwater float tests and record measured ballast mass, waterline, recovery behavior, and uncertainty.
6. Distinguish tested configurations from modeled candidates; document any final design changes.

## 6. Suggested public-facing portfolio wording

“As the project's hardware engineer, I also supported the buoyancy and ballast analysis for the micro-buoy. Using measured assembly weights and CAD-based stability modeling, we evaluated how low-mounted loose BB ballast affected the buoy's restoring tendency at different heel angles. The analysis identified approximately 3.0–3.5 lb of added ballast as a candidate range in the modeled Rev. 9 configuration, subject to physical validation and the final as-built geometry.”

Use the quantitative range publicly only after reconciling this recovered record with the original model and approved project documentation. Do not state that the final buoy used this mass unless corroborated.
