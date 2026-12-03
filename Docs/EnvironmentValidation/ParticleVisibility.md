# Particle-distribution visibility envelope

## Question and boundary

The residence and optical experiments do not determine a physical aerosol calibration,
but native flight acceptance still needs quantitative expectations at the surface and
through the required 3–7 km cloud-deck traversal. This experiment converts every
committed ten-year lognormal particle case into a visibility envelope at 0, 3 and 7 km.

It deliberately keeps the column mass implied by the unchanged game coefficient and
authored optical depth. It therefore asks how visibility would change **if the same
mass were interpreted using each diagnostic particle coefficient**. It does not select
a composition, change the 430 m²/kg gameplay coefficient, or modify Claude-owned
rendering. The calculations describe aerosol extinction only; they exclude terrain,
cloud occlusion, molecular scattering, illumination and perceptual tone mapping.

## Calculation

For authored optical depth \(\tau_g\), the game-implied aerosol column is
\(q_g=\tau_g/430\). Each distribution coefficient \(\kappa\) gives the diagnostic
column depth \(\tau_c=\kappa q_g\). Both the current game and candidate use the
committed exponential dust scale height \(H_d\):

\[
\beta(z)={\tau\over H_d}e^{-z/H_d}.
\]

The reported 2%-contrast range and locally uniform 10 km horizontal transmission are

\[
R_{2\%}(z)={-\ln(0.02)\over\beta(z)},\qquad
\mathcal T_{10}(z)=e^{-10\beta(z)},
\]

where distance and extinction are expressed in kilometres. For an independent vertical
check, the remaining overhead column is integrated analytically as
\(\tau_{above}(z)=\tau_c e^{-z/H_d}\).

## Quantitative result

The 144 particle-distribution rows at three altitudes produce 432 visibility rows.

| World | Altitude (km) | Current 430 range (km) | Diagnostic range (km) | Diagnostic 10 km transmission |
|---|---:|---:|---:|---:|
| Meridian | 0 | 149.196 | 7.651–92.435 | 0.0060–0.6549 |
| Meridian | 3 | 425.851 | 21.838–263.838 | 0.1667–0.8622 |
| Meridian | 7 | 1,724.219 | 88.421–1,068.251 | 0.6425–0.9640 |
| Ferrum | 0 | 29.468 | 20.138–1,752.146 | 0.1433–0.9779 |
| Ferrum | 3 | 814.168 | 556.386–48,409.633 | 0.9321–0.9992 |
| Ferrum | 7 | 68,003.232 | 46,471.983–4,043,403.391 | 0.99916–0.99999 |
| Rime | 0 | 690.216 | 38.032–433.349 | 0.3575–0.9137 |
| Rime | 3 | 2,144.302 | 118.156–1,346.290 | 0.7181–0.9714 |
| Rime | 7 | 9,720.476 | 535.618–6,102.953 | 0.9296–0.9936 |

At fixed game-implied mass, diagnostic column optical depth spans 0.1211–1.4625 on
Meridian, 0.00202–0.1756 on Ferrum and 0.02389–0.2722 on Rime. Ferrum's short
0.904 km dust scale height makes its local aerosol extinction almost vanish by 7 km,
whereas Meridian and Rime retain substantially more local extinction. This is a testable
altitude signature, not evidence that any diagnostic particle case is the correct one.

## Numerical checks

- Every diagnostic column satisfies \(\tau_c/\tau_g=\kappa/430\) within 2e-11 relative.
- Every visibility row satisfies \(R_c(\kappa/430)=R_g\) within 2e-11 relative.
- The surface vertical integral reproduces the diagnostic column optical depth exactly
  to printed precision; the 3 and 7 km rows use its analytic exponential remainder.
- All 432 rows are finite, positive and generated directly from the committed residence
  and distribution tables.

## Precise native acceptance requirement

On the exact Windows UE 5.8.4 combined candidate, begin from a fresh uniform atmosphere
and log one authoritative environment sample on Meridian, Ferrum and Rime at body-local
altitudes 0, 3,000 and 7,000 m. Each record must contain suspended column mass, dust
scale height, applied green mass-extinction coefficient, local green extinction,
10 km locally uniform transmission and 2%-contrast range. Using the values in that same
record, independently recompute
\(\beta=\kappa q e^{-z/H_d}/H_d\), \(e^{-10\beta}\), and
\(-\ln(0.02)/\beta\). The runtime/query values must agree within 1e-5 relative (or
1e-7 absolute near zero). The fresh-state 430 m²/kg ranges must reproduce the current
column of the table within 0.1%; later dynamic samples are checked against their logged
regional column rather than against the initial table.

During the piloted Meridian surface-to-station route, retain samples below the deck,
inside 3–7 km and above it. Label screenshots as camera evidence only. A screenshot does
not replace the numerical query, and the numerical range does not claim terrain or cloud
visibility. The combined renderer must also demonstrate that the same mineral column is
not applied once globally and again as an unlabelled local residual.

## Reproduction

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-particle-visibility \
  --rotations 1 --particle-residence --particle-distribution --particle-visibility
cmp /tmp/star-particle-visibility/particle_visibility.csv \
  Docs/EnvironmentValidation/particle_visibility.csv
```

Committed output: [particle_visibility.csv](particle_visibility.csv).
