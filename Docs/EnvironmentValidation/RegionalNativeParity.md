# Native multi-face exchange

`SurveyRegionalExchange.h` is an opt-in C++20 API for staging mineral exchange between local control volumes and spherical weather cells. The independent verification driver uses the same real Ferrum parent, Redbank road and synthetic basin as the [two-domain reference experiment](RegionalDomains.md). All four final states matched the independent reference exactly on this Windows host. The 290-cell comparison ran for 1,024 fixed intervals. The comparison includes all atmospheric columns, local stocks, ledgers, activation flags, ticks and carried rounding remainders.

## Using the API

Prepare a compact array of the affected parent cells, with their suspended column (kg/m²), physical area (m²) and outstanding roundoff (kg). Each incident face has a stable domain/face ID pair, an index into the compact cell array and its requested inbound mass (kg). Faces can represent separate inlets, separate outlets and many sites sharing the same parent. Supply mutually disjoint input, scratch and result spans. The operator allocates no memory.

1. Sort faces by stable (domain ID, face ID) pairs. Call `Reserve` once on the start-of-tick parent state. This returns a maximum gross import per face. Each domain can attach its own fine-resolution solver, geometry or surface inventory.
2. Advance local candidate states using the grants. Report the actual gross import and export at every face in kg. The available mass for this interval comes from the pre-exchange donor. Keep all live parent and local state intact until the complete candidate validates.
3. Call `Book` with the same parent cells, faces, grants and actual exchanges. The routine rejects nonfinite quantities, negative inventories, invalid IDs, duplicate or misordered faces, overdraws and invalid returned fluxes. A failed call leaves the caller's result buffer intact. On success every result contains the new suspended column, the carried rounding remainder and cumulative increments in kg.
4. Validate each candidate local stock and update the global and local owner on the same tick. Persist the per-cell carry with the face-owner topology, clocks, and local records. The host reference journal demonstrates that protocol. The game needs a versioned root journal extension before enabling ongoing local exchange for actual players.

The native API supports multiple inlets and outlets per domain. A geometry crossing several parent cells can be decomposed into several faces with geometrically assigned demands. Computing those polygon intersection weights remains an integration task. Solar heating, transport through a local volume and local deposition are supplied by each domain. [Production header](../../Source/StarProject/SurveyRegionalExchange.h)

## Numerical verification

The deterministic test generated 1,000 scarce and abundant donor cases with 1–12 faces and requests spanning nine orders of magnitude. The maximum absolute difference from the proportional share was $6.13\times10^{-16}$ kg. The test performs full-budget withdrawals. In early trials rounded grants promised slightly more than a fully depleted donor. The final implementation recomputes remaining inventory from compensated committed shares and reduces a rounded over-allocation before returning grants. The four-grid differential test then produced the following results.

| Ferrum cells | Synchronized ticks | Maximum scaled parent discrepancy | Maximum stock or ledger discrepancy |
|---:|---:|---:|---:|
| 74 | 72 | 0 | 0 kg |
| 244 | 72 | 0 | 0 kg |
| 290 | 1,024 | 0 | 0 kg |
| 1,154 | 72 | 0 | 0 kg |

The pure native 128-face, 32-parent reserve-and-book benchmark used 2,816 bytes of caller-provided scratch. Across 121 batches of 64 calls, the median cost was 6.24 µs and the 95th percentile was 8.27 µs on this host. The benchmark covers the native numeric passes. Domain physics, grid stepping, geometry lookup, checkpoint encoding and the Unreal game thread have additional costs. [Machine-readable measurements](regional_native_parity.json)

From the repository root, use the x64 MSVC developer shell on Windows or a C++20 compiler and Python on Linux.

```sh
python Tools/WeatherValidation/RegionalDomains/native_parity.py --output regional-native.json
```

A dedicated UE automation case checks scarce shared donors, an outlet on a second cell, atomic rejection and one actual Ferrum weather step after a transfer. Run `StarProject.Atmosphere.RegionalFaceExchange` inside the accepted native binary. The standalone runner compiles the production header directly with MSVC and exercises the host simulation. The final Phase II acceptance matrix tracks the separate Unreal build and execution status. [UE automation case](../../Source/StarProject/Tests/RegionalExchange.cpp) · [Parity driver](../../Tools/WeatherValidation/RegionalDomains/native_parity.py)
