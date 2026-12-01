---
id: 0009
title: A cut frame draws everything twice
type: prototype
status: open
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
