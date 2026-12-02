# Four-planet environment development log

## Mission and baseline

Continue the owner's dynamic planetary environment mission on `codex/dynamic-planetary-environment`. The acceptance target is a single authoritative simulator in the main UE project, shared with the standalone expedition's weather implementation, with deterministic time, four body states, regional sampling, optical output, preservation of existing checkpoints, measurements, and a verified Windows build when available. Claude owns cloud materials and visual direction. The owner retains merge authority.

Starting upstream `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`, latest release tag `v0.8.0`; clean checkout before this mission. Both other upstream heads are ancestors of main (`1b505b1` atmosphere/geology and `65147f9` Mission Guidance). The atlas remains an independent HTML application. PR #9 targets orbital proxies and regional dust; #10 adds wind-driven visual state on its own branch. The full-scale volcanic sample was already validated on `6672899` and archived at `1878dee` in the collaborating fork.

### Runtime audit

The root scene places Meridian at the origin, uses an authored station and quantum route, a four-skid landing check, and body-relative flight controls. Its V instrument reads the equilibrium column; sample lockers use regulated pressure. Root stable celestial IDs begin at 1; expedition planet indexes begin at 0. The expedition has an independent Unreal project under Playtests/MissionGuidance with four dynamic globes, a fixed 15 s climate update, species exchange, local Redbank mine dust, and flight instruments tied to local air. The initial root does not run these globes. Import the solver while preserving each game's existing authored baseline and save semantics. Keep local weather sampling separate from global sky optics.

### Verification environment

Linux, GNU C++ 14.2, Git LFS 3.6.1. The repository lists 1,323 LFS paths. The initial checkout holds pointers, including the basin cloud material. No UE 5.8.4 Editor, UHT, Windows SDK or Windows packaging target was available on this runner. No baseline native game suite, visual travel, or six-process save test could be executed here. The legacy Three.js preview smoke passed before changes. Current root tests include DockArrival, QuantumTrip, MouseFlight, VesselMotion, BasinTraverse, station/transport and checkpoint coverage. They are separate from playable expedition tests. Preserve default input, travel times and authored station coordinates. Reuse Windows test commands in the handoff.

### First portable checks

The high-latitude zonal wave experiment exercises the production face-flux solver under a prescribed solid rotation. Cases cover the seam, a zonally constant field, explicit settling into the surface reservoir, and three grid resolutions. See Tools/WeatherValidation and the measured CSV under Docs/EnvironmentValidation. No renormalization is applied.
