# Integrated face winds

The default game kernel retains its historical two-centre velocity estimate. An opt-in native experiment selects `SurveyWeather::EFaceWind::IntegratedRotation` as the fifth argument to `FGlobe::Initialize`. The choice affects the gas, air heat and suspended tracer advection fluxes. The pressure force still uses the existing centred approximation.

On the unit sphere a solid rotation has velocity **w** × **n**. Its signed normal flux across a face equals **w** · (**end** − **start**), following the positive tangent along that face. The usual centre average conserves globally but can give a nonzero sum around one cell under tilted rotation. That error compresses an initially uniform tracer. The integrated rule evaluates the face mean using measured local winds without requiring a known rotation axis.

For an east-facing meridian segment, solid-rotation east speed varies as a linear combination of cos(latitude) and sin(latitude). The two adjacent cells and their two poleward neighbours supply the two basis values at two latitudes. The weights integrate both over the face, accounting for the half-sector longitude offset. The polar neighbour can be a single shared cap with its vector projected onto the adjacent meridian bases. For the north-facing latitude arc, north speed of a rigid rotation is independent of latitude and sinusoidal in longitude. Averaging the adjacent local north speeds and multiplying by sinc(half sector width) gives the exact face mean. Each face has one signed flux shared by its two adjacent cells. The Courant bound includes the sum of the stencil vector norms. Tracer values are still sampled with first-order upwind donors.

## Results

With a 290-cell sphere and a full rotation about (0.8,0.6,0), the default rule produced 1.327% maximum error in a uniform tracer. The integrated rule produced 3.03e-14. In a separate one-step test with a nonlinear divergence-free velocity derived from the streamfunction (a·n)(b·n), the maximum spurious divergence in units of wind scale divided by radius fell from 0.3045 to 0.0634. The integrated rule improved this measure for all three tested resolutions. The RMS error in an advected cosine bell barely changed at 290 cells (0.09670 to 0.09669) and slightly increased at the highest tested resolution. Upwind numerical diffusion remains. [Transport results](transport.csv)

All four bodies completed ten rotations at a 15 s step, with final relative species/dust inventory errors below 5.5e-15. Each restored snapshot produced the exact same next packed state when initialized with the same grid, diffusion, source flag and face rule. These are raw numerical snapshot checks. The root and playable save formats currently assume the standard configuration and do not record alternative transport policies. [Stress results](stress.csv)

The default-size median changed from 17.99 to 19.45 µs per step in paired CPU-only runs. Each measurement warmed 250 steps, then timed 2,000 steps; the order alternated across five repetitions. GCC 14.2, -O3, Linux, virtualized AMD EPYC 9V74. The optional stencil stores four double-precision vectors and two indices per face (600 faces at default resolution). Runtime and memory figures in the engine require separate profiling. [Paired measurements](cost.csv)

## Reproduce from the repository root

```sh
c++ -std=c++20 -O3 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Source/StarProject/SurveyWeather.cpp Source/StarProject/SurveyAtmosphereModel.cpp \
  Tools/WeatherValidation/FaceQuadrature.cpp -o /tmp/weather-face
/tmp/weather-face transport
/tmp/weather-face stress
/tmp/weather-face cost
```

All three modes run the production kernel through the repository's standalone compatibility headers. The endpoint-integral reference in `Tools/WeatherValidation/TiltedTracer.py` supplies an independent comparison.
