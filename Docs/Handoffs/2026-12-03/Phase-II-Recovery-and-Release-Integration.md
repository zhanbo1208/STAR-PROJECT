# STAR-PROJECT — Phase II Recovery, Finalization & Release Integration Mission

## Comprehensive Git LFS Recovery, Unreal Engine Diagnostics, Branch Consolidation, Native Runtime Validation, and GitHub Delivery

---

## 1. Primary Pursuing Goal

Your primary objective is to resolve the outstanding technical, environmental, integration, and validation blockers preventing STAR-PROJECT Phase II from reaching a fully reviewable and reproducible native game release candidate.

The previous development phase has produced substantial mathematical research, numerical simulation infrastructure, experimental environmental models, native C++ implementations, and integration interfaces. However, several critical release requirements remain incomplete.

This assignment is specifically intended to resolve those outstanding problems.

Do not begin another unrelated research phase. Do not replace existing functionality with new experimental systems merely to demonstrate progress.

Your mission is to recover, repair, consolidate, compile, cook, package, execute, validate, and publish the existing development成果 as a coherent integration candidate.

Proceed autonomously through every reasonable and authorized recovery method available in your execution environment.

Do not stop after identifying a problem that you have already been assigned to solve.

Do not treat a failed command, unavailable dependency, unsuccessful download, or initial compilation error as sufficient justification to terminate the mission.

Investigate the root cause, attempt appropriate alternative solutions, validate the result, and continue until the relevant problem is resolved or a genuine external dependency has been demonstrated.

---

## 2. Repository and Historical Baseline

Official repository:

https://github.com/zhanbo1208/STAR-PROJECT

The previous audit identified the following development candidates.

### Pull Request #13

https://github.com/zhanbo1208/STAR-PROJECT/pull/13

Branch:

`codex/dynamic-planetary-environment`

Previously observed head:

`aa417842dc622d53b2817cff0b180f8156807a1a`

### Pull Request #14

https://github.com/zhanbo1208/STAR-PROJECT/pull/14

Branch:

`codex/phase-ii-climate-integration`

Previously observed head:

`2ba63d2bc70d1093031cc10fe1c7d465b29f67e1`

### Additional Integration Branches

- `codex/phase-ii-meridian-visual-integration`
- `codex/phase-ii-orbit-gallery-integration`

### Previously Observed Main Revision

`c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`

These are historical reference points. They must not be assumed to represent the current repository state.

Begin by retrieving the latest available repository information, active pull requests, branch heads, and development checkpoints.

Determine whether any of the previously reported problems have already been resolved by concurrent development agents.

Avoid repeating completed work.

---

## 3. Mandatory Background Reading

Read the relevant repository instructions and development records before modifying the project.

At minimum, inspect:

- `AGENTS.md`
- `.agents/skills/star-project-dev/SKILL.md`
- `README.md`
- `Docs/AtmosphereMission.md`
- `Docs/AtmosphereDevelopmentHandoff.md`
- `Docs/AtmosphereDevelopmentLog.md`
- `Docs/AtmosphereValidation.md`
- `Docs/AtmosphereRenderingInterface.md`
- `Docs/PhaseIIAcceptanceReport.md`
- `Docs/PhaseIIEnvironmentProgress.md`
- `Docs/EnvironmentValidation/WindowsPhaseII/README.md`
- `Docs/EnvironmentValidation/WindowsPhaseII/NativeEvidence.json`
- `Docs/EnvironmentValidation/WindowsPhaseII/SourceManifest.json`
- `Tools/WeatherValidation/WindowsAcceptance.md`
- `Tools/WeatherValidation/WindowsAcceptance.py`
- `Tools/WeatherValidation/WindowsAcceptanceTest.py`
- `Tools/WeatherValidation/MeridianVisuals/README.md`
- `Tools/WeatherValidation/OrbitGallery/README.md`
- `BuildEditor.ps1`
- `PackageWindows.ps1`

Locate equivalent updated files if the repository structure has changed.

Inspect the actual scripts and implementations, not merely their summaries.

Use the previous Phase II pursuing goal and its acceptance matrix as the authoritative description of the engineering requirements that remain outstanding.

---

## 4. Previously Identified Release Blockers

The previous audit established the following historical problems.

### Blocker A — Incomplete Local Git LFS Hydration

- Required root Unreal Engine assets: 122.
- Locally recovered and SHA-256-verified assets: 47.
- Unhydrated assets: 75.
- Total missing payload size: 174,432,639 bytes.

Affected content included planetary maps, orbital stations, port assets, transit infrastructure, vessel content, materials, and textures.

The previous execution environment reported that the GitHub LFS batch hostname could not be resolved.

This establishes a local retrieval failure. It does not establish that the corresponding binary objects are absent from GitHub's remote LFS storage.

### Blocker B — Unreal Engine Initialization Failure

The native Windows Editor and Game targets reportedly compiled and linked successfully.

However, an attempted native automation launch encountered an access violation during early engine initialization.

The reported exception was:

`0xC0000005`

The startup trace included:

- `FGenericPlatformMisc::GetMachineId`
- `FWindowsPlatformMisc::SetStoredValue`
- Output-device initialization or logging functions.

A separate registry probe reported Windows error 5, indicating access denied when attempting to access the Unreal Engine Identifiers registry key.

The causal relationship between the registry access failure and the engine crash still requires investigation.

### Blocker C — Incomplete Shader Cooking and Packaging

Because the required binary assets were not fully available, the established acceptance driver stopped before cooking.

No complete packaged-game acceptance result was produced.

### Blocker D — Divergent Development Branches

The atmospheric development and Phase II integration branches advanced independently after their shared baseline.

The previous audit identified a newer aerosol-support study in PR #13 that was not yet included in PR #14.

The precise divergence must be recalculated from the current repository state.

### Blocker E — Incomplete Native Runtime Acceptance

The following release gates were previously unresolved:

