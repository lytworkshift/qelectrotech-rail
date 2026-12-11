# Track wires and curved corners: tests for a real computer

This is a prompt for a person or a testing agent with a desktop computer.
The automatic tests already run on Linux under Xvfb (see "Already covered").
What is left needs a real screen, a mouse, other systems or other programs.
Use only the example projects in `examples/` or projects you draw yourself.
Never use a customer's or an employer's drawing, and never add one to the
repository.

## The prompt

You are testing a QElectroTech branch that adds:

1. **Track wires.** In a wire's properties, *Routing: Track (free angle)*
   draws the wire straight between its terminals at any angle. Selecting
   a track shows a handle in the middle of each straight part; dragging it
   makes a bend; dragging a bend back into line removes it. Bends follow
   the terminal they are nearer to when a symbol moves.
2. **Curved corners.** *Corner curves* gives every corner of a wire (track
   or square) a curve of that radius. Selecting the wire shows a pink
   handle inside each corner; dragging it changes the radius.
3. **A "Track style" button** in the wire properties: it sets track
   routing, a 40 px curve and a 2 px line in one go.
4. **Terminal angles.** In the symbol editor, a terminal can point at any
   angle in degrees, for example 30 for the leg of a turnout.
5. **Hops on slanted parts.** With *Conductor crossings* set to a hop
   (project properties), a slanted part of a track hops where it crosses another
   wire. The part nearer the hop direction hops.
6. **DXF export** writes curved corners as curves.
7. **Reset conductors** (right-click on a selected wire) removes the bends
   of a track.
8. **Scripting:** `qet.conductorTrackBends(folio, uuid)` lists the bends,
   and `qet.conductorPropertyByUuid(folio, uuid, 'routing')` and
   `'corner_radius'` read the shape.

### Build

```sh
git clone https://github.com/lytworkshift/qelectrotech-rail
cd qelectrotech-rail
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPACKAGE_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure \
  -R "trackwire|wirehops|terminalangle|conductormultiedit|databasewriter|dxf"
```

Add `-DBUILD_WITH_KF=OFF` if KDE Frameworks are not installed. On Linux
without a screen, put `xvfb-run -a` in front of `ctest`. Use Qt 6.5 or
newer; Ubuntu's Qt 6.4 does not build this project.

Then run [qet-verify](https://github.com/ispyisail/qet-verify) and paste its
receipt in your report:

```sh
../qet-verify/verify.sh --qet-dir . --binary build/qelectrotech
```

### Test by hand

For each step, write PASS or FAIL. For a FAIL, give the steps, what you
expected, what happened, and a screenshot.

**Old projects look the same**

1. Open three example projects in this build and in the official
   QElectroTech release of the same date. Compare a few folios side by side.
   Nothing may differ.
2. Save one example project in this build and open it in the official
   release. It must open with no warning and look the same.

**Track wires**

3. Draw two symbols and a wire between them. Open its properties and
   choose *Track (free angle)*. The wire must become one straight slanted
   line.
4. Select it. Drag the middle handle to make a bend. Press Ctrl+Z: the
   bend goes. Press Ctrl+Y: it comes back.
5. Make two bends. Move each symbol: each bend follows the nearer symbol.
6. Drag a bend onto the straight line between its neighbours. The bend
   must go.
7. Right-click the wire and choose *Reset conductors*: the bends go.
   Ctrl+Z brings them back.
8. Repeat steps 4 to 6 at zoom 25 %, 100 % and 400 %. The handles must be
   easy to grab at each zoom, and must not sit on top of each other.

**Curved corners**

9. On a square wire with two corners, set *Corner curves* to 20. Select
   it and drag a pink handle. The curve must grow when dragged into the
   corner and shrink when dragged out. One Ctrl+Z undoes one drag.
10. Try a sharp bend on a track (less than 30 degrees). The pink handle
    must stay clear of the bend handle and the curve must not jump.
11. Click *Track style* in the properties of a square wire. All three
    fields change together; one Ctrl+Z undoes all three.
12. In *Settings > Configure QElectroTech > New project*, set the default
    wire to the track style. A new wire drawn in a new project is a track.

**Terminal angles**

13. In the symbol editor, select a terminal and set its angle to 30.
    Save the symbol and place it. A wire on that terminal leaves at 30
    degrees.
14. Rotate the placed symbol with Space. The terminal keeps its angle
    relative to the symbol. Ctrl+Z in the symbol editor undoes the angle
    change in one step.

**Hops**

15. In the project properties, set *Conductor crossings* to *Hop on
    horizontal conductors*.
    Draw a track crossing a vertical wire. The track hops, with the arc
    above it. Switch to vertical hops: now the vertical wire hops.
16. Draw two tracks crossing in an X. Exactly one of them hops.

**Export and print**

17. Export a folio with tracks and curves to PDF, SVG and PNG. Each looks
    like the folio on screen.
18. Export the same folio to DXF and open it in a CAD program (LibreCAD,
    QCAD, AutoCAD or DraftSight). The curves must be smooth, the wires on
    layer `QET_WIRES`, and nothing may be missing.
19. Print a folio to a real printer or to a PDF printer. Tracks and curves
    must print.

**Saving**

20. Save a project with tracks, bends and curves as `.qet`, close it and
    open it again. Everything must be where it was.
21. Save the same project as `.qetdb` (*File > Save as*, file type
    *QElectroTech project (\*.qetdb)*), close it and open it. Everything
    must be where it was.

**Other systems**

22. Build and run steps 3 to 11 on Windows (MSVC, RelWithDebInfo) and on
    macOS. Report any build error with the full message.
23. On a high-density screen (scaling 150 % or 200 %), repeat step 8.

### Fixing what fails

- Fix only what a FAIL shows. Keep each fix to one commit, with a message
  that starts with a verb and says why.
- Follow `AGENTS.md`: tabs, 80 columns, every visible string in `tr()` in
  English, every user action through the undo stack.
- Add a test in `tests/qttest` for each fix where you can.
- Run the build, the tests above and qet-verify again before you push.
- Push to a new branch and open a pull request into `master` of
  `lytworkshift/qelectrotech-rail`. Do not merge it yourself.

## Already covered

These run on Linux under Xvfb with Qt 6.10:

- the geometry of curves, bends and hops (`tst_trackwires`,
  `tst_wirehops`)
- dragging the handles with mouse events and the undo steps
  (`tst_trackwirehandles`)
- reset, the Track style button, terminal angles and their undo steps
  (`tst_trackwirehandles`, `tst_terminalangle`, `tst_terminalangleeditor`)
- the shape staying with each wire (`tst_conductormultiedit`)
- `.qet` and database round trips, and scripting (`tst_databasewriter`)
- DXF curves (`tst_trackwires`)
- every example project resaved and exported to PDF, unchanged
