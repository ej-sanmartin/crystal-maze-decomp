# File formats

Method: signatures and headers from raw bytes, entropy measurement, corpus
survey (`tools/analysis/survey_resources.py`), and cross-references from the
loader code in `webdriver.dll`. **No payload of any proprietary container was
decoded, decrypted or extracted**, and no asset is stored in this repository.
Tags: **[C]**, **[P]**, **[U]** as in ARCHITECTURE.md.

## Inventory by extension (`media/`, 395 files)

| Ext | Count | Real container | Notes |
|---|---:|---|---|
| `.wsad` | 99 | `WLD3.cab` (54) / `WLD3.tmp` (45) | Actor/scene/object descriptions (small ones 657-1,009 bytes are likely entity definitions) [P] |
| `.wsgo` | 61 | `WLD3.cab` | geometry objects; name matches `geGeometryRes` in `actorobject.dll` [P] |
| `.wsbm` | 54 | `WLD3.cab` | bitmaps/material textures; `wdengine.dll` string `.wsbm`, `BitmapRes` [P] |
| `.wsmo` | 10 | `WLD3.cab` | motions/animations (`idle`, `walk`, `sleep`, `wake`); `geMotionRes` [P] |
| `.wpg` | 53 | `WLD3.png` | image wrapper (UI, particles, font atlas, `_a` = alpha companion) [P] |
| `.wjp` | 17 | `WLD3.jpg` | image wrapper (grounds, title screen, backgrounds) [P] |
| `.pxexp` | 49 | `WLD3.txt` (+ extra header line) | per-level scene exports (`m1`..`m10`, `e*`, `r*`, `t*`, bosses) [P] |
| `.pak` | 3 | `WLD3.tmp` | per-character motion packs (`r_`, `t_`, `y_motions.pak`) [P] |
| `.wtxt` | 1 | `WLD3.txt` | `media/levels.wtxt` level list [P] |
| `.ogg` | 7 | Ogg Vorbis (`OggS`) | standard; music, entropy 7.92-7.97 (already compressed) [C] |
| `.wav` | 40 | RIFF/WAVE | standard PCM-ish; entropy 3.4-7.2 [C] |
| `.png` | 18 | PNG | standard (UI/loading screens) [C] |
| `.dat` | 1 | none | `media/font/font.dat`, see below [P] |

All 347 files with the extensions `.wsad`/`.wsgo`/`.wsbm`/`.wsmo`/`.wpg`/`.wjp`/
`.pxexp`/`.pak`/`.wtxt` matched the `WLD3` text-header grammar and all contain
the `.BODY` marker [C] (`tools/analysis/survey_resources.py`).

## `WLD3.<kind>` proprietary container ("WildTangent 3D 300")

Header (plain text, all observed files):

```
"WLD3." <kind> " WildTangent 3D 300 Compressed and Patented" CR LF
"Converted by XtoWT: " <ctime-style date> LF CR LF
[ optional extra line, e.g. "Design Studio Encryptor" ] CR LF
".START" LF
<binary section ...> ".BODY" <binary payload ...>
```

* Magic is the ASCII tag `WLD3.` followed by a kind of 3 letters
  (`png`, `jpg`, `cab`, `tmp`, `txt`) [C]. The kind is the *logical* payload
  type (image/png, image/jpeg, ...), not necessarily what the bytes are.
* Line endings are mixed on purpose (`CR LF`, then `LF CR LF`); a parser must
  not normalize them [C].
* Binary data begins right after `.START\n`: at offset 109 for the common form
  (298 files) and 132 for the `Design Studio Encryptor` variant (the 49
  `.pxexp` files; `.wtxt` uses the common form). The `.BODY` marker sits
  79..191 bytes after the start of the binary section (varies per file) [C].
* The reader is `webdriver.dll` `0x6702d3ec` (class method, `thiscall`, `Reader.cpp`):
  1. reads 4 bytes and `strncmp`s them with `"WLD3"` (string at `0x670756dc`),
  2. reads a header line, `strchr`s spaces: token 1 is stored as the kind
     (`this+0x17dc`, clipped to 30 chars), token after the second space is
     parsed with `atol` into `this+0x1564` (this is the "300"),
  3. loops reading lines until `strncmp(line, ".START", 6) == 0`,
  4. from there, reads bytes one at a time through a helper (`0x6702de1a`)
     that appears to transform them (it is called once per byte and its result
     is combined with running offsets): the first value yields a record count,
     followed by length-prefixed strings, then a time-window validity check
     against `time()` (error code `-7`). [P: control flow is clear from the
     decompiler, but the helper was intentionally **not** reverse engineered.]
