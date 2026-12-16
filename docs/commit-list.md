# Commit list for integration

Short list of the DriftOS changes made on the fork `mtslp/DriftOS`, base commit
`07ffc334` (`Merge the stock pad selection into DriftOS`), for integration into another
repository.

Each line is one pull request on `mtslp/DriftOS` against `main`, with its commits in order
(oldest first). Commits are listed by full SHA, branch and subject; every commit is
self-contained with tests, and the full CI (lint, linux-gcc, linux-clang, headless, ARM
smoke, stick package) passed on `integration/hw-test` (`2bf4b1af`).

## Changes

### 1. LIVE QNT: quantise live pad hits on the transport grid

Branch: `feat/live-quantize` — PR: https://github.com/mtslp/DriftOS/pull/1

- `09bbf29fe1714efe78810318f8b8b8dd7d223ef8` Add LIVE QNT: quantise live pad hits on the transport grid

BPM/QUANTIZE gains a LIVE QNT LED toggle (`seq.liveQuantize`, saved as
`project.liveQuantize`). While the transport runs and the QUANTIZE row is not OFF, live pad
presses wait for the next grid line of the running pattern: a press within 25 ms after a
line takes that line at once, a press already past its line plays now and records on the
line, and a tap lifted before its line sounds nothing. The grid maths Ribbon used for
REPEAT is shared as `engine/seq/PatternGrid`; `engine/seq/LiveQuant` takes the remaining
pad presses before NoteRouter sorts the block.

### 2. USER2 strip mode plays the current XY FX

Branch: `feat/user2-strip-xyfx` — PR: https://github.com/mtslp/DriftOS/pull/2

- `abe768a504233e4774c1cc4b678de6c6a07042ce` Let the USER2 strip mode play the current XY FX

New UTILITY › PADS & STRIP setting, **USER2 XY FX** (off by default), routes the strip's
USER2 mode to the current XY FX instead of the USER2 items: the position moves X and Y along
the strip and a release lets the effect fade, as XY FX's own STRIP does. Another mode or
turning the option off releases the effect.

### 3. SHIFT+PAD as a TRACK MODE option

Branch: `feat/track-mode-shift-pick` — PR: https://github.com/mtslp/DriftOS/pull/3

- `0008487d2884a1ff59c8ea264d4545ff82227457` Add SHIFT+PAD as a TRACK MODE option
- `5bb053a9e23c03425540f88c279e74874f2f5ded` Keep the fast pads silent on SHIFT+pad in TRACK MODE SHIFT+PAD

With TRACK MODE at SHIFT+PAD, SHIFT + pad in TRACK mode selects that pad's track without a
sound and keeps the current screen and pad mode; outside TRACK mode SHIFT + pad still
pauses the track. The fast pad path stays silent on SHIFT + pad in that mode, so the picked
track is not stopped by the engine's SHIFT + pad Choke.

### 4. Recorded take tempo sidecar and loop estimate

Branch: `fix/recorded-tempo` — PR: https://github.com/mtslp/DriftOS/pull/4

- `4bdbaf0f29ebbf92cff04d42289a7c5a28799495` Record the tempo of takes and estimate it from the loop

A recorded take never saved its tempo: a live take is written with a one-beat edit margin on
each side, so TIME STRETCH estimated the whole padded WAV and stretched the loop at the
wrong tempo (a 1-bar 120 BPM take read as 160 BPM). Takes now write the stock
`SampleAdjunctData` `.dat` sidecar with their exact BPM and bars (LIVE SAMPLING at its
tempo, SAMPLING with REC LENGTH, edits carry it on), `FinishedTake` carries the tempo to
the app, and the PLY-031 estimate measures the track's played loop or region when no
sidecar exists.

### 5. PLAYBACK waveform and overview pan, zoom from the visible centre

Branch: `feat/playback-pan` — PR: https://github.com/mtslp/DriftOS/pull/5

