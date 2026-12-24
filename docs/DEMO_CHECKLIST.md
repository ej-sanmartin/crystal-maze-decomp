# Private demonstration checklist

For showing the native build to the rights holder, on your own Mac. Do not
send the app, its files or generated code to anyone.

## Before

- [ ] `python3 tools/native/cmr_app.py`, then start it once from Finder.
- [ ] Note the Mac's model and macOS version.
- [ ] Music on, volume audible, other apps closed.
- [ ] Say up front: it is built from a local copy of the game by static
      recompilation plus our compatibility runtime; it is not a source port.
      The copy used came from an abandonware site (`docs/PROVENANCE.md`).

## Show

| Point | How |
| --- | --- |
| Native launch | double-click `Crystal Maze.app` |
| Apple Silicon, no Wine or Rosetta | Activity Monitor: Kind "Apple"; no wine processes |
| Original menu | wait for the title; hover the items |
| Audio | menu music, click sounds; Options: Music off and on |
| Gameplay | Play, level 1, Space after the fly-over, arrows, P |
| More than one level | five levels completed in private play |
| Display scaling | F or Esc, then Options: Fullscreen on again |
| Saves | quit from the menu, reopen, settings kept |
| Clean shutdown | Quit from the menu |

## Say what does not work yet

- Online high scores (shows "Not Available").
- Windows and Linux builds do not exist.
- Levels after the fifth, and high-score name entry, are not verified.
- See `docs/OPEN_QUESTIONS.md`.

## Screenshots

Window-only captures for private review are under `local/s7_menu/` and
`local/review/`. Keep them out of git.
