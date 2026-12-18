# Binary inventory

Source archive: `Crystal-Maze_Win_EN_Pre-installed.zip` (repo root, gitignored)
SHA-256 `34a2b60f5cfdadbc111b413bebe7305a52a57bf8937f64e426f721f41c8857f4`,
13,312,862 bytes, 650 entries, no absolute or `..` paths. It was listed with
`unzip -l` before extraction, then extracted to `local/original/` (gitignored).
No binary from it has been executed.

Confidence tags: **[C]** confirmed by direct evidence, **[P]** probable,
**[U]** unknown.

## Layout

The archive holds a pre-installed game directory (plus a duplicate installer
at the archive root):

| Directory | Files | Bytes | Contents |
|---|---:|---:|---|
| (root of `Crystal Maze/`) | 27 | 7.6 MB | executables, DLLs, HTML front-end, icons, `Maze.wtgc` |
| `media/` | 395 | 4.2 MB | game data, mostly proprietary `WLD3.*` containers, plus `.wav`/`.ogg`/`.png` |
| `WebDriver/` | 8 | 1.9 MB | WildTangent WebDriver runtime DLLs |
| `local_assets/`, `LocalHTML/`, `help/` | 178 | 2.2 MB | HTML/JS/CSS/GIF front-end for the web launcher |

Files by extension (608 files after extraction): gif 128, wsad 99, wsgo 61,
wsbm 54, wpg 53, pxexp 49, wav 40, png 18, wjp 17, jpg 17, dll 12, html 12,
wsmo 10, htm 7, ogg 7, js 7, exe 5, pak 3, ico 2, dat 2, and one each of
wtgc, ded, wtxt, css, `settings` (0 bytes).

## Executables and DLLs

All are PE32, Intel 80386, 32-bit. None is 64-bit. [C]

| File | Bytes | Kind | PE timestamp | Linker | SHA-256 |
|---|---:|---|---|---|---|
| `Maze.exe` | 180224 | GUI exe | 2004-02-14 | 6.0 | `9bcdd69cbd42ff883d54a3745bd6a2d0ae84530829494acfd021cad218da1396` |
| `WebDriver/webdriver.dll` | 712704 | COM server DLL | 2006-07-28 | 6.0 | `e439bdfdf03e01162ccd62107d7003e1228df90e8170c2467113674b26276c66` |
| `WebDriver/wdengine.dll` | 720896 | engine DLL | 2006-06-27 | 6.0 | `73f53b00a9802aa335cd0dcd1df1d465416f96e2fdc710a39a078d158a687536` |
| `WebDriver/actorobject.dll` | 98304 | plugin | 2006-06-27 | 6.0 | `e95533594f74caf6100e2a28a4d9d3417f18d0f6b9f848ff847d7428e578f0d2` |
| `WebDriver/ObjectBundle.dll` | 147456 | plugin | 2006-06-27 | 6.0 | `7e5ea7569d85ae6be4f2178c0926d6f8282ede87fec43599b1a319b7e6287525` |
| `WebDriver/Sound.dll` | 98304 | plugin | 2006-06-27 | 6.0 | `a6ab560004031eb30e4126f1ff409349263b00395d4f22523f4982c3dbe254fc` |
| `WebDriver/dx5drv.dll` | 40960 | video driver | 2006-06-27 | 6.0 | `5b3814df38c2dff72f6f51ec6160377f76f667b2ab55145a9698a0db1176e6c6` |
| `WebDriver/dx7drv.dll` | 61440 | video driver | 2006-06-27 | 6.0 | `20b4e7cb435197515c6a078edc9d69f117ec59f2e6d02682c3e0c52f3ce2f159` |
| `SaveFileDLL.dll` | 151552 | helper DLL | 2006-07-11 | 7.10 | `02a21d66f8f761e94e67cf8cd529ca5f7097a6c47bb334fed3bd2fcf4d185195` |
| `wtap.dll` | 325120 | protection wrapper (out of scope) | 2010-03-03 | 7.10 | `93bbe798f3f90dab761ef878076acf338f66166e56e0378406b738838d1df9e0` |
| `GDF.dll` | 169712 | resource-only DLL | 2006-10-11 | 6.0 | `ac3518f6008b3c4eb03d10e6ce00a4f94a20f1f67b4653d1d42a187f45fa47bd` |
| `msvcp71.dll` | 499712 | MS C++ runtime 7.1 | 2003-03-19 | 7.10 | `df96156f6a548fd6fe5672918de5ae4509d3c810a57bffd2a91de45a3ed5b23b` |
| `msvcr71.dll` | 348160 | MS C runtime 7.1 | 2003-02-21 | 7.10 | `8094af5ee310714caebccaeee7769ffb08048503ba478b879edfef5f1a24fefe` |
| `Uninstall.exe` | 138425 | NSIS uninstaller | 2006-02-28 | 7.10 | `3fd0a89d17e34c5a5a15e5a5980eea27bbd8b3e0ec3dd198ae4398c9680b4088` |
| `unins000.exe` | 718497 | Inno Setup uninstaller | n/a (Delphi) | 2.25 | `665569933c6caa6200a5c76569a0190f057368060e046767f64c49108fb3ce75` |
| `WTWebDriverInstall.exe` (x2) | 2478024 | NSIS installer (not analyzed) | 2002-11-12 | 6.0 | `eb2a7917586c75517f4491a62905073a0f3881df755faf96d3d0b31ced031a0f` |

