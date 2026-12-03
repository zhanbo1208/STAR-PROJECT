# Phase II planetary environment

The continuation starts from PR #13 at `501e34a571500a4502b29bcb23eb30a84d8b4d28`, over upstream main `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`. The previous mission, active baseline and original review stay in [PR #13](https://github.com/zhanbo1208/STAR-PROJECT/pull/13). Phase II uses `codex/phase-ii-climate-integration` for concurrent work and targets main for supervisor review.

The pursuing goal covers four-planet energy closure, reduced vertical dynamics, conservative spherical transport, finite aerosols, parent/local exchange, transactional replay, ephemerides, rendering, runtime costs, stress testing, a data-driven observatory and explorer queries. The fixed-clock, donor-cell and single-layer shipping configurations remain the regression references. Experiments use independent switches or separate harnesses. The acceptance gate includes real Win64 builds, cooked content, process restarts, express journey and visual flight evidence.

## Checkpoints

| Package | Verified development | Remaining test |
| --- | --- | --- |
| D, J2 | Shared-grid linear-upwind and linear-centred reconstruction and a conservative equal-area remap. The first 80 transport cases and six remaps are in [the evidence directory](EnvironmentValidation/PhaseIITransport/). On the 290-cell polar circuit the best peak retention reached 32.53%, versus 6.44% for donor cell. Linear-upwind had the smallest quarter-turn centroid error of the four, 1.50°. | Complete method comparison, cost and stress audit before any production selection. |
| A, I | The Windows host has UE 5.8.4 CL 58902052. The branch inherited the existing typed visual adapter and pinned visual PRs #9 and #10. | Verify native toolchain, actual LFS payloads, cook and interactive release gates. |
| B, C, E–H, J–M | Development and verification in progress. | Record each package's paths, measured outcomes and limits in the final handoff. |

The review branch is the handoff for this phase. Validated source, small machine-readable results and rerun instructions travel together. The supervisor decides integration into main.
