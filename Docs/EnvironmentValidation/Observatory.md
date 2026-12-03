# Weather observatory

Open **Weather observatory** from the standalone System Atlas. From the repository root, `python -m http.server 8000 --bind 127.0.0.1` serves [the observatory](http://127.0.0.1:8000/Preview/Observatory/index.html). The included recording comes from the root production solver, compiled with the numerical adapter. It contains the initial state and four quarter-rotation snapshots of each planet on the 74-cell grid, or 1,480 sampled rows. Each planet's rotation has its own duration. The two poles each own one finite volume.

The map displays the sampled value throughout its owning cell. Longitude increases eastward from +X toward +Y and north is +Z. The white terminator is the analytic zero of the dot product between the body-fixed surface direction and the snapshot star vector. Wind arrows show bearing, with physical speed components available in the sample table. The palette spans the minimum and maximum of the selected frame and field. Use the numerical ranges and time-series table for comparisons across frames. Surface pressure, density and optical extinction are sampled at the reference datum. The mineral inventory includes dust in the atmospheric and surface reservoirs.

Select a planet, field and time with the controls. Select a cell on the map with the pointer or move the sampling cursor with the arrow keys. The comparison control accepts a second recording at another supported grid resolution. Differences in mean ground temperature use the same planet and exact elapsed simulation second. Open the page directly from disk to use manual file selection where browser file-access rules restrict automatic loading. The Ferrum local-domain panel reads the separate Redbank research report.

## Record and validate

A C++20 GCC- or Clang-compatible compiler, Python 3 and Node.js are required. The exporter takes the compiler from `CXX`, or uses `c++` by default. It validates a temporary file before replacing the destination.

```sh
python Tools/WeatherValidation/Observatory/export.py reference-290.json --rings 12
node Tools/WeatherValidation/Observatory/validate.cjs reference-290.json
node Tools/WeatherValidation/Observatory/view.test.cjs
node --test Tools/WeatherValidation/Observatory/regional.test.cjs Tools/WeatherValidation/Observatory/budgets.test.cjs
python Tools/WeatherValidation/check_atlas_grid.py
```

The wire format is `star.weather-atlas/1`. It specifies the configuration, ring count, full ordered field names, four body identities with cell area and rotation period, and strictly ordered per-body frames. Each frame includes elapsed seconds, unit stellar direction, total mineral kg and an array of equal-area cell records. Index zero is the south pole, the final index is the north pole, and the intervening rings run from south to north with longitude zero at sector zero. An unsupported version, incomplete grid, missing field, nonfinite number, invalid range, inconsistent solar cosine or impossible suspended mineral total is rejected. The previously displayed recording remains accessible after an invalid upload.

The sample vector contains ground K, air K, east and north wind m/s, pressure Pa, density kg/m³, suspended mineral kg/m², dimensionless vertical aerosol optical depth, local green extinction km⁻¹, solar incidence cosine and modeled atmospheric sensible energy J/m². Planetary means are unweighted averages of these equal-area samples. Total suspended mass multiplies the mean column by total planetary area. The source configuration, clock and actual forcing govern the output. The observatory reads a recording without advancing the game clock.

The energy panel reads the regional climate ledger. Choose a measured experiment, grid, rotation and region to inspect shortwave absorption, downwelling infrared, surface emission, sensible and latent fluxes, storage, enthalpy import, storage swept by the moving terminator and closure residual. Region contributions can be expressed per square metre of planetary area or per square metre of the selected region. Daytime is the difference between the global and matched night-side records. Controls cover all 699 measured budgets and 233 derived daytime rows.

The repository fixture and a separate 290-cell output both passed the format, numerical-integrity and mutation tests. The independent C++/JavaScript grid comparison checked 1,518 native centre coordinates and 6,435 seam, pole and longitude assignments. The UI regression exercises the shipped map raster, field/planet/time selectors, pointer and keyboard navigation, comparison and failure recovery.

A headless Edge 158.0.4370.45 run drew all four planets using the native canvas and the unchanged viewer scripts. On Ferrum at 9.5 h, a pointer sample selected cell 52 and the arrow keys moved its coordinates by 5°. All five comparison values agreed with an independent mean-temperature computation. The test supplies validated JSON recordings and dispatches control events. The operating-system file chooser was outside this run. [Observed control values](observatory_browser_controls.json)

```powershell
python Tools/WeatherValidation/Observatory/browser_controls.py "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" reference-290.json --output controls.json
```
