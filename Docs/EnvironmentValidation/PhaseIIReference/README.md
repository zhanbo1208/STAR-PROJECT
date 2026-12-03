# One-rotation Windows reference

The inherited full host driver was executed from the integrated worktree on Windows 11, Intel Core Ultra 5 125H, with MSYS2 UCRT64 GCC 16.2.0 and C++20 `-O2`. [one_rotation.csv](one_rotation.csv) records the four planets on the 74-, 290- and 1,154-cell grids. Each body used its authored rotation and fixed 15 s step. The worst relative inventory error was below 2.7 × 10⁻¹⁴. Timings describe this run on a shared host.

```sh
python Tools/WeatherValidation/run.py Build/WeatherReference --rotations 1
python Tools/WeatherValidation/Checkpoint/run.py
node Preview/smoke.cjs
```

The original four-body fresh-process checkpoint reader reproduced the weather, clock and cloud displacement, migrated schema 1/2 fixtures and rejected eight invalid snapshots atomically. The inherited Three.js preview smoke check passed pole walking, jumping, boarding, climbing, airborne-exit protection, remote landing and disembarking. The [frozen century comparison](../ThinAir/century_comparison.csv) covers the final kernel. The [Phase II replay driver](../PhaseIIReplay.md) exercises the complete integrated host gate set.