The two `WTWebDriverInstall.exe` copies (archive root and game dir) are
byte-identical (same SHA-256). They are installers and were not opened beyond
header inspection.

Derived local artifact (gitignored): `local/analysis/unpacked/Maze_unpacked.exe`,
475,136 bytes, SHA-256
`0b73833eb4a6e1d859f2252901ea2116ca5bd51ff102cbd172b2c431781ee890`.

## Candidate classification

* **Game executable:** `Maze.exe` [C]. It contains the game strings, level
  and asset paths, UI text and the window title "Crystal Maze".
* **Engine runtime (WildTangent WebDriver):** `webdriver.dll`, `wdengine.dll`,
  `actorobject.dll`, `ObjectBundle.dll`, `Sound.dll`, `dx5drv.dll`,
  `dx7drv.dll` [C by source paths and exports; see ARCHITECTURE.md].
* **Content protection / licensing:** `wtap.dll` (exports `_InitAP`,
  `_InitAP2`; `.aecode` section entropy 8.00; `.aphr` section) and `Maze.wtgc`
  (3,214 bytes, entropy 7.25, no recognizable header). **Out of scope.**
  They are documented only so future agents know to leave them alone.
* **Windows Game Explorer metadata:** `GDF.dll` contains `__GDF_XML` and
  `__GDF_THUMBNAIL` resources and an Authenticode security directory [C].
* **Installers/uninstallers:** `WTWebDriverInstall.exe`, `Uninstall.exe`,
  `unins000.exe` (+ `unins000.dat`). Not game logic.
* **Shipped CRT:** `msvcp71.dll`, `msvcr71.dll`. None of the analyzed
  binaries imports them (see OPEN_QUESTIONS.md).

## Packing and compiler evidence

`Maze.exe` is **UPX-compressed** [C]:

* Sections `UPX0` (raw size 0, virtual 0x6d000, RWX), `UPX1` (entropy 7.92),
  `.rsrc`; entry RVA `0x98860` in `UPX1`.
* Marker `UPX!` at file offset `0x3e0`, version string `1.24`; header bytes
  give format 9 (win32/pe), method 5 (NRV2D, LE32), level 10, filter 0x26,
  u_len 0x96b32, c_len 0x2a856.
* Only 11 DLLs with one import each remain visible (the UPX import stub).
* `upx -t` verified the stream (Adler checksums OK) and `upx -d` produced
  a clean PE on a copy. UPX is a general-purpose compressor, not DRM; the
  original is untouched.

Unpacked `Maze_unpacked.exe`: sections `.text` (VA 0x1000, size 0x5904c,
entropy 6.53), `.rdata`, `.data` (virtual 0x31b2c), `.rsrc`; entry RVA
`0x55cba`; image base `0x400000`; 194 imports from 11 DLLs; no debug
directory/PDB path; no relocations. [C]

Compiler: linker version 6.0 in every WildTangent binary, and the Rich header
of `Maze.exe` (preserved through UPX) lists MSVC tool builds 7291, 7299,
8022, 8034, 8047, 8449, 8798, 8830, 8966. This is consistent with
**Visual C++ 6.0 (some service pack)** [P]; the exact service pack was not
verified. The imports `msvcp60.dll` / `msvcrt.dll` (system VC6-era runtime
DLLs) agree [C].

Other packing evidence:

* `wtap.dll` `.aecode` (RWX, entropy 8.00) indicates an encrypted/packed code
  section [C]; not examined further.
* `GDF.dll` `.rsrc` entropy 7.88 is from embedded PNG/XML-like resources
  (resource-only DLL), not code packing [P].
* The seven WebDriver DLLs, `SaveFileDLL.dll` and the CRT DLLs are not packed
  (normal section names and entropy).

## Non-code files worth knowing

| File | Notes |
|---|---|
| `Maze.wtgc` | 3,214 bytes, no magic, entropy 7.25; protection/licensing blob [P]. Not analyzed. |
| `WebDriver/wdcaps.ded` | 3,564 bytes, entropy 3.56, little-endian ints plus short strings; appears to be a capability/driver table [U]. |
| `media/font/font.dat` | 812 bytes, plain LE u32 glyph table, see FILE_FORMATS.md [P]. |
| `settings` | 0 bytes in the archive. Written by `Maze.exe` at `0x4049c0` [C]. |
| `unins000.dat` | Inno Setup uninstall log. Not analyzed. |

Reproduce: `python3 tools/analysis/inventory.py local/original --json
local/analysis/inventory.json --pe-table`.
