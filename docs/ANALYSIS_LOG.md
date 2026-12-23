# Analysis log (index)

Chronological record of what was done, what worked, and what failed,
split by period so no file passes 300 lines. Confidence tags: **[C]**
confirmed, **[P]** probable, **[U]** unknown. Failed approaches are
recorded in the part for the period in which they happened.

| Part | Period | Content |
|---|---|---|
| `analysis_log/01_static_analysis.md` | Session 1 | Inventory, Ghidra pipeline, architecture, formats, original-code experiments (static only) |
| `analysis_log/02_wine_launch.md` | Dec 2026 | macOS Wine launch attempts and the black-window root cause |
| `analysis_log/03_native_feasibility.md` | 18 Dec 2026 | Native-execution feasibility, interoperability experiments |
| `analysis_log/04_recomp_sprints.md` | Sprints 1-3 | x86recomp evaluation, census, runtime fixes, native app |
| `analysis_log/05_sprint4.md` | Sprint 4 | Upstream review, import diagnostics, COM, DirectDraw v1, input, CRT |
| `analysis_log/06_sprint5.md` | Sprint 5 | Clean checkout, first native run of the game, startup diagnostics, msvcp60 |

New entries go to the newest part; start a new part at 250 lines.