- Full packaged `StarProject.` automation suite.
- Port, Field, and Orbit cross-process checkpoint tests.
- Instrumented express-route verification.
- Actual atmospheric cloud traversal.
- Orbital docking regression.
- Hardware-rendered environmental validation.
- Combined Claude rendering integration.
- Player-controlled surface-to-station exploration.

Your mission is to resolve these issues systematically.

---

# PART I — GIT LFS ASSET RECOVERY

## 5. Establish an Authoritative Asset Inventory

Before attempting further downloads, reconstruct the exact required asset inventory for the current integration candidate.

Do not assume that the historical count of 122 assets remains correct after subsequent development.

Inspect:

- Git-tracked asset paths.
- `.gitattributes`.
- `.lfsconfig`, if present.
- Git LFS configuration.
- Current branch and commit.
- Existing LFS pointer objects.
- Existing local binary assets.
- Local LFS object storage.
- Relevant visual integration branches.

For every required LFS asset, determine:

1. Repository-relative file path.
2. Referencing commit or branch.
3. Expected LFS SHA-256 object identifier.
4. Expected binary size.
5. Whether the Git pointer exists.
6. Whether the local working-tree file exists.
7. Whether the local LFS object exists.
8. Whether the working-tree file is a pointer or an actual binary payload.
9. Whether the binary matches the expected SHA-256.
10. Whether remote availability has been verified.

Create a machine-readable asset manifest.

Suggested output:

`Docs/EnvironmentValidation/PhaseIIFinalization/LFSAssetManifest.json`

Also provide a human-readable summary.

Distinguish the following cases explicitly:

- Correctly hydrated.
- Present in the local LFS cache but not checked out.
- Present locally but corrupted.
- Local pointer only.
- Missing local file.
- Remotely downloadable.
- Confirmed remote object error.
- Authentication or authorization failure.
- Network or DNS failure.
- Remote status unknown.

Do not classify all unhydrated files as missing from GitHub.

---

## 6. Audit the Git and Git LFS Environment

Inspect the actual environment in which the previous retrieval failure occurred.

Use appropriate diagnostic commands, including:

```powershell
git --version
git lfs version
git lfs env
git status --short
git remote -v
git branch -avv
git worktree list
git lfs ls-files --long
```

Inspect the relevant configuration values and their origins.

Investigate:

- Incorrect LFS endpoints.
- Repository-specific LFS URL overrides.
- Remote-specific LFS configuration.
- Incorrect fetch inclusion or exclusion rules.
- Disabled LFS smudge filters.
- `GIT_LFS_SKIP_SMUDGE`.
- Proxy configuration.
- Credential helper availability.
- Git Credential Manager status.
- Git executable inconsistencies.
- Multiple Git installations.
- Incorrect repository or worktree selection.
- Sparse checkout restrictions.
- Local LFS storage overrides.
- Insufficient disk space.
- Filesystem permission problems.
- Corrupted or incomplete object-cache entries.

Record the configuration differences between any working and failing environments.

Do not expose authentication tokens, passwords, proxy credentials, signed download URLs, private certificate material, or other sensitive information in logs or committed documentation.

Do not replace existing Git hooks indiscriminately.

Do not change global Git configuration when a repository-local or command-specific correction is sufficient.

---

## 7. Diagnose Network Connectivity and DNS Resolution

The previous failure specifically involved the inability to resolve the Git LFS batch hostname.

Investigate this issue independently from Git repository access.

Successful access to the GitHub website or GitHub API does not necessarily establish successful access to the LFS object-transfer service.

### 7.1. Determine the Actual Endpoint

Obtain the effective LFS endpoint from `git lfs env` and the relevant repository configuration.

Do not assume that every object is downloaded directly from `github.com`.

The LFS batch endpoint may return separate authorized object-download destinations.

Identify the relevant hostnames through legitimate client output or sanitized diagnostic traces.

### 7.2. Test Network Layers Separately

Where available, use ordinary network diagnostics such as:

```powershell
Resolve-DnsName github.com
Test-NetConnection github.com -Port 443
git ls-remote origin
```

Perform equivalent DNS and HTTPS checks for the actual LFS endpoint discovered in the current environment.

Distinguish:

- DNS resolution failure.
- TCP connection failure.
- HTTPS or TLS failure.
- Proxy connection failure.
- Authentication failure.
- Server-side rejection.
- Transfer-host failure.
- Bandwidth or quota restriction.
- Agent sandbox networking limitations.

Inspect whether the ordinary Git remote is accessible while LFS transfers fail.

### 7.3. Compare Authorized Execution Environments

If the project is accessible through multiple legitimate execution environments, compare their behavior.

Potential environments include:

- The current development shell.
- An authorized local Windows terminal.
- An available Git Bash environment.
- An existing WSL environment.
- Another approved development workstation.
- An approved GitHub integration or CI environment.

Do not assume that access in one environment implies access in another.

If a restricted environment cannot perform the download, use an authorized alternative when available.

Do not bypass sandbox restrictions, organizational network policies, account permissions, or security controls.

### 7.4. Apply Targeted Corrections

If a demonstrable configuration error is found, make the smallest reversible correction necessary.

Possible corrections may include:

- Restoring the correct repository remote.
- Removing a stale repository-local LFS endpoint override.
- Correcting unintended fetch exclusions.
- Restoring a functional Git LFS filter configuration.
- Using the approved credential helper.
- Correcting an obsolete repository-local proxy setting.
- Restarting a failed client process.
- Using bounded retries for transient network errors.

Verify the effectiveness of each correction.

Do not disable TLS certificate verification, install untrusted certificates, disable security software, modify system-wide firewall rules, or make unauthorized DNS and network-policy changes.

If a system-level change is genuinely required, document it precisely and request the relevant owner approval.

---

## 8. Attempt Direct Recovery from the Official GitHub Repository

Direct recovery from the official repository is the preferred solution.

Once the correct repository, candidate revision, and LFS endpoint have been established, attempt normal Git LFS retrieval.

