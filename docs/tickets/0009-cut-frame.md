---
id: 0009
title: A cut frame draws everything twice
type: prototype
status: closed
blocked_by: []
---

## Goal

A backdrop splits a frame into two passes: pass 1 is everything drawn before the first glass command, drawn inside the
renderer's walk; then the target is blurred and pass 2 is built from the rest and drawn. 0007 measured the price on
`dialog-menu` (360x480, one glass panel, two shadows): of 12.3 ms a drawn frame, **pass 1 is 9.1 ms (74 %)**, the CPU blur
1.6 ms (13 %), and the second pass 1.2 ms (10 %).

Pass 1 draws the whole page under the glass, but only the pixels under the glass are read by the blur — everything outside
the glass's box is composited twice for nothing, and every frame, whether or not the page changed.

## Scope

- Clip pass 1 to what the blur and the frame actually read: the glass's box grown by the blur's reach (plus any other
  damage), and let the second pass draw the rest as it does now. Whatever pass 1 no longer draws, pass 2 has to — a
  command outside the clip must not be lost, so the split moves from "everything up to the cut" to "the commands whose
  boxes meet the clip".
- Skip pass 1 and the blur entirely when the frame's damage does not touch the glass's reach — the blurred pixels are
  already in the target from the frame before.
- Measure with 0007's timers (`pass1`, `blur`, `raster` on the scene line and `--bench`).

## Acceptance

- `dialog-menu`: `pass1 + blur` under a third of what it is today, with every scene and stored frame byte-identical.
- A page with no backdrop: no change at all (the split is never taken).
- The pixels under the glass are the same as the full frame's, checked by the existing scene goldens and by
  `CSSINTS_PRESENT_CHECK` on the C host.

## Not doing

Two backdrops in one frame (one cut a frame, as today), a backdrop inside a clip or on the WebGPU canvas (both already
skip the blur), and a blurred *cache* keyed by the pixels under the glass — the source pixels are the buffer, so the key
would be the pixels themselves.

## Resolution - the premise was wrong

Per drawn frame on dialog-menu (the renderer's own pass1/blur/raster timers, one line per draw, on a quiet machine):

| draw | pass1 | blur | raster (pass 2) | damage |
|---|---|---|---|---|
| 1-2, before the menu | - | - | 0.11-0.17 ms | whole page |
| 3, the menu opens | 0.83 ms | 0.26 ms | 0.17 ms | whole page |
| 4-17, settled | 0.61-1.0 ms | 0.23-0.27 ms | 0.07-0.16 ms | whole page |

The first run of this ticket, taken while another job held the machine above 100, read 6.1/1.7/0.4 and 2.9-6.4/0.7-3.4;
0007's re-run explains the 3 to 13 times.

The two passes do not draw the same commands: pass 1 carries the page, pass 2 the glass and the panel above it. The cut
splits the frame, it does not duplicate it - so "clip pass 1 to what the blur reads" was aiming at a cost that does not
exist. Clipping pass 1 would also lose the page around the glass, which pass 2 never draws.

## What the 0.65 ms of pass 1 is not

Measured one change at a time on the same scene:

- **Not the cut.** With the menu's `css.backdrop` removed there is no cut at all, and the same page still draws a whole
  frame in 0.99-1.06 ms. The cut moves the work into pass 1; it does not add it.
- **Not the shadows, mostly.** Removing the panel's (blur 32) and the menu's (blur 14) takes a frame from 1.03 to 0.70 ms:
  0.33 ms of the 1.0.
- **Not the dim.** With the backdrop's alpha driven to 0, pass 1 stays at 0.98 ms.
- **Not groups.** At settle the renderer has no open group (it skips one at alpha 255 and scale 1).

So the first write-up's explanation - a full-page translucent overlay makes every change a whole-frame composite - was an
inference from the inflated numbers, and it does not hold. What is left open is why the dialog's eight extra commands
(14 before it opens, 22 after) make a whole 360x480 page cost 0.65 ms more than the same page costs closed (0.11 ms).
The question this ticket asked is answered: the split is not a duplication.

No code landed. The instrumentation from 0007 stays and is what this ticket was measured with.
