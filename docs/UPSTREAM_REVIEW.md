# Upstream review (Sprint 4, phase 1)

Question: which upstream x86recomp work overlaps our local patches, and
should the pin move? Sources were read for behaviour and architecture only;
no upstream code was copied. Everything we ship is an original patch
(`tools/recomp/patches/`, 0001-0034) on pin `1c90fe3`, reproducible with
`cmr_recomp.py setup` and `regress.py --patches`.

## Branch state [C]

| Ref | Relation to the pin `1c90fe3` |
|---|---|
| `liberty` | 123 commits ahead; touches 53 HLE files |
| PR #39 | stacked on `liberty`, 120 commits ahead |
| PR #35 | stacked on `liberty`, 119 commits ahead |

PR #39's own commits: fibers, static TLS, Win32 calls into DLLs of a game,
a lifted-DLL list at start-up. PRs #39 and #35 cannot be taken without the
whole `liberty` history.

## Decision: do not migrate [C]

1. The in-scope images need almost none of #39: no image except the
   installer and `wtap.dll` (out of scope) has a TLS directory, and the
   imports contain no Fiber functions, `GetModuleHandleEx` or `VariantInit`.
2. Migrating rewrites 53 HLE files under our 34 patches and invalidates
   every Wine-diffed baseline (4314 + 390 + 378 records) at once. The task
   also forbids blind migration.
3. Our patches 0003 (DE delivery), 0006 (GetProcAddress by ordinal), 0013
   (32-bit C++ EH), 0014 (registry/profile/OLE) and 0021 (DirectDraw v1) are
   already exact against Wine; overlap with `liberty` was not diffed.

## Overlap matrix

| Topic | Upstream | Local | Outcome |
|---|---|---|---|
| Lifted DLL list at start-up | #39 | `loader bind imports` (0018), `--module` lift | Own design; same goal |
| DllMain returning FALSE | #39 behaviour | 0018 sends DLL_PROCESS_DETACH | Idea reused, own code |
| `GetModuleHandleEx`, `VariantInit`/`VariantClear` | #39 | not imported by in-scope images | Not implemented; no evidence of need |
| Fibers, static TLS | #39 | absent | Skipped: no in-scope user |
| C++ EH | `liberty` | 0013 (22 Wine-exact records) | Kept local |
| DirectDraw v1 | none found | 0021 (96 interop records) | Local only |
| dinput legacy | `liberty` (not diffed) | 0024 (95 records) | Local only |
| Lifting Wine's own DLLs | (our experiment) | measured, see `MSVCP60.md` | msvcp60 reuse viable; msvcrt reuse rejected |

Provenance: the only idea taken from upstream is DllMain-FALSE semantics
(#39 behaviour; code is ours). `HLE_ALIAS` (0028) is our own design; the
recomp-toolkit PRs were not diffed against it [U].

## Not reviewed in depth [U]

polar-games-wine, maxpayne-re, recomp-toolkit PRs 3/7/12, dxwrapper issue
578 and wine-mirror ddraw were used only as behavioural references
(DirectDraw v1 `SetDisplayMode` arity, `DDSURFACEDESC` size 108). A
conflict-level diff of `liberty` against patches 0003-0017 was not done.

## Independently upstreamable patches

Each is self-contained with a Wine-diffed regression test: 0018 (loader
imports), 0019 (COM activation), 0020 (type libraries), 0021 (DirectDraw
v1), 0022-0027 (sync, input, watchdog, dsound, critical sections), 0028
(`HLE_ALIAS`), 0029-0033 (msvcrt breadth), 0034 (three small handlers).
Ordering dependencies: 0029-0033 need 0028; 0033 needs `recomp_ucrt`.
