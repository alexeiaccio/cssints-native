---
id: 0008
title: Keep the frame's paints, and mutate them
type: prototype
status: open
blocked_by: [0007]
---

## Goal

If 0007 says shaping and scene building dominate, the frame should stop rebuilding: keep one `Tvg_Paint` per command
(and one `Tvg_Scene` per group), keyed by the command's element id, and on the next frame update only what changed —
text by a hash of (bytes, font, size, spacing, colour), shapes by their fields — then draw the same scene with the
damage viewport.

This is CPUI's cache in ThorVG's terms: their `GlyphCache` plus `LineCache` are what a kept text paint would do for us
(ThorVG keeps the shaped run inside the paint), and a kept scene is what their retained paint list is.

## Scope

- A table of paints by element id, kept across frames, dropped when a frame has not used an entry for N frames (CPUI's
  generational cache, `cache.rs`).
- Mutating a paint: ThorVG shapes are rebuilt from their fields (`tvg_shape_reset` and the same calls), a text paint is
  replaced only when its key changed.
- Groups and the shadow/backdrop tables move from "built each frame" to "kept and updated".
- `--expect`, the scenes and `CSSINTS_PRESENT_CHECK` stay the gate: the pixels must not move.

## Acceptance

- Raster time per drawn frame on the pages from 0007, and the share the scene build had before.
- Memory: the paint table's size on a 100-command page, in MB, before and after.
- Byte-identical frames everywhere.

## Stop rule

If the paint table makes a frame slower (ThorVG's paint mutation is not cheaper than construction for a 10-command page)
or the pixels cannot be held identical for shadows and gradients, close this with the measurement and keep the rebuild.
