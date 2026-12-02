# Heat transport across a pole

A broad warm anomaly starts on Meridian's equator, passes over the north pole and travels on to 60° N. After 14.54 simulated hours, the default 290-cell globe has a **1.05 K** area-weighted RMS temperature error. Doubling the ring and sector counts reduces this to **0.60 K**. The production face-integrated wind option preserves uniform column mass much more closely, but improves the 290-cell temperature error by only 0.004 K in this experiment. [Measured data](tilted_heat.csv)

## Exact solution and numerical experiment

The host test calls the shared production globe and its enthalpy, gas transport and surface exchange operators. The manufactured forcing holds the surface at 280 K. It prescribes solid rotation about the body-fixed equatorial unit vector $a=(0.8,0.6,0)$ at 60 m/s perpendicular to the axis. The forcing is applied once before each step. Each requested step fits within the production CFL limit. The solver uses the usual upwind enthalpy transfer and its 2.8 W m⁻² K⁻¹ sensible-heat exchange coefficient. This test isolates these two processes. Freely evolving momentum, ground temperature and weather forecasts are outside its scope.

All cells start with the same column mass of each gas, taken from the globe's area-weighted mean. At the test temperature the mixture remains gaseous. Let $C$ denote the resulting column heat capacity in J m⁻² K⁻¹, $n$ the radial unit vector and $b=(-0.6,0.8,0)$ the initial warm direction. For the divergence-free continuum velocity, $C$ is constant. The air-temperature departure $T'$ satisfies $DT'/Dt=-2.8T'/C$. With $\theta=60t/R$ and Meridian's authored radius $R$, the exact solution in kelvins is

$$ T'(n,t)=8\exp(-2.8t/C)\,[b\cos\theta+(a\times b)\sin\theta]\cdot n . $$

At 120° the continuum amplitude is 7.9060 K. The reference integrates $n$ over each cell using $dA=R^2\,d\lambda\,d(\sin\phi)$, including both full-longitude polar caps. This gives the exact cell-average initial and final temperatures. Equal cell areas allow direct arithmetic means for RMS errors. The polar statistic uses cells whose centre satisfies $|\sin\phi|\ge0.75$.

## What sets the error

| Rings | Cells | Default RMS (K) | Default polar RMS (K) | Integrated RMS (K) | Integrated polar RMS (K) |
|---:|---:|---:|---:|---:|---:|
| 6 | 74 | 1.757 | 2.115 | 1.756 | 2.167 |
| 12 | 290 | 1.050 | 1.395 | 1.046 | 1.432 |
| 24 | 1,154 | 0.597 | 0.765 | 0.594 | 0.774 |

These grid comparisons use 2,048 steps of 25.5663 s each. Halving the step twice at 12 rings changed the default temperature field by 0.001855 K and then 0.000927 K RMS. The ratio of 2.00 agrees with first-order temporal self-convergence. The RMS error against the exact solution increased slightly with the smaller steps, from 1.0502 to 1.0527 K. At this resolution spatial error dominates. A shorter step alone does little to recover the temperature signal.

A least-squares fit to the three Cartesian dipole components separates attenuation from positional lag. At 12 rings the default rule yields an amplitude of 6.182 K against the exact 7.906 K and lags the exact position along the imposed trajectory by 2.43°. At 24 rings it retains 6.967 K and lags by 0.72°. The lost amplitude explains much of the broad anomaly’s temperature error.

In this flow, continuum column mass stays uniform. The maximum local fractional column mass deviation on 12 rings was 0.01588 under the default face rule and below $2\times10^{-13}$ under the integrated rule at all tested time steps. These are local errors. The field-amplitude and temperature errors persist even when the uniform mass field is preserved. Both rules use first-order donor-cell enthalpy advection.

## Controls and reproduction

A stationary case with the same surface temperature and heat capacity tests the source term alone. The analytic continuum temperature differed from the result by $1.55\times10^{-7}$ K RMS. Every cell agrees with the exact explicit-Euler recurrence $T'_N=(1-2.8\,\Delta t/C)^N T'_0$ within $2\times10^{-9}$ K. In a separate temporary build, removing the enthalpy flux while preserving gas advection triggered the test's temperature-bounds failure. A second temporary build that disabled sensible exchange failed the stationary relaxation check.

From the repository root, on a Linux C++20 host, run

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Source/StarProject/SurveyWeather.cpp Source/StarProject/SurveyAtmosphereModel.cpp \
  Tools/WeatherValidation/TiltedHeat.cpp -o /tmp/star-tilted-heat
/tmp/star-tilted-heat > /tmp/tilted_heat.csv
```

The CSV records 11 runs, including the stationary control. A failed spatial, temporal, physical-bounds or source check exits with an error. The measured table used GCC 14.2 on x86-64 Linux.
