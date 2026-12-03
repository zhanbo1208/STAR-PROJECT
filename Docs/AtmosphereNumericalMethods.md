# Atmospheric physics and numerical methods

## Model selection

The baseline at `c1f23bc` has two distinct purposes for the atmosphere. The root Meridian game needs a continuous altitude profile for a flight lasting minutes. The Mission Guidance solver evolves surface columns for hours, exchanges material across adjacent cells, and can save every column. This development reuses the latter solver with the former game's established physical inputs. The common numerical implementation is in [SurveyWeatherKernel.inl](../Playtests/MissionGuidance/Source/StarProject/SurveyWeatherKernel.inl). The root and standalone playtest each supply their own profile adapter.

| Approach considered | What it resolves | Cost or missing information |
|---|---|---|
| Analytical independent vertical columns | Air pressure, temperature, density, altitude and latitude dependence in constant work per query | No mechanism for moving dust between locations or preserving a thermal history. Retain as the reference column. |
| Prognostic gas, heat and dust per surface cell, with an analytical vertical reconstruction | Inventory changes, day-night heating, horizontal flow, deposition and broad regional visibility | Two thermal stores, one horizontal velocity. Regional air is vertically well mixed in composition. This is the implementation under test. |
| Two independently moving layers | Vertical wind shear and tracer exchange between surface and cloud deck | Requires mass, interlayer momentum and enthalpy fluxes and a way to validate them. A second velocity derived by arbitrary scaling would add no evidence about shear. |
| Compressible 3D atmosphere | Vertical motion, sound, convection and a route toward storm-scale physics | Requires trustworthy boundary conditions, radiation and microphysics. Horizontal and vertical acoustic stability constraints would multiply work for four planets. Current material inputs cannot constrain these extra degrees of freedom. |

The model can answer where air warms after dawn, where airborne mineral mass moves, and how optical transmission responds. Its thermal and optical coefficients encode fictional environments. Conserving mass does not establish the accuracy of a particular plume shape, climate or forecast.

## Equilibrium column

