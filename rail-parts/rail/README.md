# Rail parts (generic)

A small QElectroTech element collection for drawing railway yard and track-circuit
study sheets: track pieces, switch hardware and wayside equipment. Everything here
is generic; it describes no real location.

`elements/` in this repository is a git submodule (the official collection), so the
rail parts live here instead. To use them, copy this `rail` folder into your user
collection (Settings > Configure QElectroTech > Paths, or `~/.local/share/qet/elements/`
on Linux, `%APPDATA%\qet\elements\` on Windows), or drag a `.elmt` onto a sheet.

![Preview](rail-parts-preview.png)

| File | Part | Terminals |
|---|---|---|
| `turnout_left.elmt` | Turnout, facing point west (`<`) | A points end, B straight, C diverging leg (30°), P switch points (to the switch machine) |
| `turnout_right.elmt` | Turnout, facing point east (`>`) | same as above, mirrored |
| `diamond_crossing.elmt` | Diamond crossing, 30° | A–B straight track, C–D crossing track |
| `crossover.elmt` | Single crossover (`=`) | A–B upper track, C–D lower track, P1/P2 switch points |
| `wheel_detector.elmt` | Wheel detector box; arrow points toward the protected switch | 1 bottom, 2 west, 3 east (cable) |
| `shove_light.elmt` | Shove light: lamp, stem and bar | 1 (cable) |
| `switch_machine.elmt` | Switch machine, yellow `M` box | P (to the points), 1 (cable) |
| `signal_case.elmt` | Signal / instrument case, 3 bays | 1–3 bottom, 4 top |
| `bungalow.elmt` | Signal bungalow / equipment house | 1 (cable) |
| `area_marker.elmt` | Red dashed area boundary piece with an AREA tag | W, E |
| `track_node.elmt` | Tiny tie point so a track wire can start or end anywhere | W, E, N, S |

Notes
- Track pieces use a 2 px dim-grey line, the same weight to use for track wires.
- Turnout legs leave at about 30°, so their C terminal is off the 10 px grid, and QET
  wires still leave terminals only north, east, south or west. Use mirror (vertical)
  and rotation for the other three hands of each turnout.
- `rail-parts-showcase.qet` places every part on one Letter-landscape sheet; export it
  with `qelectrotech --export-pdf rail-parts-showcase.qet out.pdf`.
- Built for QElectroTech 0.200.1. Elements follow the terms of the QElectroTech elements
  collection (see `ELEMENTS.LICENSE` at the repository root).
