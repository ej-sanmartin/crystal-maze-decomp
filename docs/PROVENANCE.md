# Provenance

What the local copy of *Crystal Maze* and this repository say about origin,
ownership notices and licenses. Collected 2026-12-24 by static reads of
`local/`, the tracked files and Git metadata. Nothing was executed from the
game, decoded or unpacked beyond the existing UPX-unpacked `Maze.exe`.

This is a record of facts, not a legal conclusion. **[C]** confirmed,
**[P]** probable, **[U]** unknown.

## Open points

- The GitHub repository is **public** and tracks a game screenshot. [C]
- The archive was downloaded from an abandonware site and carries a
  third-party installer's files. It is not a copy obtained from the
  publisher. [C] Whether its files are unmodified is unknown. [U]
- No EULA or license text for the game is in the install; it is only linked
  on a remote server. [C]
- The game names WildTangent "and/or its licensors or suppliers", and embeds
  other parties' code. See [Ownership](#ownership-compared-with-assumption).

## Source of the local copy

| Fact | Value |
| --- | --- |
| Archive | `Crystal-Maze_Win_EN_Pre-installed.zip` (gitignored) |
| SHA-256 | `34a2b60f5cfdadbc111b413bebe7305a52a57bf8937f64e426f721f41c8857f4` |
| Download page (macOS "where from") | <https://www.myabandonware.com/game/crystal-maze-11qo> |

- `unins000.exe` and `unins000.dat` (dated 2018-09-21) are from Inno Setup
  5.5.5 and record a user profile path of whoever built that install. [C]
  WildTangent's own `Uninstall.exe` is an NSIS program. So the Inno Setup
  layer was probably added by a repackager. [P]
- Some ZIP entries are dated 2019 to 2024, including `Maze.exe` (2023-03-20)
  and `Uninstall.exe` (2023-11-14). [C] No reference hashes from the
  publisher exist here to check integrity. [U]
- `Uninstall.exe` has a certificate table pointer past the end of the file,
  so its signature cannot be read. [C] The cause is unknown. [U]

## Copyright notices in the game

| Where | Notice |
| --- | --- |
| `help/*.htm` (7 pages) | "©2006 WildTangent, Inc. All Rights Reserved." |
| `WebDriver/webdriver.dll` | "Copyright (C) WildTangent Inc. 1999-2001" |
| `Uninstall.exe` | "(C) 2006 WildTangent, Inc." |
| `wtap.dll` | "WildTangent, Inc. All rights reserved." |
| 71 asset files (`.wpg`, `.wjp`, `.wtxt`) | "(c) Copyright 2002, WildTangent, Inc" |
| 49 asset files (`.pxexp`) | "(c) Copyright 2003, WildTangent, Inc" |
| 54 asset files (`.wsad`, `.wsgo`, `.pak`, `.wsbm`) | "Copyright 2000 WildTangent, Inc.  All rights reserved" |

All [C]. Asset notices are plain text already visible in the files.

- All 347 `WLD3` asset headers read "WildTangent 3D 300 Compressed and
  Patented" and "Converted by XtoWT", dated 2003-01-07 to 2004-03-27. No
  patent number was found. [C] The 49 `.pxexp` headers also carry "Design
  Studio Encryptor". [C]
- The logo images carry a ™ mark beside "Crystal Maze". [C]
- `Maze.exe` has **no** version resource, company name, copyright string or
  signature. [C]

## Credits and publisher

From `help/credits.htm` [C]:

| Role | Name |
| --- | --- |
| VP of Content | David Schwartz |
| Senior Producer | Jay Minn |
| Programmer | Pete Siamidis |
| Artists | Jeremy Cottle, Kevin Green |
| Game Designers | Max Clendenning, Isaac Barry |
| Lead Testers | Keith Souhrada |
| QA Manager | Bill Beach |
| Test Engineers | Graham Bartlett, David Flagg, Kris Hall, Jake Herman, Joe Melin, Mark Spangler |

No outside studio is named. [C]

The Windows Games Explorer definition in `GDF.dll` gives [C]:

- Developer: WildTangent. Publisher: WildGames (`www.wildgames.com`).
- Version 1.0.1.16233; executable `Maze-WT.exe` (the file here is
  `Maze.exe`).

`Uninstall.exe` adds "Distributed by WildGames". [C] WildGames is probably a
WildTangent brand: `GDF.dll` is signed by WildTangent and the help pages use
`support.wildgames.com`. [P]

## License and EULA text