Use a clean, isolated development checkout or worktree.

The following commands represent an initial recovery procedure. Adapt them to the installed Git LFS version and actual candidate revision.

```powershell
git lfs install --local
git fetch origin
$Candidate = git rev-parse HEAD
git lfs fetch --include="Content/**" --exclude= origin $Candidate
git lfs checkout
```

Before execution, confirm that the isolated worktree is checked out at the intended candidate.

Inspect any existing hooks before installing or updating Git LFS configuration. Do not force-overwrite custom hooks.

Alternatively, where appropriate:

```powershell
git lfs pull --include="Content/**" --exclude=
```

Use command-specific include and exclude arguments when necessary to avoid unintended persistent configuration changes.

If a complete batch retrieval fails:

1. Identify the precise failure.
2. Attempt a smaller representative asset group.
3. Determine whether individual categories can be downloaded.
4. Compare successful and unsuccessful objects.
5. Retry transient failures with reasonable backoff.
6. Recover additional groups incrementally.
7. Recheck the remaining missing inventory after each successful operation.

Do not repeatedly attempt the same failing command without collecting new diagnostic information.

Avoid unnecessary downloads of unrelated historical assets.

---

## 9. Independently Verify Remote LFS Object Availability

If ordinary Git LFS retrieval remains unsuccessful, determine whether the failure concerns the remote objects themselves or the execution environment.

### 9.1. Understand the Evidence Boundary

Git LFS stores small pointer records in Git while the actual binary payloads reside in LFS object storage.

A pointer containing:

- An object identifier.
- An expected size.
- A Git LFS specification version.

does not prove that the binary payload is currently downloadable.

Likewise, failure to connect to the LFS endpoint does not prove that the payload is absent.

### 9.2. Use the Official LFS Batch Protocol

Where the available tools and permissions support it, inspect legitimate download responses through the Git LFS client or the official LFS Batch API.

Official protocol documentation:

https://github.com/git-lfs/git-lfs/blob/main/docs/api/batch.md

Use the repository's discovered and authorized LFS endpoint.

Submit download requests containing the expected object identifiers and sizes.

Begin with a small representative selection of missing assets.

Expand to the remaining inventory once the method is established.

For each requested object, determine whether:

- A valid download action is returned.
- The object download succeeds.
- The downloaded payload matches its expected size.
- The downloaded payload matches its expected SHA-256.
- A specific per-object error is returned.
- The request fails before an object-specific response is received.

Do not guess object-storage URLs.

Do not retain or publish temporary signed URLs or sensitive transfer headers.

### 9.3. Interpret Errors Correctly

Use the actual response context and protocol semantics.

Examples:

- DNS failure: remote availability remains unknown.
- Connection timeout: remote availability remains unknown.
- HTTP 401: authentication must be investigated.
- HTTP 403: inspect permissions, service restrictions, or quota-related messages.
- HTTP 404 at the repository or endpoint level: investigate endpoint correctness and access before concluding that a specific object is absent.
- Object-level 404 from a valid, authorized LFS batch response: potential evidence that the particular object is absent.
- Object-level 410: investigate whether the object was removed.
- HTTP 429: respect rate limits and retry only when appropriate.
- Temporary server failures: use bounded retries.
- Quota or bandwidth errors: document the account-level restriction and request owner intervention where required.

When possible, independently confirm an apparent missing-object result using another authorized environment or a repeated valid request.

A successful HTTP response without downloaded and verified binary content is not sufficient to mark an asset as recovered.

---

## 10. Recover Assets from Legitimate Local Sources

If the remote retrieval path remains unavailable, investigate whether the required binary payloads already exist in authorized local project storage.

The previous development session searched many local files and archives, but that search was specific to its execution environment.

Other development workstations or newer checkpoints may contain the required objects.

Inspect relevant authorized locations, including:

- The repository's actual LFS media directory.
- Existing Git worktrees.
- Other STAR-PROJECT clones.
- Previously hydrated project directories.
- Existing development branches.
- Known project backups.
- Archived project source distributions.
- Previous packaging staging directories.
- Authorized project asset caches.
- Existing project artifacts associated with the exact source revision.

Use `git lfs env` and Git metadata to locate the actual LFS storage directory instead of assuming a fixed `.git/lfs/objects` location.

Search by expected file size and SHA-256.

Prioritize exact binary identity over filenames.

A file with the correct filename but the wrong SHA-256 is not an acceptable replacement.

Do not search unrelated private user directories or personal files outside the authorized project scope.

Do not attempt to reconstruct original source assets from cooked content unless it is technically justified and separately documented. Cooked assets may not be suitable as replacements for original Unreal source assets.

Preserve all recovered objects in a verified staging area.

Use supported Git LFS operations to hydrate the intended worktree wherever possible.

---

## 11. Construct an Automated Asset Verification Tool

If equivalent tooling does not already exist, develop a reusable asset verification utility.

Suggested location:

`Tools/WeatherValidation/AssetRecovery/`

The utility should:

- Enumerate required tracked assets.
- Read canonical LFS pointer records.
- Extract object identifiers and sizes.
- Detect pointer-only working-tree files.
- Inspect the local object cache.
- Calculate SHA-256 using streamed reads.
- Compare actual and expected sizes.
- Identify corrupted assets.
- Deduplicate identical LFS object identifiers.
- Produce structured JSON and CSV reports.
- Return a nonzero exit status when required assets are unavailable.
- Produce a concise recovery summary.

Where appropriate, implement an explicit report-only mode before enabling any recovery operation.

Add automated tests for:

- Correctly hydrated assets.
- Pointer-only files.
- Missing files.
- Incorrect sizes.
- Incorrect hashes.
- Duplicate object identifiers.
- Invalid pointer records.
- Paths containing spaces.
- Missing LFS storage directories.
- Partial recovery.

Do not create a recovery script that overwrites existing files without prior validation.

