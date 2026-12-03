# Running the Phase II host gates

From the candidate checkout, run the following command with Python 3.10+, Node.js, Git and a C++20 compiler. Compilation and verification happen in per-run directories. The final console line names the run summary, and a nonzero exit identifies at least one failed or blocked selection.

```sh
python Tools/WeatherValidation/PhaseII/run.py Build/PhaseIIReplay --suite quick
```

On Linux use GCC or Clang, a C++ standard library with C++20 support, and zlib development headers and library for the checkpoint, performance and inherited reference drivers. On Windows the GNU-style drivers run with MSYS2 UCRT64 GCC and its matching zlib package. The launcher detects `g++.exe` on PATH or at the standard UCRT64 location, adds its runtime directory to the child PATH, and passes the executable through `CXX`. An explicit choice overrides discovery.

```powershell
python Tools/WeatherValidation/PhaseII/run.py Build/PhaseIIReplay --compiler 'C:\msys64\ucrt64\bin\g++.exe' --suite full
```

The mineral, regional and full transport drivers can also use `cl.exe` in an initialized x64 Visual Studio developer prompt. When explicitly selecting MSVC, the launcher discovers a separate GNU-compatible toolchain for the older GNU-style programs. The summary shows which compiler ran each gate. An unavailable requested compiler is recorded as blocked, and independent JavaScript and Python-only checks continue.

## Final measured replay

The full host profile completed all **19 selected gates** in one run with three concurrent gate slots, Python 3.13.5 and MSYS2 UCRT64 GCC 16.2. The energy panel passed all three tests, and the climate solver generated 699 regional budget records across 233 body rotations. Three fresh-process layer/particle archive pairs passed, 15 corrupt or mismatched archives were rejected, and recovery selected tick 87. Eight horizontal layer-transport cases reached a maximum relative budget error of 5.78 × 10⁻¹⁵ and a maximum normalized difference from the native reference column of 3.00 × 10⁻¹⁴. The inherited one-rotation suite also passed.

A comparison of the 227-file input manifest at the beginning and end found one changed file, the separately executed Chromium controls driver. Every input used by the 19 selected gates matched across both checks. This invocation excluded the two long-duration opt-ins, Unreal acceptance and external visual composition. The [portable evidence](phase_ii_replay.json) records both fingerprints and the status of each gate.

## Selecting work and reading results

| Selection | Work executed |
|---|---|
| `--suite quick` | Replay driver failure/timeout tests; packaged acceptance **driver fixture**; observatory schema, view, local-panel and energy-budget checks; archived transport metrics; fresh root-checkpoint replay; thin-column stress; C++/browser grid parity; layered minerals and archive corruption/replay; two-domain Ferrum coupling and migration; explorer ephemeris, forcing, regional tile and observation cases |
| `--suite full` | All quick gates plus native C++ face booking parity, regenerated atlas recording, timing and save-CRC measurements, new climate ledgers, fresh high-order transport and layer advection, grid remapping, and the inherited complete one-rotation reference suite |
| `--slow` | Adds the four 100-rotation reference cases and the paired 256-rotation thermal-memory experiment to the selected suite |
| `--gate NAME` | Adds an individual gate. Repeat for several. `--suite none` restricts execution to explicitly selected gates |
| `--jobs N` | Runs at most 1–4 gates concurrently. The default is 2. Some scientific drivers have their own bounded internal concurrency |
| `--timeout-s N` | Lowers the time limit for every selected gate. Defaults vary by workload from seconds to 70 minutes. On expiration the runner terminates the worker tree and records failure |

For example, this reruns the archive integrity checks, the actual full-resolution transport study including horizontal layer exchange, and C++ regional parity.

```sh
python Tools/WeatherValidation/PhaseII/run.py Build/PhaseIIReplay --suite none --gate transport-records --gate transport --gate regional-native
```

`--help` lists every valid gate name. Keep records from different compilers and hardware in their own run folders. In particular, a replay hash for a same-toolchain journal, an independently checked cross-platform numerical tolerance, and a timing distribution answer different questions.

Each invocation creates a fresh child of the supplied output directory. `summary.json` lists every gate, the selected entry point and arguments, status, timeout, local exit code, elapsed time and output file hashes. Each selected gate writes a raw `gate.log` and its usual generated files in its own subdirectory. `inputs.json` contains relative filenames and SHA-256 digests of the local implementation and reference inputs present at the start. The summary separately records local Git HEAD, input digest, platform, architecture, Python/Node versions and compiler banners. The local HEAD alone does not describe the working files of a dirty or independently materialized checkout. Operating-system line endings can also affect input byte hashes.

`PASS` requires the driver to exit successfully and produce the specified nonempty evidence. `FAIL` indicates a nonzero exit, timeout, missing deliverable or a runner exception. `BLOCKED` records a missing executable, compiler or entry point. `NOT RUN` records explicit exclusions. A driver that detects an unavailable SDK or link library can fail inside its compiler, in which case its retained log gives the precise diagnostic. The `transport-records` gate revalidates already published tables. Use `transport` to generate fresh trajectories and rerun the baselines.

Frontend gates use the project recording and the real domain dataset. The generated `atlas-export` recording passes the shipped validator. The default `thin-air` gate covers analytic columns and process replay. To prove parity against an earlier checkout, run its underlying script with `--baseline <checkout>`; use `python Tools/WeatherValidation/LayeredMineral/run.py <output> --compare-ref <revision>` for the separate prior-kernel comparison. These optional comparisons require the named prior source.

## Release gates outside the host replay

| Gate | Where to run |
|---|---|
| UE 5.8.4 Win64 builds, UHT, cooking, packaged automation, journal restart and express train | `python Tools/WeatherValidation/WindowsAcceptance.py --engine <UE_5.8.4> --output <new-evidence-directory>`. An existing matching packaged binary accepts `--game <StarProject.exe>`. See the [native acceptance procedure](../../Tools/WeatherValidation/WindowsAcceptance.md). |
| Claude visual overlay | On a separate appropriate checkout, verify the pinned material inputs with `python Tools/WeatherValidation/MeridianVisuals/Prepare.py --project <candidate> --visual <hydrated-visual-checkout>`. See the [visual integration procedure](../../Tools/WeatherValidation/MeridianVisuals/README.md). |
| Physical flight, docking and visual review | Use the target build and record the actual pilot, viewpoint, overlays and traversal under the [native acceptance procedure](../../Tools/WeatherValidation/WindowsAcceptance.md). |

The host summary leaves the separate native and visual gates marked `NOT RUN` irrespective of any prior release evidence. Consult the candidate's native acceptance report for independently observed results. The [portable replay evidence](phase_ii_replay.json) records applied gates without local account paths or raw diagnostic logs.
