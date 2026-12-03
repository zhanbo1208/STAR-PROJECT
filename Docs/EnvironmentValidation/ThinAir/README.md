# Thin-air thermal relaxation and accelerated replay

The reference solver accepted a physically valid low-density Cinder column, then advanced its air temperature outside the supported interval. A +1 K air perturbation and $10^{-5}$ times the authored gas inventory reproduce the failure at the regular 15 s timestep on the original `501e34a` kernel. Thin columns equilibrate with the surface faster than a fixed transport step. The production fix is local to sensible heat exchange in the shared root/expedition kernel. No profile or serialized field changes.

## Conservative step

Let $C_s,C_a>0$ be ground and gas heat capacities per area. Let $R$ be the substep's net radiative surface power per area, $h=2.8$ W m⁻² K⁻¹, and $S_0=h(T_s-T_a)$. The original equations with frozen radiation are

```text
C_s dT_s/dt = R − h(T_s − T_a)
C_a dT_a/dt =     h(T_s − T_a).
```

Put $x=h\Delta t(1/C_s+1/C_a)$. The exact interval mean sensible power is

$$
\overline S=S_0 r+R\frac{C_a}{C_a+C_s}(1-r),\qquad r=\frac{1-e^{-x}}{x}.
$$

For $x\le0.5$ the kernel retains the reference explicit increment. For $x\ge1$ it uses the exact mean. Between those values, the cubic smoothstep interpolates the two means. This avoids a jump as a transported column crosses the threshold. At every $x$ the same sensible increment is subtracted from soil and added to air. The internal exchange cannot change their combined energy. Net radiation is frozen exactly as it was before. Condensation and advection still have their respective operator splitting and validation requirements.

The test solves independently for total stored energy and the analytic temperature contrast, sampling a case with zero horizontal flux on the first step. It exercises 42 combinations of both signs of a 1 K air anomaly, three timesteps (7.5, 15 and 30 s), and seven relaxation numbers (0.1, 0.5, 0.75, 1, 2, 200 and 1,000,000). The largest absolute error for the exact branch is 4.26 × 10⁻¹⁴ K and the largest combined energy residual is 9.07 × 10⁻⁹ J/m². In the smooth transition, the result lies between explicit and analytic endpoints by construction. Those cases test boundedness, not exact equality to continuous time.

## Stress, replay and reproduction

Four 74-cell planetary environments start with $10^{-5}$ of each authored gas inventory, a +1 K gas anomaly and an almost pole-on star. Run 960 fixed steps at 3,600× clock rate, acquire the backlog in one call, pause for 30 days of wall time with debt outstanding, and restore in a distinct process. All columns satisfied the existing state validator. Every restored floating-point field matched both uninterrupted debt processing and paced stepping. This is a same-build host serialization fixture for weather fields; native Unreal slot serialization is covered by its own acceptance driver.

A second executable built against the original reference source rejected the manufactured solution and produced an invalid thin atmosphere in the four-body scenario. Under default gas inventories, both executables produced identical checkpoint bytes across all four 290-cell planets after four simulated hours with the prescribed tilted star. The checkpoint SHA-256 was `3227afc53f9dba17dd46eed58d2506f3752c4bb761be2cd191562b79e35dfc9c` with Windows GCC 16.2.0 UCRT. Compare bytes within one toolchain; the digest is not a cross-platform golden value.

```sh
git worktree add --detach ../star-thin-air-baseline 501e34a571500a4502b29bcb23eb30a84d8b4d28
python Tools/WeatherValidation/ThinAirStress.py Docs/EnvironmentValidation/ThinAir --baseline ../star-thin-air-baseline
```

The optional baseline worktree enables the historical failure and byte comparison. The manufactured and replay tests also run with only the candidate checkout. On Windows, set CXX to the installed g++.exe and make its runtime DLLs available on PATH. [Analytic results](thin_air_columns.csv) · [Replay and digest](thin_air_replay.txt) · [Independent probe](../../../Tools/WeatherValidation/ThinAirStress.cpp) · [Shared numerical implementation](../../../Playtests/MissionGuidance/Source/StarProject/SurveyWeatherKernel.inl)

The continuum model and authored heat-transfer coefficient become increasingly uncertain at low density. The numerical fix prevents a valid saved state from failing during a thermal step, while physical calibration of heat transfer in a rarefied atmosphere remains open.

## Canonical four-planet regression

Run `python Tools/WeatherValidation/PhaseIICentury.py Docs/EnvironmentValidation/ThinAir --jobs 3` at the candidate revision to repeat the archived reference case at exactly 290 cells, 15 s and 100 rotations for each planet. The full shared kernel used for this run had source SHA-256 `330a33b58ceed7481baa9bde4995d95ba5c72e4f3b3a70e1c10058b6d124aa2a`. The host recorded 3,000,000 globe updates and 36 accepted comparisons. All four temperature extrema, maximum wind, dust range and species inventory metrics matched the archived 12-significant-digit values for each world. The only differing physical field was Cinder's maximum radial wind residual, differing by 1.39 × 10⁻¹⁶ m/s. Maximum inventory drift was 6.97335 × 10⁻¹³ and maximum radial wind was 2.23 × 10⁻¹⁵ m/s (rounded upward).

The comparator requires absolute temperature agreement within 10⁻⁶ K, wind-speed agreement within 10⁻⁷ m/s, suspended mass agreement within 10⁻¹¹ kg/m², and absolute radial speed below the existing 10⁻¹⁰ m/s harness threshold. The inventory guard keeps the original 10⁻¹⁰ closed-system acceptance in the simulation as well as the comparator's 10⁻⁹ cross-build discrepancy limit. These thresholds allow machine/libm roundoff and are much smaller than published spatial discretization discrepancies. Memory size, timings and executable identity can vary by toolchain and are excluded from physical comparisons. [Measured metrics](century.csv) · [Comparison by body and field](century_comparison.csv) · [Historical results](../century_replay.csv)