Integrate the utility into the established Windows acceptance preflight when doing so improves reliability.

Preserve the behavior of existing valid workflows.

---

## 12. Verify Complete Asset Hydration

Once the recovery process succeeds, verify the complete required inventory.

Use Git LFS consistency checks appropriate to the installed version.

Relevant commands include:

```powershell
git lfs fsck --objects HEAD
git lfs fsck --pointers HEAD
```

Use a non-modifying diagnostic mode where supported, or perform checks in an isolated checkout.

Be aware that some Git LFS integrity checks may relocate corrupted cache entries. Preserve relevant evidence before attempting recovery.

Independently verify the actual working-tree binary files using the asset manifest.

The following conditions must be satisfied:

- Every required asset exists.
- Every required asset contains actual binary content.
- Every required binary size matches its pointer.
- Every required SHA-256 matches its pointer.
- No required Unreal asset remains an unhydrated LFS pointer.
- Required integration-branch materials and textures are included.
- The candidate source revision is recorded.

Do not declare asset recovery complete merely because `git lfs pull` returned exit code zero.

Proceed only when the actual asset inventory has been validated.

---

## 13. Escalation Procedure for Confirmed Remote Asset Loss

If specific remote LFS objects are genuinely absent, prepare a targeted recovery request for the project supervisor.

Do not ask the supervisor to re-upload the entire repository unless the evidence establishes that this is necessary.

Produce an exact missing-object manifest containing:

- Repository-relative asset path.
- Referencing Git commit.
- LFS SHA-256 identifier.
- Expected size.
- Repository endpoint tested.
- Sanitized object-specific server error.
- Verification date.
- Recovery methods already attempted.
- Whether an exact local copy was discovered elsewhere.

If the missing objects exist on an authorized workstation and the relevant upload has been approved, restore the missing LFS objects using the supported Git LFS publication workflow.

For targeted restoration, the installed client may support:

```powershell
git lfs push --object-id origin <verified-object-oid>
```

Replace the placeholder with a verified missing object identifier.

Confirm that the corresponding binary actually exists in the local LFS cache before attempting upload.

For broader restoration, consult the official Git LFS documentation and restrict the operation to the necessary refs.

Do not automatically perform an unrestricted upload of all historical LFS objects.

Consider repository quotas, upload permissions, and the project supervisor's authority.

After restoration, independently retrieve the uploaded objects from a clean authorized environment and verify their hashes.

Do not treat a reported upload success as the final acceptance result.

---

# PART II — UNREAL ENGINE STARTUP AND ENVIRONMENT RECOVERY

## 14. Reconstruct the Native Windows Environment

The previous session reportedly compiled the project using:

- Unreal Engine 5.8.4.
- Engine changelist 58902052.
- MSVC toolchain 14.44.35230.
- Windows SDK 10.0.26100.0.

Verify the actual currently available environment.

Inspect:

- Unreal Engine installation path.
- Engine build version and changelist.
- Visual Studio installation.
- Compiler version.
- Windows SDK version.
- Python installation.
- Required .NET components.
- Graphics adapter and driver availability.
- Available system memory.
- Available disk space.
- Temporary-directory access.
- User-profile directory access.
- Project directory permissions.
- Derived Data Cache availability.
- Build and packaging prerequisites.

Determine whether the current process is running inside an interactive Windows session, a restricted service account, an automated sandbox, or another execution context.

Document meaningful differences from the previously successful native compilation environment.

Do not upgrade or downgrade the project's canonical Unreal Engine version without justification and owner approval.

---

## 15. Investigate the Unreal Engine Access Violation

Treat the reported `0xC0000005` startup failure as a separate problem from missing LFS content until evidence demonstrates a relationship.

The earlier failure occurred before automation initialized.

Your objective is to establish the root cause, not merely suppress the visible error.

### 15.1. Reproduce the Failure

Where possible, reproduce the failure using the exact relevant executable and launch configuration.

Record:

- Executable path.
- Executable SHA-256.
- Source revision.
- Engine version.
- Launch arguments.
- Working directory.
- User-session type.
- Process exit code.
- Engine log.
- Crash report.
- Relevant stack trace.
- Whether automation initialization was reached.

Distinguish an actual crash from an ordinary exit without a test report.

An exit code of zero without evidence that the requested tests ran must not count as a passing automation result.

### 15.2. Establish Minimal Reproduction Cases

Construct a controlled comparison using available legitimate configurations, such as:

- Launching the installed Unreal Editor normally.
- Opening a known-good minimal Unreal project.
- Launching STAR-PROJECT without automation commands.
- Launching a map-independent diagnostic configuration.
- Running an appropriate commandlet.
- Running a minimal automation filter.
- Comparing supported NullRHI and hardware-rendered launches.

Use an existing engine-provided test project where available, or create a disposable diagnostic project in an isolated directory.

Do not modify the production project merely to establish a minimal reproduction.

Determine whether the failure is:

- Engine-wide.
- Specific to the execution account.
- Specific to the launch mode.
- Specific to the STAR-PROJECT module.
- Specific to a project plugin.
- Specific to graphical initialization.
- Specific to file or registry permissions.
- Specific to automation initialization.

### 15.3. Investigate the Reported Registry Failure

Examine the relationship between the reported registry access denial and the engine initialization stack.

Determine whether the installed Unreal Engine version requires access to a user-scoped identifier location.

Inspect relevant permissions through ordinary read-only diagnostic mechanisms.

Where engine source is available, inspect the relevant implementation and error-handling behavior.

Do not assume that the access-denied result is definitively responsible for the access violation.

Check whether a normal, authorized interactive Windows session can initialize the same engine successfully.

If a user-profile or registry permission correction is required, identify the smallest necessary change and explain why it is required.

Do not:

- Modify protected registry permissions without authorization.
- Disable User Account Control.
- Grant broad system permissions.
- Change ownership of protected system resources.
- Fabricate machine identifiers to evade execution restrictions.
- Patch engine security checks merely to suppress an error.
- Attempt to escape the execution sandbox.

