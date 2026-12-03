# Ferrum dust available to the Redbank inlet

The optional inlet test replaces the prescribed 1% column in the earlier exchange experiment with an integral of two existing vertical profiles. At the expedition's Ferrum equator the datum gas profile gives an aerosol scale height of 957.461 m. Redbank's dust extinction declines on a 3 m scale above the road. With the capture assumption below, 0.31235% of the parent's suspended column contributes to inlet flux at datum. The gameplay road continues to circulate its own 320 kg stock.

## Vertical closure

Let $q$ be the upstream finite-volume cell's suspended column mass in kg/m², $H$ its regional dust scale height, $a$ the road inlet altitude relative to planetary datum, and $l=3$ m the road's dust scale. The budgeted parent density is $q e^{-z/H}/H$ for $z\ge0$. The expedition visibility model sets $H$ to 0.12 times the local equilibrium surface gas scale height. Its initial Ferrum optical depth is 0.075 and the mass extinction coefficient is 430 m²/kg. The root project's global optics use a separate profile with a representative latitude and Ferrum optical depth 0.120. The experiment uses the expedition's inputs throughout. Exponential profiles normalized by column optical depth are described in [Xu, *Aerosol Vertical Profiles*, §1 (2015)](https://unl-vrtm.org/doc/pdfs/unlvrtm_notes_04.pdf).

The experimental capture efficiency at height $h\ge0$ above the inlet is $e^{-h/l}$. This assumes the ability of the local flow to collect ambient dust declines with the same envelope as the road plume. No Ferrum observations constrain that assumption. For crosswind speed $u$ at the face, the captured inflow rate is $29\,\mathrm{m}\,|u|\,qf$, bounded by available donor mass. The effective width 29 m is the integral of the triangular 58 m horizontal footprint. The fraction is

$$
 f=\int_{\max(0,a)}^\infty \frac{e^{-z/H}}{H} e^{-(z-a)/l}\,dz
   =\frac{l}{l+H}
     \begin{cases}e^{-a/H},&a\ge0,\\ e^{a/l},&a<0.\end{cases}
$$

Both branches are dimensionless and continuous at datum. Dust below datum is excluded from this specific reservoir budget. The factor falls when a road above datum encounters thinner ambient dust, or when a road below datum overlaps less of the budgeted column. Multiplying $q$ by $f$ sets an incoming flux density. Each accepted transfer is debited from the parent once and credited to the local reservoir once. Rendering a future coupled mine will require a consistent treatment of regional background versus local excess extinction.

## Numerical evidence

The [six Ferrum runs](redbank_layer.csv) use 6, 12 and 24 latitude rings, a 15 s climate tick, the 0.2 s local maximum substep, and 1,080 s of evolving wind. The two prescribed inlet altitudes, 0 and 15 m, test elevation sensitivity. A separate run below uses the authored road geometry.

| Default 12-ring case | Captured fraction | Import over 10 cycles | Export over 10 cycles |
|---|---:|---:|---:|
| 0 m inlet datum altitude | 0.00312350 | 0.0450978 kg | 1.21326 kg |
| 15 m inlet datum altitude | 0.00307495 | 0.0443968 kg | 1.21325 kg |

The diagnostic constructs a nonempty road band and numerically integrates its normalized production extinction samples against parent density using Simpson's rule. It exercises below-datum, at-datum and elevated inlets, as well as thin and thick parent profiles. On Ferrum the analytic fraction agrees with quadrature to $8.2\times10^{-10}$ relative. Reintegrating inlet flux at 10 ms with the quadrature fraction gives a maximum relative discrepancy below $6\times10^{-10}$ over ten cycles. Across the six runs, the largest absolute residual between road inventory change and applied parent-cell change was $3.02\times10^{-7}$ kg. The gross inlet and outlet are separately recorded. These tests establish numerical behavior under the specified closure. Calibrating the capture profile requires a resolved velocity/entrainment profile or equivalent data.

## Authored road elevation

The [terrain-coupled runs](redbank_terrain.csv) use the detailed expedition terrain triangles and the placement of the Redbank district at the Ferrum landing direction. The district's road coordinates start at its landing-site terrain point. East points along −Y, north along +Z and up along −X. The [district floor calculation](../../Playtests/MissionGuidance/Source/StarProject/SurveyFieldDistrict.cpp) projects the local tangent-plane point radially onto the [detailed terrain](../../Playtests/MissionGuidance/Source/StarProject/SurveyTerrain.cpp) and retains its local up displacement. The host probe calls the same production terrain projection and uses the production world-coordinate conversion.

The intake edge runs from 76 to 134 m east at 40 m north. At each point the host computes the radius of the placed floor point in metres and subtracts the Ferrum reference radius. A 928-point midpoint quadrature gives sampled heights from 0.954 to 2.536 m above datum. The maximum vertical difference between a placed point and the detailed terrain evaluated at its resulting radial direction is 0.00000201 m. A temporary build that projected the inlet onto the coarse base terrain failed this check.

For a uniform upstream cell and fixed regional scale height, integrating the triangular footprint weight times the local capture fraction gives a single equivalent altitude. The terrain's width-weighted mean is 1.747232 m and the equivalent altitude is 1.747175 m. Refining from 232 to 928 points changes the latter by 0.000000154 m. The 12-ring terrain run captures 0.311781% of the upstream column and imports 0.0450156 kg over 1,080 s, 0.18% less than at datum. The export is 1.2132573 kg, and the largest absolute exchange residual among the three terrain runs is below 0.000000095 kg.

These are native C++ evaluations of the authored geometry under host math adapters. A packaged scene test can verify actual spawned transforms and collision contact. Terrain anchoring constrains the inlet geometry. Testing the vertical capture hypothesis still requires a near-surface flow profile.

The following commands reproduce both the height-sensitivity and terrain experiments from the repository root.

```sh
expdir=Playtests/MissionGuidance/Source/StarProject
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone/Terrain \
  -I Tools/WeatherValidation/Standalone -I "$expdir" Tools/WeatherValidation/RedbankLayer.cpp \
  "$expdir"/RedbankDust.cpp "$expdir"/SurveyTerrain.cpp "$expdir"/SurveySystemCoordinates.cpp \
  "$expdir"/SurveyWeather.cpp "$expdir"/SurveyAtmosphereModel.cpp -o /tmp/redbank-layer
/tmp/redbank-layer
/tmp/redbank-layer terrain
```