- `a23ca5b35945785e4906dafb1dc16c7497460ef8` Pan the PLAYBACK waveform and overview by dragging
- `9140a48c019036bc96b46186ad2f1f3be3030ec7` Cast the overview tap centre to double for the pan clamp
- `fb8421695130d07afde3b59aebcaaf826fcc54d7` Zoom PLAYBACK from the visible centre and jump the overview on touch

Dragging the overview or the waveform pans the zoomed window 1:1 from where it was grabbed,
with the centre kept inside the sample (no dead zone at the ends). A touch on the overview
jumps the window to that point at once; a drag goes on from there. Zooming keeps the centre
of the visible window instead of resetting to the active cursor (START by default).

### 6. REPEAT hits at the pad's live pressure

Branch: `fix/repeat-pressure-velocity` — PR: https://github.com/mtslp/DriftOS/pull/6

- `de2db2d1a59a3e684cbee33925a5ff05ea50aac6` Play REPEAT hits at the pad's live pressure

The ribbon never saw pad pressure from the running engine: only the per-pad plug-in SCALE
path read Pressure events, so REPEAT kept the velocity of the initial hit. Route the
router's Pressure events to the track's repeat voice, so each repeat follows the pressure
as it stands when the track's VELOCITY is on (RIB-003).

### 7. PLAYBACK region encoders snap to the grid

Branch: `fix/grid-snap-scroll` — PR: https://github.com/mtslp/DriftOS/pull/7

- `8ab35245521bf93cc2f78cf8ef5c59324cda1a80` Snap the PLAYBACK region encoders to the grid

With GRID SNAP on, a turn of START, LOOP START or LENGTH moved 441 frames and snapped
straight back to the same grid line, so the knob seemed stuck. A detent now moves the flag
one grid line; LOOP START stays at or after START and END strictly after it, on the drag
path too.

### 8. BROWSE opens on the track's sample folder or the last folder

Branch: `feat/browse-track-folder` — PR: https://github.com/mtslp/DriftOS/pull/8

- `957abb62705bcff17179c808a69bf957a2a5b98e` Open BROWSE on the track's sample folder or the last folder

Entering BROWSE from a sample track now opens the tree down to its current file and focuses
it on every entry (a TEXT search ends); an empty track restores the folder browsed last
instead of the roots.

### 9. SAMPLING/EDIT waveform zoom and pan

Branch: `feat/sampling-edit-zoom` — PR: https://github.com/mtslp/DriftOS/pull/9

- `99f51cbbbb40199bee1ac2094f1f8663cda12d8d` Zoom and pan the SAMPLING/EDIT waveform from the selector and the overview

The rotary could not reach the waveform in SAMPLING/EDIT, so the big knob never zoomed the
take, and the editor only dragged its S / E flags: no overview jump or drag and no waveform
pan. Turning past SAVE CHANGES now gives the selector to the waveform, which zooms about
the centre of the visible window instead of resetting to a flag; the overview jumps on
touch and both it and the waveform drag-pan as on PLAYBACK.

### 10. Preset browser: load on selector move, keep the list through a load

Branch: `feat/preset-browser-audition` — PR: https://github.com/mtslp/DriftOS/pull/10

- `c5b5296623ab5e390877019841a2d4cc7fb6d4a6` Load presets as the selector moves and keep the browser list through a load

The preset browser needed a push to load each preset; turning the rotary now loads the row
it lands on, so auditioning needs no push. Right after a load the slot is still replacing
its instance (the track's Detaching or the FX slot's Down phase), so a re-list found no
live plug-in and emptied the browser. The slot now answers for its instance while it is
coming down, a second preset chosen before the swap settles replaces the waiting one, and
a failed re-list keeps the rows the browser already shows.

## Integration branch

`integration/hw-test` (`2bf4b1aff97814c618607e43bd918ff70a921d2a`) merges all ten branches
on top of `07ffc334`; it is the build tested on the hardware and packaged for the stick.
