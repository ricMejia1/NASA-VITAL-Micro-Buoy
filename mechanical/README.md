# Mechanical design

[Rev 9](rev9/) contains STEP exports for the assembly, combined hull, and superstructure, along with native SolidWorks sources and selected fabrication meshes. The assembly STEP is the portable reference. Opening the native assembly can require resolving external SolidWorks part references. [Rev 7 geometry](history/rev7/) preserves the earlier design in STEP.

The team reported basic flotation of the assembled capstone prototype. Earlier coated scale-enclosure and fountain trials use separate test configurations. The as-built counterweight, controlled self-righting angle, and full-scale endurance remain unverified. [Test evidence](../docs/testing-evidence.md)

The [ballast calculation notes](ballast/01_recovered_calculations.md) document the recovered mass inputs, preliminary hydrostatic model, and sampled loose-BB righting arms. Run `python mechanical/ballast/06_reproduce_derived_calculations.py` from the repository root to check the derived unit conversions and righting moments. The original hydrostatic solver, its full geometry assumptions, and the as-built ballast mass were unavailable in the evidence package.
