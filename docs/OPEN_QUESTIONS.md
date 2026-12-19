# Open questions

Ordered roughly by value. Tags: **[U]** unknown, **[P]** probable.

## Architecture
1. **[Resolved]** Per-frame entry. DISPID `0x13ec` → `00401a60` →
   `004015e0` → `004046f0` → `0041ac50` → `0040ec20`
   (ARCHITECTURE.md §6). The COM methods called from inside `update`
   are still unnamed (question 2).
2. **COM interface/vtable layout** of the WebDriver control (method names,
   argument types). Calling-convention labels from Ghidra are heuristics.
   Game-range code contains 1,208 `call [reg+disp]` sites
   (`docs/NATIVE_FEASIBILITY.md`). [U]
3. **Scripting.** Level and screen logic may be data driven (`levels.wtxt`,
   `.js` files in `local_assets/`). How much logic is in the exe versus
   script/data is unmeasured. [U]
4. **Role of `SaveFileDLL.dll`, `msvcp71.dll`, `msvcr71.dll`.** Shipped but
   not imported by the analyzed binaries. Possibly used by the launcher or
   the protection layer. [U]
5. **`wdcaps.ded` format.** Not examined beyond its existence. [U]
6. **dx6drv / dx8drv / wtvh.dll** are named in strings but not shipped.
   Which driver is selected at run time, and by what rule? [U]

## File formats
7. **`WLD3.*` payload layout.** Header grammar is known and validated on all
   347 files; the payload is encoded and intentionally not decoded. A purely
   structural study (block sizes, tables, counts) may still be possible
   without decoding content. [U]
8. **`font.dat`:** header `[40, 50, 50, 32]` followed by 49 records of
   `(x, y, width, charcode)`; meaning of the header words and the three
   trailing words is unexplained. [U]
9. **`settings` file layout** was read from the writer/reader pair
   (0x4049c0/0x404a90): field-wise raw fwrite. Field meanings beyond sizes
   are guesses. The shipped file is 0 bytes. [P]
10. **Time-window validity check** (error -7) in the WLD3 reader
    (0x6702d3ec). Purpose unclear; not investigated (it touches the
    protection layer, which is out of scope). [U]

## Out of scope on purpose
- DRM/protection internals (`wtap.dll`, `Maze.wtgc`, `DRM3_Function*`):
  documented as present only; never removed, altered or bypassed.
- Decoding or extracting proprietary assets for redistribution.

## Experiments / tooling
11. **Windows x64 build** of `cmr_core` and `cmr_viewer` is untested (only a
    CMake preset exists).
12. **Viewer visual check.** It ran 240 frames on Metal without errors, but
    the output was not seen. Run it by hand
    (`local/build/viewer/viewer/cmr_viewer`).
13. **Shaders** are loaded from the build directory (absolute path baked in
    via `CMR_SHADER_DIR`). A relocatable build should embed them.
14. **Dependency pinning:** bgfx.cmake pulls its own bx/bimg/bgfx revisions;
    record the resolved commits if a reproducible build is needed.

## Compatibility
15. **[Resolved]** Black game window on macOS: the WebDriver type library
    in `webdriver.dll` was not registered, so the control's events (DISPID
    0x13ec per-frame tick) were not delivered and `update` never ran [C].
    `register` now registers it; playable (user-observed).
20. **Crash during/after the credits (suspected).** Session log ends with
    `Unhandled page fault on read access to 3F8001B4 at address 66258F55`
    in `wdengine.dll` (RVA `0x58F55`), function `MaterialRes::FillDriverLayer`
    (`66258dc2`, name from analysis [P]). The fault address equals
    `0x3F800000 + 0x1b4`, matching the virtual call `(**(obj+0x1b4))()` on
    the object stored at `material+0xcc` (used for "Projection" materials).
    So that object's first dword was `1.0f`: a stale/dangling pointer [P].
    Not known: whether this is the credits (`0x412070`), whether it also
    occurs on Windows (heap reuse differs), or a Wine-only effect. Wine
    then launched `winedbg`, which hung the process. [U]
16. **Why `dlopen("libMoltenVK.dylib")` fails inside Wine** while it works in
    a plain x86_64 process; blocks wined3d's Vulkan renderer. [U]
17. **Role of CLSID `{a62fa99e-922e-4eca-a1d9-b54ef294a3cc}`** created at
    `WM_CREATE` in `CWT_WindowProc` (`6701d193`, via `6701c4a3`). Failure is
    skipped (`CoCreateInstance` result checked), so [P] optional. [U]
18. **`scripts/prodinfo.dat`** is opened by `Maze.exe` (thread 00c8) and does
    not exist in the install; effect of its absence unknown. [U]
19. **Windows x86-64 launch** is untested: only `tools/launch/windows.py`
    (`.reg` text and a direct launch) exists. [U]
20. **Is `settings` (0 bytes in the shipped install) a blocker?** The reader
    at `0x404a90` is tolerant of it so far; not proven. [U]

## Native execution
See `docs/NATIVE_FEASIBILITY.md` for the measured blockers.
21. **Static translation.** No lifter has been run on the unpacked image.
    x87, MMX (audio library), and MSVC EH are present. Whether a given
    tool lowers them is [U].
22. **Genesis3D drop-in.** `webdriver.dll` imports 186 `wdengine.dll`
    symbols, and that DLL exports `WTTimer` / `WTTicker` /
    `geWorld_AddWTPortal`. Not compared to any public Genesis3D header. [U]
23. **Which audio backend and which `dx*drv` the played session used.**
    Sound and rendering worked. waveOut vs DirectSound vs ASIO, and
    `dx5drv` vs `dx7drv`, were not recorded. [U]