Let $R$ be body radius, $z$ signed altitude above its datum, $g_0=4\pi G\bar\rho R/3$, and $Z=Rz/(R+z)$. Since $dZ/dz=g(z)/g_0$, vertical integration with variable gravity reduces to a constant-gravity integral in $Z$. The pressure scale height is $H=R_m T/g$, with $R_m=R_u/\bar M$ the gas constant of the mixture. This follows by substituting the ideal-gas equation into hydrostatic balance. [NCAR atmospheric dynamics notes, §2.7](https://www.cgd.ucar.edu/staff/islas/teaching/2_Equations.pdf)

The datum temperature is $T_0=T_{eq}-\Delta T_{pole}\sin^2\phi$. Atmospheric inventory determines mean datum pressure, $\bar p_0=g_0 M_{atm}/(4\pi R^2)$. The initialized grids distribute a small pressure perturbation in latitude while preserving that total mass. The analytical column uses the continuous spherical mean $\langle\sin^2\phi\rangle=1/3$. The grid subtracts its own discrete mean, so exact mass closure takes precedence over pointwise identity at its cell centres.

The reference lapse rate is $\Gamma=0.65g_0/c_p$ and the lid temperature is $T_L=0.78T_0$. Below the lid, $T=T_0-\Gamma Z$ and $p=p_0(T/T_0)^{g_0/(R_m\Gamma)}$. Above it, $p=p_L\exp[-g_0(Z-Z_L)/(R_m T_L)]$. Pressure, temperature and $dp/dz$ match at the lid. Lapse rate changes there. Terrain depressions use the same column, with a lower bound of $-0.01R$. At $Z\ge20R_mT_0/g_0$, gas pressure, density, temperature sentinel and wind become zero while gravity remains defined. A molecular mean free path calculation would be needed to locate a physical exobase, especially on Cinder.

The dynamic column samples local datum pressure $p_d$, temperature $T_d$ and density $\rho_d$. It reuses the reference vertical temperature shape, $T(z)=T_d T_{ref}(z)/T_{ref}(0)$. Assuming constant composition within this sampled column, integrating $d\ln p/dz=-g(z)/(R_dT(z))$ gives

$$
p(z)=p_d\left[\frac{p_{ref}(z)}{p_{ref}(0)}\right]^{\!p_{ref}(0)\rho_d/[\rho_{ref}(0)p_d]} .
$$

The exponent is dimensionless. It allows a warmer column to expand. Multiplying the baseline pressure by a constant alone would keep the old scale height when temperature or gas composition changes. The reference vacuum cutoff still applies. Datum pressure uses the thin-shell weight approximation, so an exact integral of density over all spherical shells is a different diagnostic from the finite-volume mass budget.

## Time, heating and circulation

The fixed stellar direction at the reference epoch rotates in each body frame by $-2\pi t/P$. The sign makes the substellar longitude move westward on a prograde planet. Irradiance is proportional to $\max(0,\hat n\cdot\hat s)$. With an inertially fixed star, the modeled solar and sidereal periods coincide. Prescribed stellar luminosity, orbital elements and an evolving orbital angular velocity would be needed to distinguish them. The receiving surface mesh stays in its authored frame.

The local exchange $Q=h(T_s-T_a)$, $h=2.8\;\mathrm{W\,m^{-2}\,K^{-1}}$, transfers equal and opposite energy between soil and air. The surface emission uses $\sigma T_s^4$. The effective absorbed substellar flux is $3.12\sigma(T_{eq}-\Delta T_{pole}/3)^4$. A prescribed downward flux $0.22\sigma T_{ref}^4$ approximates background heating. The factors are a calibration: on an isothermal sphere the mean of the positive incidence cosine is $1/4$, and $3.12/4+0.22=1$. An actual sphere with latitude-dependent temperatures can have a different mean radiation budget. There is no independent inference of stellar luminosity or greenhouse opacity here. [Rose, surface energy balance](https://brian-rose.github.io/ClimateLaboratoryBook/courseware/surface-energy-balance/) · [Time-dependent energy balance](https://brian-rose.github.io/ClimateLaboratoryBook/courseware/zero-dim-ebm/)

| Body | Radius km | $p_0$ at equatorial datum, kPa | $T_{eq}$ K | Rotation, h | Surface capacity, J m⁻² K⁻¹ | Root datum aerosol optical depth |
|---|---:|---:|---:|---:|---:|---:|
| Meridian | 1,500 | 29.89 | 252 | 29 | 320,000 | 0.075 |
| Ferrum | 4,900 | 7.95 | 310 | 19 | 170,000 | 0.120 |
| Rime | 2,200 | 15.94 | 126 | 44 | 290,000 | 0.015 |
| Cinder | 3,400 | 0.0895 | 278 | 33 | 220,000 | 0.003 |

One independent diagnostic follows by holding air temperature fixed and linearizing radiation about $T_{eq}$. The surface response time is $C_s/(4\sigma T_{eq}^3+h)$, approximately 13.82, 4.94, 24.76 and 7.96 hours respectively. For sinusoidal forcing with angular frequency $\omega$, the time lag is $\arctan(\omega\tau)/\omega$. This provides an analytical benchmark for a perturbed column. A fully coupled run also exchanges heat horizontally and the actual solar forcing clips at sunset.

For gas column mass $m$, pressure is $p_d=g_0m$. On a reference pressure surface $p_*=g_0\bar m\exp(-1/2)$, an isothermal hypsometric approximation gives the potential $\Phi_*=R_dT_a[1/2+\ln(m/\bar m)]$. Its gradient forces horizontal wind. Flow at latitude $\phi$ responds to $-f\hat n\times\mathbf u$ with $f=2\Omega\sin\phi$, plus drag with a 14,400 s decay scale. The drag and Coriolis terms use implicit midpoint in the tangent plane. With zero drag and forcing, the discrete rotation preserves wind magnitude. A 95 m/s limiter bounds extremes. The evolving wind starts from the analytical six-hour-drag equilibrium wind, so some spin-up is expected. The dynamic formulation requires no division by $f$ at the equator. [NCAR pressure-coordinate momentum equation, eq. 47](https://www.cgd.ucar.edu/staff/islas/teaching/2_Equations.pdf)

Gas species, air enthalpy and suspended dust advect. Horizontal momentum itself has no conservative transport term. The atmosphere therefore does not conserve total angular momentum or reproduce all balanced or vortical flows. A mantle of moving cloud sprites cannot validate circulation. Sensible exchange and radiative forcing vary in importance across planets because pressure, composition and heat capacity differ. The same empirical drag and lifting coefficients across planets remain calibration assumptions, particularly for the very thin Cinder atmosphere.

## Spherical discretization and transport

A cubed sphere offers familiar terrain patch coordinates, but requires cross-face geometry and a conservative remap for existing saves. An icosahedral grid would improve directional isotropy, with extra indexing for global sampling. Uniform latitude-longitude bands crowd the poles. The existing equal-area rings in $\sin\phi$ offer direct sampling and retain the playtest's layout. The polar caps still incur angular averaging error.

With $r$ rings and $s=2r$ sectors, there are $N=rs+2$ cells. A polar cap has height $2/N$ in $\sin\phi$ and a ring has height $2s/N$. Since $dA=R^2 d\lambda\,d\sin\phi$, all cell areas equal $4\pi R^2/N$. Each polar cap shares $s$ distinct faces. Every interior face belongs to two cells with opposite flux signs. Vectors use common body-space Cartesian components. Sampled vectors are projected into the caller's tangent plane. Longitude wraps across the date line, and pole samples converge to the cap value independently of longitude. Setup, storage and each global step scale as $O(N)$; a point query accesses at most four columns.

For cell-average airborne mass $q$ in kg/m², the signed face transfer per area is

$$
\delta q = \frac{L_f\Delta t}{A}\left[u_f q_{donor}+K(q_a-q_b)/d_{ab}\right],
$$

where $L_f$ is face length, $d_{ab}$ is centre-to-centre arc length and $u_f$ is the mean Cartesian wind projected along the normalized difference of the two cell normals. Dust diffusion defaults to $800\;\mathrm{m^2/s}$. The same signed exchange is added to one cell and subtracted from its neighbour. Gas and enthalpy use the donor flux without explicit diffusion. This cancellation conserves the global sum to floating-point roundoff. First-order upwinding spreads narrow features. Higher-order reconstruction would need a positivity limiter to avoid negative mass. [MITgcm tracer advection, §§2.17.1–2.17.2](https://mitgcm.readthedocs.io/en/latest/algorithm/adv-schemes.html)

A sufficient positivity condition is $\Delta t\sum_f (L_f/A)(|u_f|+K/d_{ab})\le1$ for every cell. The kernel precomputes a conservative limit with 96 m/s, a safety factor of 0.8 and a maximum substep of 30 s. Using a 95 m/s wind magnitude bound and the default diffusivity, an independent sum of face coefficients gives maximum dimensionless loss estimates of 0.0200, 0.0498 and 0.1349 on Meridian for 6, 12 and 24 rings at 30 s. The larger-radius planets have smaller coefficients. This bound addresses explicit face transport. Heating, source integration and phase physics have separate conditions.

Wind entrains an explicit surface mineral reservoir with rate $k_e=10^{-7}\max(0,|u|-6)$ per second when speed is expressed in m/s. Settling has rate $k_s=1/172800$ per second. For fixed wind over a substep and total local mineral stock $M$, the source-only solution approaches $q_*=k_e M/(k_e+k_s)$ exponentially. Updating air and soil by equal and opposite increments conserves their sum. No global rescaling corrects the answer after transport. The lift threshold and mass extinction coefficient are effective authoring parameters. An atmosphere-dependent friction velocity and particle-size distribution would be needed for physical saltation scaling across the four worlds.

## Independent polar transport experiment

Run `python Tools/WeatherValidation/TiltedTracer.py` with NumPy. It reconstructs face geometry independently from the C++ implementation and solves a prescribed-flow, source-free and diffusion-free advection problem on a unit sphere. A cosine bell with 30° support radius starts at longitude 180° on the equator. Its sampled peak is normalized to one on each grid. A rigid wind $\mathbf u=\boldsymbol\omega\times\mathbf n$, with $|\boldsymbol\omega|=1$, carries it once around the sphere in $2\pi$ time units. One case circles the equator. One crosses both poles. The continuum solution returns to its initial state. First-order donor transport advances with maximum outgoing Courant number at most 0.25. The script also transports a constant field. This adapts the rigid rotation test geometry used in the Williamson spherical test suite. [E3SM implementation of test case 1](https://docs.e3sm.org/CMDV-testing/SWTC1.html)

| Cells | Rotation axis | Uniform maximum absolute error | Bell peak retained | Relative L1 error after one turn |
|---:|---|---:|---:|---:|
| 74 | Geographic Z | 4.44e−16 | 13.12% | 1.742 |
| 290 | Geographic Z | 1.33e−15 | 17.88% | 1.470 |
| 1,154 | Geographic Z | 4.00e−15 | 24.99% | 1.278 |
| 74 | Equatorial Y | 2.82% | 5.08% | 1.898 |
| 290 | Equatorial Y | 1.59% | 6.29% | 1.726 |
| 1,154 | Equatorial Y | 1.02% | 10.06% | 1.539 |

All cases retained nonnegative concentrations. Relative bell-mass drift stayed below $10^{-14}$. A uniform field drifting by 1.59% on the default polar route identifies a face-quadrature error independent of mass closure. For the same prescribed rigid flow, each exact integrated face flux is $\boldsymbol\omega\cdot(\mathbf n_{end}-\mathbf n_{start})$ with consistently oriented face endpoints. These fluxes telescope around a cell, giving zero discrete divergence. Switching only the quadrature and choosing the same Courant limit reduces the uniform error below $4\times10^{-15}$ on every grid, but the 290-cell polar bell still retains only 6.38% of its peak. Most of the spreading in this experiment is attributable to donor-cell transport and polar cap averaging. This analytic-flux reference requires a known rotation and cannot directly replace fluxes for arbitrary weather. The independent script measures an operator in isolation. The companion [C++ experiment](../Tools/WeatherValidation/TransportExperiment.cpp) exercises the actual implementation with a shorter, near-polar zonal wave.

## Phase behavior and visual interpretation

The column tracks gas-phase N₂, CO₂ and inert gas, plus surface N₂ and CO₂ condensates. Each exchange compares the species partial pressure with its saturation pressure at the ground, limits the exchange by the available inventory, and includes latent and sensible heat. The local relaxation time is 180 s. NIST tabulates the CO₂ Antoine fit over 154.26–195.89 K and the nitrogen fit used here over 63.14–126 K, with pressure in bar. The CO₂ branch extends beyond its fit using a constant latent heat. The N₂ branch suppresses ground exchange below 63.14 K. Low-temperature nitrogen ice deposition needs a separate thermodynamic treatment. [NIST CO₂ vapor pressure](https://webbook.nist.gov/cgi/cbook.cgi?ID=C124389&Type=ANTOINE&Units=SI) · [NIST N₂ phase data](https://webbook.nist.gov/cgi/cbook.cgi?ID=C7727379&Mask=4)

At the equatorial datum, CO₂ partial pressure on Meridian is approximately $0.74\times29.89$ kPa. Solving the NIST fit gives a saturation temperature near 177.8 K, far below the 252 K design temperature there. Ferrum's corresponding value is 167.0 K. At Rime's N₂ partial pressure the fitted value is 65.1 K. These checks concern the stated points only. Ground deposition does not measure airborne cloud droplet mass or cloud coverage.

The root equilibrium optics use a representative Rayleigh cross section per molecule, a mixture average and approximate $\lambda^{-4}$ spectral scaling. They assume an exponential gas density profile to match the UE sky. Aerosols use column optical depth $\tau_a=430\,q$ for $q$ in kg/m². A dust scale height $H_a$ converts the column quantity to local extinction via $\beta_a=\tau_a\exp(-z/H_a)/H_a$. For a short, uniform path, transmission is $\exp(-\beta d)$. A 2% contrast threshold yields ideal visual range $-\ln(0.02)/\beta$. Obstruction, illumination, cloud overlap and curved long-distance rays need separate rendering or ray integration. [Jordan et al., wavelength-resolved molecular cross sections](https://amt.copernicus.org/articles/12/1277/2019/)

PR #9's orbital shading and local dust can consume the same column inventory through different sampling geometries. An orbital ray should integrate extinction along its path. PR #10's authored cloud layer can consume ambient wind and solar geometry and use a labeled coverage proxy. Combining their effects requires a single owner for mineral optical depth along any one ray. Applying the full column in both materials doubles the intended attenuation. The model presently supplies no airborne condensable inventory to turn a coverage proxy into a statement about physical cloud microphysics.

## Development priorities from these results

1. Compare monotone, slope-limited face reconstruction and a conservative face-normal velocity treatment against the tilted bell alongside the coupled ten-rotation experiment. Report peak, phase, extrema and integrated budgets separately.
2. Establish a radiative energy budget and calibrated surface exchange for each body before using the results to predict climates. Report time spent near the wind limiter and near phase-fit bounds.
3. Use planetary coarse cells for broad forcing. For a quarry-scale plume, a regional problem needs a local emission inventory, boundary conditions from the globe and a quantified return or deposition flux. A handheld visibility sample and an orbiting camera should then query consistent underlying reservoirs.
4. Add an upper atmospheric layer only when the interface can exchange mass, enthalpy and momentum conservatively and there are validation cases for wind shear. Required tests include exact rest, constant-density hydrostatics, solid-body rotation and restart equivalence on both layers.
