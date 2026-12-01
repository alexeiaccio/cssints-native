---
id: 0007
title: How much of a frame is building the scene, and how much is pixels?
type: research
status: open
blocked_by: []
---

## Goal

Every drawn frame calls `tvg_canvas_remove(canvas, NULL)` and builds a new root scene of shapes and text paints
(`Clay_ThorVG_RenderClayCommands`): ThorVG re-shapes every text run, re-measures it and allocates a paint per command.
Nothing is kept between frames. CPUI keeps both — rasterised glyph coverage, advances, ligatures, emoji and a `LineCache`
of shaped lines (`text/glyphs.rs`, 0.3 MB of cache) — and its full 800x600 frame costs **0.098 ms** p95 on an M4 Pro
(typing 0.077 ms).

Ours is **0.31 ms** for 360x360 on an M2 (`--bench 200`, Sensors, 10 commands): 15 times fewer pixels and 3 times the
time. Different machines, so the numbers are not the claim; the shape of the work is. Before planning a cache, measure
the split.

## Question

Of a drawn frame's raster time, how much is scene construction and text shaping, and how much is pixel coverage?

## Scope

- Instrument `Clay_ThorVG_RenderClayCommands` into its parts: scene build (paint creation, `tvg_scene_add`), text
  shaping/measuring, `tvg_canvas_draw` and the dither pass.
- Measure on: Sensors (10 commands, little text), a text-heavy page (`list-select`), and the card page (1200x630, two
  faces, an image).
- A frame whose commands did not change but whose damage is forced (a 16x16 viewport) separates raster cost from scene
  cost: we already know clipping works (46-56 ms to 12-14 ms on `list-select`).

## Resolution

A number per part, and a decision: if shaping and scene building dominate, 0008 (paint cache) is worth it; if pixel
coverage dominates, it is not, and the answer is smaller damage (0005/0006) and nothing else.