- No EULA, license or readme file is in the archive. [C]
- The HTML screens link to `eula.aspx` and `termsofuse.aspx` under
  `rdr.wildtangent.com/wire/`. They were not fetched. [C]
- Text inside the compressed installers was not read. [U]
- The only license-like text found is a "NOTICE" block on the help pages.
  In summary, it: restricts decompiling, reverse engineering and disassembly
  except as applicable law authorizes; says title and intellectual property,
  including patent rights, remain with WildTangent and/or its licensors or
  suppliers; prohibits modification and derivative works; and prohibits
  renting, leasing or receiving compensation for the game. [C]
- The help pages link to privacy and terms-of-service pages on
  `wildtangent.com`. [C]

## Third-party code in the game

| Component | Where | Notice found | Tag |
| --- | --- | --- | --- |
| Genesis3D-lineage engine (`Genesis20` source paths) | `wdengine.dll`, drivers | No Genesis3D license file | P |
| Eclipse Entertainment drivers, v200.4 | `wdengine.dll`, `dx5drv.dll`, `dx7drv.dll` | "Copyright 1998-1999" (software), "1999" (D3D), Eclipse Entertainment | C |
| zlib inflate 1.1.3 | `wdengine.dll` | "Copyright 1995-1998 Mark Adler" | C |
| libjpeg | `wdengine.dll` (`JPEGMEM` string) | None | P |
| Ogg Vorbis (libogg, libvorbis) | `Maze.exe`, by source paths | None | C |
| FMOD-3.x-lineage audio (`wdr_snd` 3.60, `FSOUND` names) | `Maze.exe` | None (no Firelight notice) | P |
| Dinkumware C++ library | `SaveFileDLL.dll`, `wtap.dll` | "Copyright (c) 1992-2001 by P.J. Plauger" | C |
| Microsoft C/C++ runtimes 7.1 | `msvcr71.dll`, `msvcp71.dll` | "© Microsoft Corporation" | C |
| Nullsoft Install System | `Uninstall.exe`, `WTWebDriverInstall.exe` | Manifest and marker | C |
| Inno Setup 5.5.5 (repack) | `unins000.exe` | Jordan Russell, Martijn Laan | C |

The public Genesis3D tree used for comparison is under the Genesis3D Public
License 1.01, which names Eclipse Entertainment, L.L.C.; its README credits
WildTangent with that release. [C] Which terms covered the game's binaries is
unknown. See `docs/GENESIS3D_COMPARISON.md`.

## Executable metadata

A dash means the file does not state the value.

| File | Company | Product | Version | Copyright |
| --- | --- | --- | --- | --- |
| `Maze.exe` | - | - | - | - |
| `GDF.dll` | - | - | - | - |
| `SaveFileDLL.dll` | - | - | - | - |
| `wtap.dll` | WildTangent, Inc. | Wild Games | 2.2.0.95 | WildTangent, Inc. |
| `Uninstall.exe` | WildTangent | Crystal Maze | 1.0.0.55 (file 1.3.0.11) | (C) 2006 WildTangent, Inc. |
| `WTWebDriverInstall.exe` | - | - | - | - |
| `unins000.exe` | - | Setup/Uninstall | 51.52.0.0 | - |
| `webdriver.dll` | WildTangent | WebDriver Module | 3.3.1.3 | WildTangent Inc. 1999-2001 |
| `wdengine.dll` | - | - | - | - |
| `actorobject.dll`, `ObjectBundle.dll`, `Sound.dll` | - | - | - | - |
| `dx5drv.dll`, `dx7drv.dll` | - | - | - | - |
| `msvcp71.dll`, `msvcr71.dll` | Microsoft | Visual Studio .NET | 7.10.x | © Microsoft |

- PE link dates: `Maze.exe` 2004-02-14; engine DLLs 2006-06 and 2006-07;
  `wtap.dll` 2010-03-03. [C] Link dates can be altered. [U]
- `GDF.dll` and `WTWebDriverInstall.exe` contain WildTangent code-signing
  certificates (Redmond, Washington, issued by Thawte). Signatures were not
  verified. [C]
- `Uninstall.exe` metadata uses the internal name `WT016233`. [C]

## Ownership compared with assumption

The working assumption is that the game is WildTangent's.

| Evidence | Consistent or not |
| --- | --- |
| Credits, help notices, asset headers, signer | Name WildTangent. [C] |
| "and/or its licensors or suppliers" | Does not claim sole ownership of everything. [C] |
| Publisher "WildGames" | Differs from the developer name. [C] |
| `Maze.exe` | States no owner at all. [C] |
| Engine drivers | Carry Eclipse Entertainment copyright. [C] |
| Ogg Vorbis, FMOD-lineage, zlib, Dinkumware, Microsoft | Other rights holders' code. [C]/[P] as above |
| Release year "2003" | No release date is stated. Notices run 1998 to 2006. [C] |

