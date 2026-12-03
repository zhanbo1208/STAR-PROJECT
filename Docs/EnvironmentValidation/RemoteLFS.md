# Remote Unreal asset availability

## Question

The Linux mission checkout contains Git LFS pointer text instead of hydrated Unreal
binaries. A prior Windows Phase II report listed 75 required assets as missing. The
release question is whether those objects are absent from the official GitHub LFS store
and need owner re-upload, or whether the failure belongs to the local checkout/network.

This checkpoint records, but does not duplicate or merge, the independent verifier owned
by the concurrent climate branch at `7e21e6a5eef1c22eae5e51680c2049a20b4b8dd3`.

## Hosted verification

[GitHub Actions run 47052159313](https://github.com/zhanbo1208/STAR-PROJECT/actions/runs/47052159313)
completed successfully on 2026-12-03 at 06:43 UTC. It used the repository-scoped Actions
token to query the official LFS batch endpoint, followed only the returned HTTPS download
actions, and streamed every canonical root `Content` `.uasset` and `.umap`. Each payload
had to match both the pointer byte size and its SHA-256 object ID; receiving pointer text
also failed the check.

The job reported:

```text
Revision 7e21e6a5eef1c22eae5e51680c2049a20b4b8dd3,
122 paths, 75 historical missing: {'verified': 122}
```

The retained `phase-ii-lfs-evidence` artifact is 8,116 bytes with archive digest
`sha256:852f5d8f63919c1f83e54a314a0627c31c0cc572c481f7c7f18e2a6f2265cad0`.
The workflow artifact expires on 2026-12-17; the job log and branch implementation remain
the durable reproduction record.

## Independent local checks

In a no-smudge detached worktree at the same climate revision:

- all five offline protocol fixtures passed;
- inventory-only mode found 122 canonical paths and the same 75 historical records;
- the complete path, LFS OID and size inventory under root `Content/**` was byte-for-byte
  identical between climate head `7e21e6a` and mission head `02258c2`.

The last comparison is important: the hosted downloads directly cover the assets required
by this mission candidate, not merely similarly named files on another branch.

## Conclusion and native gate

No root Unreal asset in this 122-object inventory needs re-upload. The earlier 75-file
failure was a local hydration/connectivity/credential result, not remote object loss.
This does not mean that the current Linux checkout contains the binaries, nor does it
substitute for a cook or packaged game run.

On the graphics-capable Windows UE 5.8.4 host, use the exact combined candidate and run:

```powershell
git lfs install
git lfs pull --include="Content/**"
git lfs fsck
git lfs ls-files --long --include="Content/**"
py -3 Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8"
```

Acceptance requires all 122 listed paths to be hydrated binaries rather than pointer
text, `git lfs fsck` to pass, and the Windows driver to complete its build/cook, declared
automation suite, six independent restart processes, express-route milestones and normal
surface-to-station flight. If Windows hydration still fails, preserve the exact Git LFS
command, HTTP/credential error and affected OID; do not request re-upload unless an
authenticated official batch request returns a reproducible object-level 404 or 410.
