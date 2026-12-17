# Track wires and curved corners: tests for a real computer

This is a prompt for a person or a testing agent with a desktop computer.
The automatic tests already run on Linux under Xvfb (see "Already covered").
What is left needs a real screen, a mouse, other systems or other programs.
The tester reports what fails; the developer fixes it.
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
   angle in degrees, for example 30 for the leg of a turnout. A track
   leaves such a terminal along its angle.
5. **Hops and tracks.** With *Conductor crossings* set to a hop (project
   properties), a track never hops. A wire crossing a track hops over it,
   in either mode. Two tracks cross plainly, and no slanted crossing under
   15 degrees hops. Tracks draw no junction dots.
6. **DXF export** writes curved corners as curves.
7. **Reset conductors** (right-click on a selected wire) removes the bends
   of a track.
8. **Scripting:** `qet.conductorTrackBends(folio, uuid)` lists the bends,
   and `qet.conductorPropertyByUuid(folio, uuid, 'routing')` and
   `'corner_radius'` read the shape.

### Second round

The first report found three failures; they are fixed or explained:

- Step 8: the view stops zooming out at the whole folio unless a setting
  allows more. The step now says how.
- Step 13: a track now leaves a terminal with an angle along it. Square
  wires keep leaving in the nearest of the four directions.
- Step 14: an angle being typed is undone in one step, even before the
  box loses focus.
- Step 10: the curve handle now keeps a handle's width of space from the
  bend handle.

Run every step again, but steps 8, 10, 13 and 14 first. Also try to
repeat note 5 of the first report: the first *Reset conductors* once left
a curved L-shaped wire. Write down every step before it, from opening the
project, so it can be reproduced.

### Third round

The second report and the yard rebuild found:

- Tracks hopped over each other and drew loops where turnout legs met.
  Now two tracks never hop, and no slanted crossing under 15 degrees hops.
- A track hopped over a square wire. Now a track never hops; the square
  wire hops over it, in either mode, even on a part that runs across the
  hop direction (it then hops to the side).
- Tracks drew grey junction dots. Now no junction dot is drawn on a track
  or made by one.
- Two angled terminals close together, or a bend close to one, made a
  spike. Now the track runs straight from the terminal when its next
  point is less than two grid steps away.

Run steps 15 and 16 first. A crossing inside a curved corner draws no hop;
that is known and is not a failure.

### Fourth round

The third report and a code review found:

- No hop where a wire crossed a track exactly on one of its points (the
  end of the short part out of a terminal, or the bend of a track). Now
  it hops. A track bending on a wire and coming back on the same side
  is not a crossing.
- Curved corners were written to DXF as many short straight parts. Now
  each is one arc: a vertex with a bulge.
- A wire crossing the curve of a track hopped at the corner the curve
  cuts. Now it hops on the curve.
- A saved track drew square when the project's new wires were tracks
  too. Now it is drawn through its bends.
- A terminal at an angle past south lost its angle when flipped, or
  when a turn was undone. Now it keeps it.
- A curve handle grabbed after a zoom made the curve jump. Now it does
  not.
- A click on a bend handle without a move could make an empty undo
  step. Now it makes none.

### Fifth round

The last two notes of the code review are fixed:

- The bends near a symbol did not turn with it: rotating a turnout bent
  its leg back sharply. Now the bends held from its terminals go round
  with it when it is rotated or mirrored, and back when that is undone.
- A terminal at an angle was taken for a terminal that had moved each
  time a project was opened, as its place is saved with six digits. Now
  it is recognised.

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

