# Regional aerosol attenuation along a sightline

The root environment can query direct-beam transmission at 550 nm between two body-fixed positions. A surface observer looking through a limb can see substantial attenuation even when both endpoints of an orbital sightline lie in vacuum. The integral uses the interpolated suspended dust column at each sample position, the existing molecular profile, and the map's current mineral opacity multiplier.

## Query and physical interpretation

`UPlanetEnvironmentSubsystem::SampleGreenPath(Body, StartLocalCm, EndLocalCm, Panels)` takes two positions relative to the **same** body centre in centimetres. Its default is 32 panels. Both positions and the weather field refer to one instant. Convert world positions with the existing body frame before calling. Use the output only when `Status == SurveyAtmosphere::EGreenPathStatus::Integrated`.

| Output | Interpretation |
| --- | --- |
| `GreenOpticalDepth` | Dimensionless integral of the current local green extinction coefficient along the straight segment. |
| `Transmission` | Direct fraction of incident intensity reaching the far endpoint, from 0 to 1. |
| `InAtmosphereKm` | Length of the segment inside the existing spherical optical cutoff, in km. |
| `Samples` | Number of local extinction evaluations. Vacuum and empty segments return unit transmission with zero evaluations. |

A segment entering the datum sphere returns `BelowDatum`. It requires a separate terrain/obstruction decision, particularly for terrain below the nominal datum. The integral omits cloud occlusion, refraction, in-scattered light, urban structures and local expedition mine dust. The local V instrument continues to describe the uniform near-observer contrast range. Calling this CPU diagnostic per pixel or per frame would require a separate performance study.

## Integration

For path length measured in km and local extinction in inverse km, the direct-beam optical depth and transmission are

\[
\tau_g = \int_{s_0}^{s_1} \beta_g(\mathbf x(s))\,ds, \qquad T_g=\exp(-\tau_g).
\]

The nominal atmospheric edge is eight gas scale heights above the datum, using the same cutoff as `SampleOptics`. The code projects the body centre onto the supporting line. If the impact parameter is \(b\), the intersection coordinates relative to that foot are \(\pm\sqrt{(R_{\rm out}-b)(R_{\rm out}+b)}\). Intersecting this interval with the endpoints removes vacuum analytically. Endpoints can lie far outside the atmosphere without spending the sampling budget in space. Roundoff at datum tangency is bounded using the nearer endpoint's size. Coordinate uncertainty above one part per million of the body radius yields `InvalidInput`.

Each panel contributes its width times the mean coefficient at the two Gauss–Legendre nodes. Positive quadrature weights preserve nonnegative optical depth. Piecewise weather interpolation can have derivative changes at grid boundaries, so smooth-integrand convergence rates need testing on the chosen sightline. The cost is at most 1,024 evaluations for the accepted range of 1–512 panels. An out-of-range budget, unknown body or invalid coordinate yields `InvalidInput`. Negative or nonfinite sampled opacity yields `InvalidExtinction`. The caller can double the panel count to estimate sensitivity. The API makes no error-tolerance guarantee. [NIST quadrature reference](https://dlmf.nist.gov/3.5) · [NCAR atmospheric transmittance](https://www2.mmm.ucar.edu/projects/mpas-jedi/tutorial/202310NCU/lectures/8-RadianceDA.pdf)

## Validation

The host probe uses the same `SampleWeatherGreenPathKm` as the game adapter. On each default 290-cell planet it initializes a prescribed regional mineral plume, evolves the solver for one hour in 15 s steps, and holds that field fixed while measuring sightlines. The plume and nominal optical multiplier of one define a numerical fixture.

* The radial segment begins at the datum and ends 100 optical layer heights above it. The gas and mineral exponentials integrate separately in closed form at the fixed longitude. The result checks the cutoff, units and short dust scale height.
* The limb crosses the longitude wrap with closest approach 1 km above the datum. Both endpoints lie in vacuum. An independent 65,536-slice midpoint sum on the analytic in-atmosphere chord provides a reference. A second integral holds the mineral column fixed at closest approach while still varying altitude. The difference isolates horizontal dust variation.
* The probe also checks an exact constant-opacity tangent chord, a one-panel cubic, path reversal, transmission composition, distant endpoints, empty intervals, interior paths, the sample cap, rejected opacity values, and zero/double authored mineral opacity. Molecular attenuation persists at zero mineral opacity.

| Panels | Maximum radial relative depth error, four planets | Maximum limb relative depth error, four planets |
| ---: | ---: | ---: |
| 8 | 26.275% | 4.599% |
| 32 | 0.3614% | 0.000892% |
| 64 | 0.02491% | 0.0000519% |
| 256 | 0.000101% | 0.000000220% |

For the Meridian fixture, the limb's reference depth was 10.75530. Using a single mineral column along the same curved atmosphere gave 11.16900. The integrated direct fraction was about \(2.13\times10^{-5}\). Cinder transmitted 0.64243 on its corresponding sightline. The measurements quantify direct attenuation in this experiment. They do not predict observed sky brightness. All 48 refinements and both references are in [optical_paths.csv](optical_paths.csv).

Reproduce from the repository root using a C++20 compiler. The probe exits nonzero on a failed assertion.

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/OpticalPaths.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-optical-paths
/tmp/star-optical-paths > /tmp/optical_paths.csv
```

## CPU cost

Running `/tmp/star-optical-paths --benchmark` measures complete globe-backed limb queries at 256 equatorial longitudes on a default initialized Meridian globe. Each segment spans 2,000 km with 1 km minimum altitude. It discards one warmup batch and reports the median of nine batch means. On a Linux x86-64 AMD EPYC 9V74 virtual CPU using GCC 14.2.0 and `-O2`, a query took 10.75 μs of process CPU time at 32 panels, 21.25 μs at 64 and 87.39 μs at 256. The 32-panel median wall time was 10.76 μs. These timings cover the production numerical path with test-host vector and array types. UE dispatch, visibility culling and rendering require separate profiling. [Measured CPU and wall times](optical_path_cost.csv)
