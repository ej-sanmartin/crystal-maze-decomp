# Analysis log: x86recomp evaluation, sprints 1 to 3 (failed or abandoned approaches)

Part of the chronological log (index: `docs/ANALYSIS_LOG.md`).
Tags: **[C]** confirmed, **[P]** probable, **[U]** unknown.


## Recompilation evaluation (x86recomp), failed or abandoned approaches

- **Wine reference for MMX/x87.** Rosetta 2 does not alias MMX onto x87
  and gives non-architectural x87 transcendental bits; those records are
  declared in `tools/recomp/known_divergences.json`, not "fixed".
- **Offscreen 3DDEVICE target.** Draws silently went to the window back
  buffer (`Lock` read zeros). Sprint 1 made it an explicit error; sprint 2
  backs `OFFSCREENPLAIN|3DDEVICE` with a GPU render-target texture
  (patch 0008). Memory-only surfaces still fail by design (0005).
- **Hardware faults on arm64.** Hoisting the `try` or `-fno-inline` was
  not enough: clang infers `nounwind` for call-free functions even at -O0.
  Fix: noinline accessors with a never-taken may-unwind call.
- **`case_resume` fixture.** `&&recovered` was folded to 1 and hung under
  Wine; fixed with an opaque global plus `goto *f.resume`.
- **Host arguments.** `<exe> [game_dir [args]]`: passing a group name first
  made it the game directory. `cmr_recomp.py` now supplies the directory.
- **Not built:** recomp-toolkit, Recomp-Framework, SR, remill (inspected
  only: game-specific or library-only, see `docs/RECOMP_EVALUATION.md` §1).

## Recompilation sprint 2 (census, runtime fixes), failed or abandoned

- **HLE status from source.** `hle_registry.py` first read 300 chars before
  each macro for a "stub" comment, so one comment tagged its neighbours
  (found by a unit test). Now only the contiguous `//` block directly above
  counts. The status is still a heuristic. Census graph edges used
  lower-case names (duplicate Mermaid nodes); fixed with a display-name map.
- **Unbound texture stage.** Returning white for an absent texture would be
  wrong for stages that do not read TEXTURE. Adopted wined3d's rule (a
  stage reading TEXTURE with none bound becomes `SELECTARG1(CURRENT)`),
  opt-in for the ddraw device so D3D9 is unchanged. Real D3D7 behaviour [U].
- **ExceptionAddress.** KERNELBASE's address for `RaiseException` is not
  meaningful in an HLE; the function's own thunk (non-image) reproduces what
  handlers observe. Fault EIP is tracked only with `--track-eip` (one store
  per memory instruction; 0 inside x87 runs). Rejected: always-on tracking,
  host-PC to guest-EIP maps, tracking only SEH functions (wrong for callees).
- **`#DE` resume.** Retry needs the locals reloaded after the handler edits
  CONTEXT: `LIFT_RELOAD` plus a per-instruction retry label. A jump to an
  arbitrary EIP is unsupported (BadJump).
- **Wine for the MMX tag word.** Rosetta reports FFFF; `mmx_tag_all_written`
  pins the architectural 0xAAAA via `expect` instead.
- **Windows validation** is tooling only; no run was possible here.

### Sprint 3 failed approaches

- Wine `CT_ByReferenceOnly` test (hier4): Wine matches by-ref-only types,
  so the check was removed and replaced by a handler-order record.
- `ctl_initial` differed after the mmx group (`fninit`), not a runtime bug;
  fixtures now `fldcw` first. Clip lists must be banded like GDI regions.