If an administrator-controlled permission correction is necessary, provide the project owner with the exact evidence and proposed remediation.

### 15.4. Investigate Alternative Root Causes

If registry access does not adequately explain the failure, investigate:

- Invalid command-line arguments.
- Incompatible engine binaries.
- Incorrect plugin initialization.
- Missing runtime dependencies.
- Corrupted user-scoped configuration.
- Broken environment variables.
- Invalid temporary paths.
- Logging initialization failures.
- Graphics-driver incompatibility.
- Stale build artifacts.
- Incorrect working-directory assumptions.
- Module startup errors.

Use controlled experiments to isolate variables.

Make targeted fixes rather than changing multiple unrelated settings simultaneously.

---

## 16. Improve Native Diagnostic Infrastructure

Review the existing `WindowsAcceptance.py` driver and associated tests.

Determine whether the current driver accurately distinguishes:

- Build failure.
- Asset preflight failure.
- Process launch failure.
- Startup crash.
- Automation initialization failure.
- Automation report absence.
- Individual test failure.
- Test timeout.
- Incomplete test execution.
- Successful native acceptance.

Extend the driver where justified.

Potential improvements include:

- Explicit process-exit classifications.
- Better crash-log collection.
- Missing-report detection.
- Engine-version validation.
- Candidate executable hash verification.
- Source revision recording.
- LFS hydration preflight integration.
- Separate diagnostic and release modes.
- Bounded process timeouts.
- Structured failure summaries.
- Reproduction commands.
- Clear distinction between host tests and Unreal tests.

Add regression fixtures for every meaningful failure classification.

Do not implement an acceptance parser that reports success when the evidence is missing or ambiguous.

---

# PART III — BRANCH CONSOLIDATION AND INTEGRATION

## 17. Audit All Active Development Branches

Retrieve the latest relevant branch and pull request information.

Inspect:

- `main`.
- PR #13 and its development branch.
- PR #14 and its development branch.
- Meridian visual integration work.
- Orbital gallery integration work.
- Other relevant newly created continuation branches.

Determine:

- Shared ancestors.
- Unique commits.
- Divergent changes.
- Overlapping files.
- Duplicate implementations.
- Textual merge conflicts.
- Semantic integration conflicts.
- Missing dependencies.
- Unpublished local changes within your authorized workspace.

Use appropriate Git inspection commands, such as:

```powershell
git fetch origin
git log --graph --oneline --decorate --all
git merge-base <branch-a> <branch-b>
git log --left-right --cherry-pick --oneline <branch-a>...<branch-b>
git diff --name-status <branch-a>...<branch-b>
```

Substitute the verified current refs.

Do not assume that historical divergence counts remain current.

---

## 18. Create a Unified Integration Candidate

Develop a clean integration strategy that preserves all relevant work from the atmospheric and Phase II branches.

Use an isolated integration branch or worktree.

Suggested branch name:

`codex/phase-ii-finalization`

Adapt the name if another continuation branch already serves this purpose.

Integrate the latest compatible成果 from PR #13 and PR #14.

Pay particular attention to the aerosol-support research previously identified as absent from the Phase II integration candidate.

Preserve:

- Scientific research.
- Numerical diagnostics.
- Transport improvements.
- Native stability corrections.
- Experimental vertical layers.
- Mineral population models.
- Regional coupling.
- Persistent environmental research archives.
- Explorer interfaces.
- System Atlas observatory features.
- Performance measurements.
- Existing regression infrastructure.

Do not blindly select one branch's version of an overlapping file.

Resolve conflicts according to the intended behavior, mathematical invariants, source ownership, and current architectural design.

After each significant conflict resolution:

1. Inspect the resulting code.
2. Verify the relevant behavior.
3. Execute targeted regression tests.
4. Document the resolution.
5. Commit the validated integration milestone.

Preserve historical commits and attribution.

Do not force-push, rewrite other agents' branches, or discard the project owner's changes.

---

## 19. Validate Scientific Compatibility After Integration

The merged candidate must preserve the validated reference behavior.

Re-run the appropriate existing numerical validation tools.

At minimum, verify:

- Original equilibrium atmospheric queries.
- Four-planet fixed-step simulation.
- Deterministic environment-clock behavior.
- Save and restore.
- Legacy checkpoint migration.
- Mass conservation.
- Energy accounting.
- Thin-atmosphere stability.
- Spherical transport.
- Aerosol budget diagnostics.
- Regional exchange.
- Independent local inventory accounting.
- Experimental vertical-layer tests.
- Explorer query behavior.
- System Atlas data compatibility.

Use the established Phase II replay driver:

```powershell
python Tools/WeatherValidation/PhaseII/run.py Build/PhaseIIFinalReplay --suite full
```

Verify the actual driver arguments before execution if its interface has changed.

Repeat longer-duration experiments when the integrated changes can affect their results.

Do not rerun expensive historical experiments unnecessarily when a targeted comparison establishes that their production inputs remain unchanged.

If a regression appears, identify the introducing change, construct a reproducible case, and repair it before proceeding.

---

# PART IV — CLAUDE VISUAL INTEGRATION

## 20. Consolidate Environmental Simulation and Rendering

Respect the established division of responsibilities.

Codex owns:

- Physical simulation.
- Environmental state.
- Runtime interfaces.
- Numerical correctness.
- Technical integration.

Claude owns:

- Artistic direction.
- Atmospheric appearance.
- Cloud materials.
- Environmental visual design.
- Authored visual assets.

Integrate the latest compatible rendering work without unnecessarily redesigning it.

Verify the authoritative environment-provider interface.

Ensure that:

- Only one environmental clock controls the relevant simulation.
- Planetary illumination follows the authoritative stellar direction.
- Cloud motion follows the intended environment-driven displacement.
- Global aerosol extinction is applied once.
- Regional haze represents the intended residual contribution.
- Optical quantities use the correct units.
- Visual history is reset appropriately after loading.
- Pause freezes the expected environmental animation.
- Time acceleration remains coherent.
- Existing authored cloud geometry and material behavior are preserved.

