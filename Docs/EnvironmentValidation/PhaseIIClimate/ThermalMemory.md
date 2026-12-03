# Thermal memory over 256 rotations

How long does a planet remember a +3 K perturbation to its initial soil and air temperatures? Run paired controls and warmed states on Meridian and Rime, the two worlds with the largest residual warming in the four-rotation survey. Both members of each pair use the same 74-cell production grid, 15 s timestep, stellar geometry and material inventories. The game profiles are untouched. The table uses the difference between full-rotation area-time mean air temperatures at the same forcing phase.

| Planet | First rotation below 1/e of initial warming | Effective decay time, rotations 16–64 | Effective decay time, rotations 128–256 | Remaining difference at rotation 256 | Control's final net storage |
|---|---:|---:|---:|---:|---:|
| Meridian | 81 | 79.57 rotations | 80.86 rotations | +0.126 K (4.20%) | −0.5011 W/m² |
| Rime | 194 | 190.11 rotations | 197.12 rotations | +0.806 K (26.87%) | −0.07587 W/m² |

For two rotation indices $a,b$, calculate the effective e-folding interval as $(b-a)/\ln[\Delta T_a/\Delta T_b]$. The first crossing is measured directly from the tabulated signal. It does not require extrapolating an exponential fit. The original 3 K difference is the denominator for reported retained fractions.

The independent two-reservoir linearization at authored equatorial temperatures predicts 75.55 and 170.59 rotations. With surface radiative damping $d=4\sigma T^3$, exchange coefficient $h$, and soil/air capacities $C_s,C_a$, the positive decay rates are the roots of $r^2-Ar+B=0$, where $A=(d+h)/C_s+h/C_a$ and $B=dh/(C_sC_a)$. The slow e-folding time is $[A+\sqrt{A^2-4B}]/(2B)$ in seconds. The full model resolves day/night forcing, latitude-dependent temperatures and circulating gas. A single local damping temperature is only an approximation to its globally averaged decay.

Rime retained more than a quarter of its initial air-temperature offset after 256 rotations. Its effective decay time lengthened over the measured intervals. Meridian almost lost the perturbation while its control continued to cool. Convergence between initial conditions and zero net planetary storage are distinct acceptance questions.

Four trajectories took **8,970,240 globe steps** in total. Maximum species/mineral inventory drift was **6.96 × 10⁻¹³** and maximum normalized global energy residual **1.88 × 10⁻¹²** over all rotation-end checks. The first four per-rotation air means for each trajectory reproduced the previous matrix at the recorded precision. Full-region budgets, cell finiteness and endpoint checks execute on every run. The compact [output](thermal_memory.csv) stores the four temperature means, both differences, each control/warmed storage rate and the maximum error for each pair. These long runs use only the coarse grid. A convergence estimate of the slowest modes requires longer higher-resolution runs.

From the repository root:

```sh
python Tools/WeatherValidation/PhaseIIClimate.py Docs/EnvironmentValidation/PhaseIIClimate --slow-memory --jobs 3
```

The compiler and platform requirements match the [climate-ledger run](README.md).