Then run it once more with the how-to video check, which has not been run
on this branch. It needs [qet-how-to-video](https://github.com/ispyisail/qet-how-to-video)
cloned next to qet-verify and the programs its README lists:

```sh
../qet-verify/verify.sh --qet-dir . --binary build/qelectrotech \
  --videos ../qet-how-to-video/stories
```

### Test by hand

For each step, write PASS, FAIL or NOT RUN. Report as described in
"Do not fix: report" below.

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
   bend goes. Redo (the Redo button, or Ctrl+Shift+Z on Linux and macOS,
   Ctrl+Y on Windows): it comes back.
5. Make two bends. Move each symbol: each bend follows the nearer symbol.
6. Drag a bend onto the straight line between its neighbours. The bend
   must go.
7. Right-click the wire and choose *Reset conductors*: the bends go.
   Ctrl+Z brings them back.
8. Repeat steps 4 to 6 at the smallest zoom, 100 % and 400 %. The handles
   must be easy to grab at each zoom, and must not sit on top of each
   other. By default the view does not zoom out past the whole folio:
   for a smaller zoom, first tick *Settings > Configure QElectroTech >
   General > Allow unzoom beyond the sheet*.

**Curved corners**

9. On a square wire with two corners, set *Corner curves* to 20. Select
   it and drag a pink handle. The curve must grow when dragged into the
   corner and shrink when dragged out. One Ctrl+Z undoes one drag.
10. Try a sharp bend on a track (less than 30 degrees). The pink handle
    must stay clear of the blue bend handle, with at least a handle's
    width of space between them, and the curve must not jump.
11. Click *Track style* in the properties of a square wire. All three
    fields change together; one Ctrl+Z undoes all three.
12. In *Settings > Configure QElectroTech > New project*, set the default
    wire to the track style. A new wire drawn in a new project is a track.

**Terminal angles**

13. In the symbol editor, select a terminal and set its angle to 30.
    Save the symbol and place it. A **track** wire on that terminal
    leaves it at 30 degrees for one grid step, then runs straight to its
    next bend or terminal. A square wire leaves in the terminal's nearest
    orientation (north, east, south or west), as square wires always do.
14. Rotate the placed symbol with Space. The terminal keeps its angle
    relative to the symbol, and so does the start of the track. In the
    symbol editor, type a new angle and, without leaving the box, press
    the Undo button: the whole angle change is undone in one step. (In
    a box being typed in, Ctrl+Z undoes the typing first, as in every
    other box of the editor.)
    Give the track a bend near the symbol and one near the other end,
    then rotate the symbol and mirror it: the bend near it goes round
    with it, the other stays. Ctrl+Z puts the bend back. Save, close and
    open the project from a terminal window: no line "wire end(s) on a
    terminal that moved since the project was saved" is printed.

**Hops**

15. In the project properties, set *Conductor crossings* to *Hop on
    horizontal conductors*.
    Draw a track crossing a vertical square wire, then one crossing a
    horizontal square wire. Each time the square wire hops and the track
    stays straight. Switch to vertical hops: the same.
16. Draw two tracks crossing in an X, and a turnout whose legs leave at
    about 10 degrees apart. No track hops.

**Export and print**

17. Export a folio with tracks and curves to SVG and PNG (*File >
    Export*), and to PDF (*File > Print*, *Print to File (PDF)*, *Export
    in pdf*). Each looks like the folio on screen.
18. Export the same folio to DXF and open it in a CAD program (LibreCAD,
    QCAD, AutoCAD or DraftSight). The curves must be smooth, the wires on
    layer `QET_WIRES`, and nothing may be missing.
19. Print a folio to a real printer or to a PDF printer. Tracks and curves
    must print.

**Saving**

20. Save a project with tracks, bends and curves as `.qet`, close it and
    open it again. Everything must be where it was.
21. Tick *Settings > Configure QElectroTech > General > Offer saving a
    project as one database file, .qetdb (experimental)*. Then save the
    same project as `.qetdb` (*File > Save as*, file type *QElectroTech
    project (\*.qetdb)*), close it and open it. Everything must be where
    it was.

**Other systems**

22. Build and run steps 3 to 11 on Windows (MSVC, RelWithDebInfo) and on
    macOS. Report any build error with the full message.
23. On a high-density screen (scaling 150 % or 200 %), repeat step 8.

### Do not fix: report

Do not change the code, push or open a pull request. Test and report
only, so the developer can fix what you found. Write one report, in
Markdown, in this order:

1. **Setup.** The operating system and its version, the screen size and
   scaling, the compiler, the Qt version, the commit tested
   (`git rev-parse --short HEAD`), and the CMake options used.
2. **Build and automatic tests.** Every command run, and its result. For a
   build error or a failed test, paste the full message, not a summary.
3. **qet-verify.** The receipt, pasted exactly as the script printed it,
   and the details file of every `FAIL`.
4. **Summary table.** One row per step, 1 to 23: the step number, PASS,
   FAIL or NOT RUN, and a few words. A NOT RUN says why.
5. **One section per FAIL**, with:
   - the step number and a one-line title
   - the exact steps, from opening the program, so someone else can do
     them again
   - what you expected, and what happened instead
   - how often it happens (every time, or 2 in 5 tries)
   - the zoom, and the project or symbol used (an example project, or a
     file you drew and attach)
   - a screenshot, or a short screen recording for a drag
   - any message printed in the terminal or shown in a dialog, in full
   - for a crash, the backtrace if you can get one
   - whether the official QElectroTech release does the same: if it does,
     the problem is not from this branch
   - your guess at the cause, marked as a guess, and the files you think
     are involved
6. **Anything odd** that is not a FAIL: slow, ugly, hard to find or
   confusing. Say why.

Never claim a step passed if you did not do it. A step you could not do
is NOT RUN, with the reason.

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
- DXF curves, as arcs turning the way the wire does (`tst_trackwires`)
- every example project resaved, and exported to PDF and DXF, unchanged
- qet-verify: project files, English text, save check, qetdb round trip
  and qetdb new data all PASS; the how-to video check was not run