---

## 21. Restore and Generate Required Visual Assets

Inspect the current visual integration instructions.

Determine which assets must be:

- Retrieved from Git LFS.
- Copied from verified authored source content.
- Generated using existing project asset-generation scripts.
- Registered for cooking.
- Included through dynamically loaded material dependencies.

Do not replace missing authored materials with arbitrary placeholders merely to achieve a successful cook.

Temporary diagnostic placeholders may be used only in isolated tests, and their use must be clearly identified.

They cannot satisfy final visual acceptance.

Verify the required assets against their expected source revisions and hashes.

When asset generation is necessary, preserve:

- The generation script.
- Input parameters.
- Source assets.
- Engine version.
- Generated asset paths.
- Reproduction instructions.

Coordinate with the visual integration branch rather than creating competing artistic implementations.

---

# PART V — WINDOWS BUILD, SHADER COOKING AND PACKAGING

## 22. Rebuild the Exact Unified Candidate

After the source integration and required asset recovery are sufficiently complete, compile the exact unified candidate.

Use the established project scripts.

Verify their current arguments before execution.

The previously documented build entry points include:

```powershell
.\BuildEditor.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.8"
```

and:

```powershell
.\PackageWindows.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.8"
```

Where appropriate, select a fresh candidate-specific output directory.

Do not overwrite the only existing known-good package.

Record:

- Source Git SHA.
- Working-tree status.
- Source manifest.
- Engine version.
- Compiler version.
- Build configuration.
- Executable hashes.
- Build logs.
- Compiler warnings.
- UHT results.
- Linking results.

Resolve genuine compilation and linkage problems.

Do not suppress significant compiler diagnostics without understanding their implications.

---

## 23. Investigate Shader Cooking Failures

Once the asset preflight passes, execute the established shader-cooking and packaging workflow.

If cooking fails, determine the exact failure category.

Investigate:

- Missing source assets.
- Missing referenced dependencies.
- Invalid package paths.
- Missing dynamically loaded materials.
- Incorrect cooking configuration.
- Broken material references.
- Shader compiler failures.
- Unsupported shader permutations.
- Plugin dependencies.
- Invalid textures.
- Redirector problems.
- Incorrect engine-version assumptions.
- Derived Data Cache issues.
- Insufficient disk space.
- Filesystem access restrictions.

Use the first actionable failure in the logs rather than treating all subsequent cascading errors as independent root causes.

Construct targeted reproduction cases where practical.

Correct configuration or implementation problems without removing required game content.

Do not exclude maps, materials, or gameplay-critical assets merely to obtain a nominally successful package.

Do not classify an asset-stripped diagnostic build as the complete game release candidate.

---

## 24. Execute the Established Native Acceptance Driver

Use the repository's existing Windows acceptance workflow.

Example:

```powershell
python Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8" --output Build/PhaseIIFinalAcceptance
```

Adapt the command to the actual installed engine and current driver interface.

The acceptance workflow must produce inspectable evidence for:

- Editor compilation.
- Game compilation.
- Unreal Header Tool execution.
- Required asset hydration.
- Shader cooking.
- Windows Development packaging.
- Actual packaged-game execution.
- Unreal automation initialization.
- Required test discovery.
- Test execution.
- Test report generation.
- Individual test outcomes.

Retain complete or appropriately sanitized logs.

If the driver fails, investigate and resolve the cause.

If a previously successful stage must be repeated because the candidate changed, record that relationship.

Ensure that the tested executable was actually built from the intended integration candidate.

---

# PART VI — COMPLETE NATIVE GAMEPLAY VALIDATION

## 25. Execute the Full Unreal Automation Suite

Run the complete relevant `StarProject.` automation suite against the candidate.

Use the established repository configuration and Unreal automation reporting mechanism.

Verify that:

- Required tests are discovered.
- Required tests actually execute.
- Reports are produced.
- Individual failures are visible.
- Skipped or incomplete tests are distinguished from passes.
- Timeouts are handled correctly.
- The candidate identity is recorded.

Do not count an empty automation report as success.

Do not remove failing tests from the required suite to improve the displayed pass rate.

Investigate all actionable regressions.

Distinguish existing failures from failures introduced by the integration candidate.

---

## 26. Verify Native Cross-Process Save and Restore

Execute the established Port, Field, and Orbit restart verification.

The intended validation involves six separate game processes:

- Port write.
- Port read.
- Field write.
- Field read.
- Orbit write.
- Orbit read.

Inspect the current implementation and expected markers.

Verify:

- Correct profile identity.
- Correct scenario identity.
- Correct write/read phase.
- Environment timestamp restoration.
- Cloud displacement restoration.
- Planetary weather-state restoration.
- Player-state restoration.
- Vessel-state restoration.
- Navigation-state restoration.
- Legacy checkpoint handling.
- Corrupted newest-slot recovery.
- Transactional state consistency.

Retain all required logs.

A generic successful journal test is not sufficient evidence that the separate restart phases executed.

---

## 27. Execute Native Exploration and Environmental Tests

Perform the established automated gameplay scenarios.

Where available and authorized, additionally perform a real interactive playthrough.

### Required Exploration Scenarios

**Scenario A — Surface Environment**

Verify that atmospheric pressure, temperature, density, wind, altitude, and environmental instruments behave coherently during surface exploration.

**Scenario B — Surface-to-Orbit Traversal**

Verify continuous movement through the atmosphere and existing cloud deck into space.

Inspect atmospheric transitions, solar illumination, cloud behavior, navigation, and environment sampling.

**Scenario C — Orbital Docking**

Verify that the integrated environmental system does not destabilize existing orbital approach, docking, vessel positioning, or navigation behavior.

**Scenario D — Urban Transit**