No notice naming a different owner of the game itself was found. [C] Current
ownership (mergers, asset sales, the 2006 text versus today) was not
researched. [U]

## This project's third-party dependencies

| Dependency | Use | License |
| --- | --- | --- |
| [x86recomp](https://github.com/Awis13/x86recomp) `1c90fe3a` | lifter and runtime, with our patches | MIT, © 2026 JT |
| Zydis 4.1.1 | fetched by x86recomp | MIT |
| Berkeley SoftFloat 3 | fetched by x86recomp | BSD-3-Clause |
| CORE-MATH | fetched by x86recomp | MIT |
| LLVM 22 | demangler and toolchain | Apache-2.0 with LLVM exception |
| SDL3 3.4.18 (Homebrew) | runtime and viewer | Zlib |
| FFmpeg 9.0.2 (Homebrew) | runtime audio and video | **GPL-3.0-or-later** build |
| glslang, SPIRV-Cross, SPIRV-Tools | shader translation | Homebrew lists BSD, MIT, Apache-2.0; glslang also GPL-3.0-or-later |
| Wine (WineCX 24.0.7, Sikarugir) | launcher; source of two DLLs | upstream LGPL-2.1-or-later [P] |
| bgfx, bx, bimg | viewer | BSD-2-Clause |
| bgfx.cmake | viewer build | CC0 |
| GLM, Dear ImGui | viewer | MIT (GLM also "Happy Bunny") |
| Ghidra, UPX | analysis | Apache-2.0, GPL-2.0-or-later |
| Unicorn, Capstone | analysis | package metadata: BSD (Unicorn's engine is GPL-2.0 [P]) |
| ziglang, RetDec, OpenSSL 1.1.1w | analysis and builds | MIT; MIT [P]; OpenSSL/SSLeay |

- FFmpeg is configured with `--enable-gpl --enable-version3
  --enable-libx264 --enable-libx265`. [C] x86recomp's CMake comment calls
  FFmpeg LGPL, which does not match this build. [C]
- `librecomp_audio` links FFmpeg, and both the game diagnostic and
  `CMRNative.app` use it. The app bundle copies in the FFmpeg closure,
  including x264 and x265, and notes it is not for redistribution. [C]
- `atl.dll` and `msvcp60.dll` are **not compiled from source here**. They are
  byte-identical copies of the prebuilt DLLs in the pinned Wine engine
  (`cmr_game.py stage`), then lifted and recompiled into the local
  diagnostic. [C] No license file was found within four levels of the engine
  bundle. [C]
- Downloaded and built dependencies stay under `local/`. The patches in
  `tools/recomp/patches/` are tracked with x86recomp's MIT `LICENSE`. [C]
- The repository itself has no license file. [C]

## Repository exposure

| Fact | Value (2026-12-24) |
| --- | --- |
| Remote | `https://github.com/ej-sanmartin/crystal-maze-decomp.git` |
| Visibility | **PUBLIC** (`isPrivate: false`), 0 forks, 1 star |
| Description | "Cross-platform C++20 decompilation of Crystal Maze (2003) for modern Windows and Apple Silicon macOS." |
| Remote `main` | `e2d639c` (checked with `git ls-remote`) |
| Local `HEAD` | ahead of the remote; the later commits are not pushed |

### Game material in tracked files

- `images/crystal-maze.jpg`: an 800x600 in-game screenshot showing game art,
  added in `8b7ae25` (2026-12-18), pushed, and shown in `README.md` with a
  "© WildTangent, Inc." credit. [C] Who captured it is unknown. [U]
- `docs/` holds analysis derived from the binaries: addresses, symbol and
  file names, source paths, short quoted strings, header samples, file
  hashes, and a prose reconstruction of the game's state machine from
  decompiler output (`docs/ARCHITECTURE.md`). [C]
- `docs/PROVENANCE.md` (this file), once committed, adds the credit list,
  short notices and the download source.

Not found in tracked files or history: original game binaries or data files,
or blocks of decompiler output. [C] The only other binary is
`experiments/recomp_interop/isrv.tlb`, the project's own test fixture. [C]

Method and limits: searched for decompiler identifiers, listed non-text and
deleted files, and matched ASCII strings of 24 or more characters from the
executables and HTML/JS against tracked text (one hit, the zlib notice).
Shorter or paraphrased material would not be caught. [C]