* Body: entropy 6.7-8.0 across all kinds (lowest for `.wpg`). The first 100 or so bytes after
  `.START` contain readable fragments (`(c) Copyright 2002, WildTangent, Inc`)
  interleaved with other bytes, and some repeated 8-byte groups, which
  indicates the section is **obfuscated/encoded, not merely compressed** [P].
* The word "Compressed" in the banner and the engine's zlib/JPEG/PNG support
  suggest the inner payload is compressed and, for `kind` png/jpg, wraps a
  standard image [P]. Not verified (and not attempted).
* Endianness: any multi-byte integers seen after `.START` in plaintext
  regions are little-endian (x86) [P]. Alignment/padding: none visible in the
  text header; binary layout unknown [U].

The tooling is header-only: `tools/binary_inspection/containers.py`
(`inspect_tagged_container`) reports kind, banner, tool line, extra line,
`.START` offset, `.BODY` offset. It is validated with synthetic fixtures in
`tests/` and against the whole local corpus with
`tools/analysis/survey_resources.py`.

## `media/font/font.dat` (812 bytes) [P, validated on one sample]

Plain little-endian `uint32` table:

* 4-word header: `40, 50, 50, 32` (meaning not proven; `50` equals the row
  pitch of the atlas below, `32` equals ASCII space).
* then 49 records of 4 words `(x, y, width, charcode)`, e.g.
  `(0,0,17,'!')`, `(17,0,12,'#')`, `(29,0,24,'$')`... `x` accumulates previous
  widths within a row, `y` advances by 50 per row, so the table indexes a
  glyph atlas (`media/font/font.wpg`, plus `font_a.wpg` as alpha) [C that the
  numeric pattern holds for all 49 records; P that it is a glyph atlas map].
* 203 words total: 4 + 49*4 = 200, leaving 3 trailing words that do not form a
  record [U].
* No compression, no alignment padding. Parsed by `parse_glyph_table`.

The font file is read by `0x404080` via the engine (`.//media//font//font.dat`
at `0x4635c4`) [P].

## `settings` (user state written by `Maze.exe`)

Written at `0x4049c0`, read at `0x404a90` with the CRT (`fwrite`/`fread` of
single fields, no struct dump, no padding, native little-endian) [C]:

```
u8 flag_a; u8 flag_b; u8 flag_c; u32 value; u8 flag_d;
repeat N times: byte[K] record_bytes; u32 record_value;
```

`N` and `K` are object fields (`+0x28`, `+0x2c`), not stored in the file;
presumably a fixed table of name/score pairs [P]. The shipped file is empty
(0 bytes). Flags map to Fullscreen/Music/Sound options by UI context [P].

## Other files

* `Maze.wtgc` (3,214 bytes, no magic, entropy 7.25) and `WebDriver/wdcaps.ded`
  (3,564 bytes, entropy 3.56, ints plus short strings) are not analyzed; the
  first is part of the protection/licensing layer and is out of scope [U].
* `GDF.dll`: resource-only PE with `__GDF_XML` and `__GDF_THUMBNAIL`
  resources (Windows Game Explorer definition). Standard Microsoft format
  [C].
* Front-end web files (`*.html`, `help/`, `local_assets/`, `LocalHTML/`) and
  `.gif` (128) are standard web assets for the launcher UI [C].

## Cross-cutting conventions observed

* Text: ASCII/Latin-1 paths with mixed case and mixed `/` `//` `\` separators.
* Integers on disk: little-endian 32-bit; no 64-bit values seen.
* Versioning: banner "300"; engine-level `geResourceMgr::setVersion /
  versionIsAtLeast`; per-resource `TryReadData_Version7/8/9` in
  `MaterialRes` and `geReflectance` (`wdengine.dll`) show explicit version
  branching in resource readers [C].
* Resource-class registration by *name* (`ClassName@...`,
  `geResourceFactory_RegisterClass`) rather than numeric ids [C].