Execute the established express route, station transitions, and relevant city-navigation tests.

**Scenario E — Geological Exploration**

Verify the existing geological exchange and environmental observations associated with survey locations.

**Scenario F — Save and Resume**

Verify that the actual game can save, terminate, restart, and recover the intended environmental and gameplay state.

**Scenario G — Environmental Time Control**

Verify normal progression, pause, acceleration, and restoration.

Distinguish automated inputs, scripted cameras, and actual player-controlled testing.

Do not describe a camera-only sequence as a successful player-controlled gameplay scenario.

---

## 28. Validate Experimental Local and Multilayer Interfaces

Where compatible with the existing Phase II adoption gates, verify that the implemented experimental interfaces can be exercised safely within a controlled native scenario.

In particular, inspect:

- Global-to-local environmental coupling.
- Redbank regional mineral exchange.
- Local atmospheric sampling.
- Experimental multilayer state.
- Environmental archive compatibility.
- Explorer observations.

Do not automatically enable experimental configurations globally.

A controlled native test configuration is preferable to silently changing the shipping solver.

For local environmental activation, verify:

- Correct planetary ownership.
- Explicit activation state.
- Consistent timestamps.
- Conserved exchange ledgers.
- No double-counted inventories.
- Safe deactivation.
- Save and restore behavior.
- Fallback to the reference model.

If full production adoption still requires scientific calibration or design approval, document that boundary explicitly.

---

# PART VII — PERFORMANCE AND RELEASE QUALITY

## 29. Measure Native Runtime Performance

Once a working packaged candidate is available, measure actual game-runtime costs.

Separate:

- Game-thread environmental update cost.
- Weather catch-up processing.
- Environmental query cost.
- Local-domain update cost.
- Serialization cost.
- Rendering integration cost.
- Shader and graphics workloads.
- Frame-time distribution.
- Memory consumption.

Compare representative scenarios with the prior working reference where available.

Use repeatable camera paths or gameplay scenarios.

Separate performance capture from recording-heavy visual evidence when the recording itself materially affects performance.

Report median and relevant tail latency.

Investigate significant regressions.

Do not claim that the previous standalone solver microbenchmarks establish actual packaged-game performance.

---

## 30. Conduct a Final Scientific and Technical Regression Audit

Before publication, verify that release recovery has not damaged the substantive research成果 inherited from Phase I and Phase II.

Confirm that:

- The validated default weather configuration remains available.
- Existing mathematical invariants remain satisfied.
- Reference planetary parameters are preserved.
- Navigation and coordinate semantics remain compatible.
- Experimental features remain explicitly identified.
- Existing saves are not silently reinterpreted.
- Renderer interfaces consume the correct quantities.
- Scientific evidence remains reproducible.
- Existing game systems remain intact.

Review the original Phase II A–M work packages and update their acceptance statuses using actual evidence.

Do not mark an experimental implementation as production-ready solely because it compiles.

---

# PART VIII — GITHUB PUBLICATION AND FINAL HANDOFF

## 31. Maintain Continuous GitHub Checkpoints

GitHub publication is mandatory.

After every substantial validated recovery or integration milestone:

1. Review the changes.
2. Run the relevant tests.
3. Create a descriptive commit.
4. Push the commit to the authorized continuation branch.
5. Verify the remote commit.
6. Update the progress ledger.
7. Record the precise next action.

Publish meaningful source code, test scripts, asset manifests, documentation, and sanitized validation evidence.

Do not publish:

- Authentication credentials.
- Signed download URLs.
- Private registry information.
- Sensitive environment-variable contents.
- Unrelated personal files.
- Unnecessary proprietary engine binaries.
- Redundant build caches.
- Unnecessary large generated artifacts.

Respect existing Git LFS policies.

---

## 32. Produce a Comprehensive Finalization Report

Create a durable finalization report within the repository.

Suggested path:

`Docs/PhaseIIFinalizationReport.md`

The report must contain:

### A. Executive Summary

Describe the actual recovery and integration outcomes.

### B. Git LFS Recovery

Provide:

- Initial missing asset count.
- Updated required asset count.
- Recovered asset count.
- Remaining unavailable objects.
- Verified remote availability.
- Root causes of failed retrieval.
- Recovery methods used.
- Final SHA-256 verification status.

### C. Unreal Engine Recovery

Describe:

- Reproduced startup failures.
- Investigated hypotheses.
- Established root causes.
- Applied corrections.
- Remaining environment restrictions.
- Final startup behavior.

### D. Branch Consolidation

Record:

- Starting branches.
- Relevant commit identifiers.
- Shared ancestry.
- Integrated changes.
- Resolved conflicts.
- Final candidate revision.

### E. Build and Packaging

Provide the outcomes and evidence for:

- UHT.
- Editor compilation.
- Game compilation.
- Shader cooking.
- Packaging.
- Executable generation.

### F. Native Runtime Acceptance

Report each required gameplay and automation scenario individually.

### G. Scientific Regression Results

Provide the updated Phase II A–M acceptance matrix.

### H. Remaining Limitations

Distinguish genuine technical blockers, unavailable infrastructure, design decisions, and experimental features awaiting adoption.

### I. Reproduction and Restart

Provide exact commands, relevant file paths, candidate hashes, and the next executable step.

---

## 33. Mandatory Final Acceptance Matrix

Maintain a structured matrix using the following status categories:

- PASS
- FAIL
- BLOCKED
- NOT RUN

At minimum, include:

