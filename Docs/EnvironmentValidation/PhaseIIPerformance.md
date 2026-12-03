# Four-planet CPU costs and scheduling

The benchmark uses the production clock, globe solver, optical integrator, and checkpoint capture/validation/restore code. The host adapter supplies vector and array types, CRC via zlib, and a stub for the world. Two independent builds and executions on a Windows Intel Core Ultra 5 125H with MSYS2 UCRT64 GCC 16.2.0 used the reference settings at three mesh sizes. For every operation, three warm-up batches preceded 31 measured batches. Each CSV gives the per-batch repetition count and the nearest-rank median and 95th percentile of average latency per operation. Singleton batches directly measure individual calls. Concurrent system load, affinity, clock speed and thermals were uncontrolled.

| Cells per planet | Serial 4-body step p50 / p95 (µs) | Four workers p50 / p95 (µs) | Eight-step catch-up p50 / p95 (µs) | Live kernel bytes, 4 bodies | Packed column bytes |
|---:|---:|---:|---:|---:|---:|
| 74 | 33.8 / 36.6 | 63.1 / 88.1 | 237 / 315 | 126,464 | 28,416 |
| 290 | 114 / 132 | 96.1 / 145 | 1,345 / 1,366 | 495,104 | 111,360 |
| 1,154 | 463 / 818 | 264 / 300 | 3,798 / 5,812 | 1,969,664 | 443,136 |

Values in the table are from run one. Live storage includes the four globe objects and allocated array capacities, and excludes the allocator, temporary test copies, textures, engine components, particle classes and local domains. Each serialized cell contains 12 doubles. Catch-up advances through the production clock’s cap of eight 15-second steps on four planets. Each invocation supplies 180 simulated seconds and leaves an additional 60 seconds pending. All 34 warm-up and measured calls retained the expected debt. [Run one](phase_ii_cost.csv) · [Independent repeat](phase_ii_cost_repeat.csv)

## Point queries, initialization and persistence

At 290 cells per planet, run one measured the following p50 / p95 times in µs.

| Operation | µs | Boundary of the measurement |
|---|---:|---|
| Initialize and destroy four globes | 511 / 584 | Includes geometry construction, array allocation and release |
| Single mixed-body point query | 0.325 / 0.337 | Body-fixed unit direction, datum altitude 2 km, 128-direction batch |
| One 12 km optical chord | 19.8 / 26.0 | 32 panels, 64 extinction samples, four profiles, 16-ray batch |
| Pack four sets of columns into retained buffers | 8.44 / 10.2 | Per-body append and previously reserved capacity |
| Pack four sets into fresh buffers | 26.0 / 35.2 | Includes allocation and release |
| Check all column invariants | 26.3 / 32.0 | All four payloads, excludes root checksum |
| Unpack previously validated columns | 3.67 / 4.08 | Includes four copies into live independent test globes |
| Root schema 3 capture with CRC | 51.1 / 65.6 | Actual capture, metadata and CRC; destination reused |
| Root schema 3 validation with CRC | 71.7 / 92.4 | Actual root validator and column checks |
| Root schema 3 restore | 77.5 / 89.1 | Checksum, validation, clock, four globe restores; host sky callbacks are empty |

The native sky refresh, UObject reflection archive, slot selection, disk I/O, graphics and packaged frame time require native profiling. Root schema 3 supports the canonical 290-cell configuration. Alternate meshes time raw column pack/validate/unpack only. The checks compare restored column values with the original packed state.

## Which optimizations survived measurement

**Packing.** Reusing four reserved column arrays cut the default-grid median from 26.0 to 8.44 µs in run one and from 29.1 to 7.78 µs in run two. Reuse retained identical payloads and the allocation counter was stable across the timed group. Production `Capture` already resets each destination with its expected capacity. Preserve that behavior when adding optional state.

**Scheduling.** A persistent worker trial gives each body one private globe and synchronizes its start and finish around a shared midpoint. For each resolution the 34-step serial and parallel outputs matched byte for byte across all four bodies. At 290 cells the repeat measured 137/143 µs for serial and 134/4,685 µs for workers. At 1,154 cells the repeat gave 496/518 µs for serial and 351/1,009 µs for workers. Waking four workers for small jobs was slower at 74 cells in both runs. Some larger-grid medians improved, but tail latency changed considerably between runs. Keep serial execution as the reference policy. A future oversubscription experiment should pin resources or use the engine’s existing scheduler and profile packaged game frames before making a production change.

**Sampling and local coupling.** The 1,288-byte regional presentation tile sampled a point with 35–55 ns case medians, after building 25 nodes once. The 3° patch had smaller interpolation errors than the 15° patch, and direct queries remain available for individual scientific readings. The vertical experiment measured median costs at 290 cells of 23.9–35.8 µs per layered globe versus 22.9–34.0 µs for the reference across the four planets. Its experimental thermal data adds 6,960 bytes per planet; mineral classes add another 13,920 bytes if present. The Python/host regional transaction at the same mesh had a 964 µs median and 1,213 µs p95 in its recorded scenario. This includes a different bridge, parent and local domains. Adding these heterogeneous measurements to predict native frame time would be unjustified. [Tile estimates](Explorer/tiles.csv) · [Vertical costs](LayeredMineral/global.csv) · [Regional cost and replay](regional_domains_phase2.json)

**Working budgets.** For this host, use 0.15 ms per canonical four-body serial step and 1.7 ms per serial eight-step catch-up as provisional p95 comparison points across the two runs. These are rounded from observed host measurements; remeasure on target hardware. Both runs used the fixed 15 s physical interval. Choose the catch-up cap from the acceptable game-thread time budget together with the maximum tolerable debt, and profile repeated rays separately from single point reads. Four protected worker contexts and 1,154 cells require their own budgets.

## Reproduce

From the repository root with C++20, zlib development headers/libraries and Python available, run:

```text
python Tools/WeatherValidation/phase_ii_cost.py cost.csv
python Tools/WeatherValidation/phase_ii_cost.py repeat.csv
```

Set `CXX` if the compiler executable is named differently from `c++`. Compare like-for-like operations, compiler flags and batch sizes on a quiet host before using either dataset for a regression threshold. The host adapter and its CRC dependency match the existing checkpoint replay tooling. [Benchmark source](../../Tools/WeatherValidation/PhaseIICost.cpp)

### Atlas cell ownership regression

`python Tools/WeatherValidation/check_atlas_grid.py` compares the shipped browser grid picker with the compiled production globe. It requires Node as well as the host C++ compiler. For 74, 290 and 1,154 cells it checked all 1,518 cell normals and 6,435 cell assignments on both sides of ring, sector and polar-cap boundaries, at the poles and across repeated longitude wraps. All passed. Maximum centre-vector difference was $9.43\times10^{-16}$. Border probes lie just inside either incident cell to avoid floating-point ties. The fixture uses the native scientific source as the oracle. [Oracle](../../Tools/WeatherValidation/AtlasGridOracle.cpp) · [Cross-language driver](../../Tools/WeatherValidation/check_atlas_grid.py)
