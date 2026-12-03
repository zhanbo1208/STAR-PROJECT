# Size-dependent aerosol extinction at 550 nm

## Question and scope

The residence inversion maps the tested two-day, one-year and ten-year settling times
to spherical particle diameters. The game currently converts suspended mineral mass to
green optical depth with one effective coefficient, 430 m²/kg, and splits the global
Mie scale into 93% scattering and 7% absorption. This experiment asks whether those two
optical assumptions remain compatible with the residence-derived sizes.

It is a diagnostic bound, not a new material definition. The fictional planets have no
measured mineral composition or size distribution. Two published terrestrial mineral
dust analogues bracket weak and strong absorption at 550 nm:

| Analogue | Complex refractive index |
|---|---:|
| Weak absorption | 1.51 + 0.0021 i |
| Strong absorption | 1.61 + 0.0213 i |

These are the two clay/hematite aggregate endpoints tabulated by
[Kahn et al. (2005)](https://doi.org/10.1029/2004JD004550), based on the limiting
mixtures of Sokolik and Toon. They are sensitivity inputs, not claims that Meridian,
Ferrum, Rime or Cinder contain those minerals.

## Exact-sphere calculation

For diameter \(d\), wavelength \(\lambda=550\) nm and complex refractive index \(m\),
the size parameter is

\[
x={\pi d\over\lambda}.
\]

`Tools/WeatherValidation/ParticleOptics.py` evaluates the homogeneous-sphere Mie series
through order

\[
N=\left\lceil x+4x^{1/3}+2\right\rceil,
\]

following the truncation used by [Wiscombe (1980)](https://doi.org/10.1364/AO.19.001505).
The Riccati–Bessel functions and their derivatives use SciPy's spherical Bessel
implementation. The recurrence identities and their electromagnetic-scattering role are
listed by [NIST DLMF](https://dlmf.nist.gov/10.51) and
[NIST DLMF §10.73](https://dlmf.nist.gov/10.73).

The resulting extinction, scattering and absorption efficiencies satisfy
\(Q_{ext}=Q_{sca}+Q_{abs}\). For a monodisperse spherical population, the mass extinction
coefficient is

\[
\kappa_{ext}={3Q_{ext}\over2\rho_p d}.
\]

At authored optical depth \(\tau\), the current game implies suspended mass
\(q_g=\tau/430\), whereas the analogue sphere requires \(q_M=\tau/\kappa_{ext}\).
The CSV reports both columns and their ratio for every residence row.

## Quantitative result

The 72 residence cases produce 144 optical cases. The table below combines both optical
analogues and all six density/viscosity combinations for the three localized-source
worlds.

| Residence | World | Diameter (µm) | \(\kappa_{ext}\) (m²/kg) | Relative to 430 |
|---:|---|---:|---:|---:|
| 2 days | Meridian | 16.66–52.83 | 26.50–82.82 | 0.0616–0.1926 |
| 2 days | Ferrum | 4.527–14.824 | 107.79–306.34 | 0.2507–0.7124 |
| 2 days | Rime | 18.39–58.36 | 23.97–74.43 | 0.0557–0.1731 |
| 10 years | Meridian | 0.287–1.026 | 1,092.98–8,385.06 | 2.542–19.500 |
| 10 years | Ferrum | 0.0109–0.0539 | 7.23–436.83 | 0.0168–1.016 |
| 10 years | Rime | 0.275–1.042 | 995.27–7,443.44 | 2.315–17.310 |

The fixed coefficient is therefore not compatible with both ends of the residence
sensitivity. If the game-implied mass were retained, the two-day analogue spheres would
produce only 5.6–71.2% of the authored green optical depth on the three source worlds.
At ten years, Meridian and Rime would instead produce 2.3–19.5 times the authored depth,
while Ferrum spans 1.7%–101.6%. The ten-year single-scattering albedo ranges are
0.741–0.991 on Meridian, 0.00195–0.615 on Ferrum and 0.725–0.991 on Rime. A universal
nominal 93/7 scattering/absorption scale split is not supported either.

Cinder remains diagnostic only: its current atmosphere needs a net aerosol sink, and its
one- and ten-year diameter inversions approach molecular-cluster scales where homogeneous
bulk spheres are not a defensible physical model.

## Numerical checks and decision boundary

- The exact series agrees with the independent Rayleigh small-sphere limit within
  6.77e-7 relative for both optical analogues at \(x=10^{-3}\).
- Lossless spheres conserve extinction and scattering from \(x=0.003\) to 350; the
  largest absolute residual in the five checks is 5.56e-17.
- The 144 production rows span \(x=0.00334\)–333.37 and 3–364 series orders.
- Adding 20 orders changes extinction by at most 1.65e-10 relative.

This result rejects using the current 430 m²/kg coefficient to turn any one tested
settling time into a physical particle default. A gameplay candidate first needs a
world-specific size distribution and composition, then must integrate extinction over
that distribution while preserving the transported mass ledger. Nonspherical particles,
aggregation and wavelength dependence remain outside this spherical green-light bound.
No production coefficient, weather state, save schema or Claude-owned renderer asset is
changed by this experiment.

The next [lognormal distribution sweep](ParticleDistribution.md) performs that integration
for four mode widths while holding the bulk settling residence at ten years. Broadening
the mode changes individual coefficients but does not reconcile one universal coefficient
across Meridian, Ferrum and Rime.

## Reproduction

SciPy and NumPy are required in addition to the existing C++20 toolchain.

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-particle-optics \
  --rotations 1 --particle-residence --particle-optics
cmp /tmp/star-particle-optics/particle_residence.csv \
  Docs/EnvironmentValidation/particle_residence.csv
cmp /tmp/star-particle-optics/particle_optics.csv \
  Docs/EnvironmentValidation/particle_optics.csv
```

Committed output: [particle_optics.csv](particle_optics.csv).