| Acceptance Gate | Required Evidence |
|---|---|
| Latest repository audit | Verified current branch heads |
| LFS pointer inventory | Complete machine-readable manifest |
| Remote LFS availability | Valid object-specific evidence |
| Required asset hydration | Complete binary-size and SHA-256 verification |
| Branch consolidation | Published unified candidate |
| Numerical regression suite | Executed test results |
| UHT | Native build logs |
| Development Editor | Successful compilation and linkage |
| Development Game | Successful compilation and linkage |
| Engine startup | Actual process initialization evidence |
| Shader cooking | Successful cook logs |
| Windows packaging | Complete package and provenance |
| Packaged game launch | Actual runtime evidence |
| Unreal automation suite | Complete native test report |
| Port restart | Verified write/read records |
| Field restart | Verified write/read records |
| Orbit restart | Verified write/read records |
| Express route | Successful report and ordered trace |
| Surface-to-orbit traversal | Executed scenario evidence |
| Orbital docking | Executed regression evidence |
| Claude visual integration | Cooked runtime and visual evidence |
| Performance acceptance | Measured native runtime results |
| GitHub synchronization | Verified remote commits |
| Pull Request publication | Reviewable PR targeting main |

Never mark a gate as PASS without evidence appropriate to that gate.

A blocked test remains BLOCKED even if its supporting source code has been implemented.

---

## 34. Submit the Unified Candidate Through a Pull Request

Create or update a comprehensive Pull Request targeting `main`.

Determine whether it is most appropriate to update PR #14 or create a dedicated finalization PR.

Avoid redundant competing Pull Requests.

Clearly reference:

- PR #13.
- PR #14.
- Relevant visual integration branches.
- The exact integrated source revision.
- The relationship between the final candidate and its dependencies.

Include:

- Recovery summary.
- Asset completeness evidence.
- Branch integration summary.
- Technical fixes.
- Scientific regression results.
- Native build and package results.
- Native gameplay acceptance.
- Remaining blockers.
- Reproduction instructions.
- Final acceptance checklist.

Retain draft status if mandatory release gates remain unresolved.

Mark the Pull Request ready for review only when the applicable evidence supports that status.

The project supervisor retains final authority over merging into `main`.

Do not merge into `main` independently.

---

# PART IX — AUTONOMOUS EXECUTION AND BLOCKER ESCALATION

## 35. Productive Continuation Requirements

This assignment requires actual execution.

Do not submit a report that merely recommends commands you were capable of executing yourself.

Do not stop after:

- Reading the repository.
- Discovering that LFS files are missing.
- Reproducing the existing DNS failure.
- Discovering a registry access problem.
- Successfully compiling the Editor.
- Successfully compiling the Game.
- Resolving a single merge conflict.
- Producing an initial diagnostic script.

Continue to the next relevant stage.

If asset recovery is blocked, continue with independent work such as:

- Branch consolidation.
- Remote object diagnostics.
- Asset inventory automation.
- Engine startup investigation.
- Native test-driver improvements.
- Numerical regression tests.
- Visual integration preparation.
- Packaging configuration inspection.
- Reproducible recovery documentation.

If native startup is blocked, continue recovering assets and preparing the complete integration candidate.

Use available resources efficiently. Avoid repeated experiments that cannot produce new information.

Maintain bounded retries, explicit timeouts, and durable checkpoint commits.

---

## 36. Genuine External Blockers

A task may be classified as externally blocked only when reasonable authorized investigation has established that the necessary condition cannot be satisfied with the available resources.

Examples include:

- Confirmed missing GitHub LFS objects with no accessible local source.
- Repository-owner-controlled LFS quota restrictions.
- Required credentials or permissions that have not been granted.
- A required Windows session unavailable to the current agent.
- Administrator-controlled system permissions.
- Missing proprietary engine components.
- Required design decisions outside your authority.

For every externally blocked task, provide:

1. Exact blocker.
2. Supporting evidence.
3. Affected deliverables.
4. Recovery methods already attempted.
5. Reason those methods failed.
6. Smallest necessary action from the project supervisor.
7. Exact continuation command or procedure after resolution.

Do not ask the supervisor to perform broad, unnecessary corrective actions.

If only a small number of LFS objects require restoration, request those exact objects.

If only one specific permission is required, identify that permission instead of requesting unrestricted administrative access.

---

## 37. Completion Criteria

The pursuing goal is fully achieved only when the mandatory engineering and publication requirements are satisfied.

A successful outcome should include:

- Complete verified asset hydration.
- A coherent integrated development candidate.
- Preserved scientific and numerical functionality.
- Successful native Unreal initialization.
- Successful shader cooking.
- Successful Windows packaging.
- Executed native automation tests.
- Verified cross-process save and restore.
- Verified exploration and docking behavior.
- Validated Claude rendering integration.
- Reproducible runtime performance evidence.
- Complete GitHub publication.
- A comprehensive Pull Request ready for supervisor review.

If any mandatory requirement remains blocked, report the exact status and preserve a complete restart point.

Do not falsely declare the entire mission complete.

---

## 38. Immediate Execution Instruction

Begin immediately.

First retrieve the latest repository and Pull Request states.

Then establish the authoritative asset inventory and determine whether the previously missing assets are:

1. Available in the local LFS cache.
2. Recoverable from existing authorized project workspaces.
3. Downloadable directly from GitHub.
4. Unavailable because of network or authentication restrictions.
5. Genuinely missing from remote LFS storage.

Prioritize recovery from the official GitHub repository.

Investigate the network and LFS configuration failures systematically.

In parallel, where practical, prepare the unified integration candidate and investigate the Unreal Engine startup failure.

Continue through compilation, cooking, packaging, native gameplay verification, scientific regression testing, and final publication whenever the necessary prerequisites become available.

Commit and push validated milestones continuously.

Do not substitute diagnosis for remediation when remediation is possible.

Do not substitute a list of recommendations for actual engineering work.

Do not substitute successful compilation for successful gameplay execution.

Do not substitute Git LFS pointer files for verified binary assets.

Do not substitute incomplete test reports for demonstrated acceptance.

Your objective is to bring STAR-PROJECT Phase II as close as responsibly possible to a complete, verified, reproducible, and reviewable game integration candidate, while resolving every technical blocker that can be resolved within your authorized execution environment.

Proceed systematically, preserve all meaningful成果, and deliver the final candidate through GitHub for the project supervisor's review.
