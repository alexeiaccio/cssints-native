---
id: 0007
title: How much of a frame is building the scene, and how much is pixels?
type: research
status: closed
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

The renderer keeps four timers beside the frame (Clay_ThorVGRendererData.phase: build, raster, sync, dither) and two
inside the build for the effects that draw there (a backdrop's CPU blur, the first pass of a cut frame). The Solid host
prints them on every scene (build X raster Y sync Z dither W blur B shadow S pass1 P ms), and the C host's --bench
prints them a frame. Per drawn frame, on the scenes:

| page | frame | build | of which | raster |
|---|---|---|---|---|
| Sensors 360x360, --bench 300 | 0.301 ms | 0.004 ms (1.3 %) | - | 0.291 ms (97 %) |
| list-select 360x400 | 0.306 ms | 0.012 ms (3.8 %) | - | 0.294 ms (96 %) |
| widgets-switch-on 360x760 | 0.088 ms | 0.004 ms (4.5 %) | - | 0.084 ms (95 %) |
| dialog-menu 360x480 | 0.957 ms | 0.826 ms (86 %) | pass1 0.652 ms, blur 0.161 ms | 0.130 ms (14 %) |

The answer to the ticket's question: for a page without a backdrop, the pixels are the frame (87 to 96 %). The scene
build is a few percent, and a paint table that removes it would recover a few percent - not the lever 0008 was written
for.

The one page that is not pixels is the one with a backdrop, and its cost is the cut. A backdrop splits the frame into two
passes: pass 1 is drawn inside the walk (when the first glass command is reached), the target is blurred, pass 2 is built
and drawn. On dialog-menu pass 1 alone is 74 % of the frame and the CPU blur another 13 %; the second pass is 10 %. So
the glass makes the page rasterise itself twice, which no paint cache addresses.

The table is a re-run on a quiet machine (load average 3.4, three runs each, the lowest). The first run of this ticket
happened while another job held the same machine above 100, and its absolutes were 3 to 13 times these (Sensors 0.864 ms,
dialog-menu 12.3 ms); its ratios were the same, which is what the first draft claimed and this run confirms. A 0.3 to 1 ms
frame is also why the earlier estimate of 0.31 ms for Sensors was right and the 12.3 ms of a dialog frame was the machine.

## What of a frame is JavaScript

The Solid host builds the tree and hashes the frame in JavaScript before the C draw, so `ui.drawNs` is not the whole
frame. Timing the host's `draw` call around it (list-select 133 frames, widgets 33, dialog-menu 34, same quiet machine):

| page | a frame in the host | of which C | JavaScript |
|---|---|---|---|
| list-select | 0.322 ms | 0.200 ms | 0.122 ms (38 %) |
| widgets-switch-on | 0.245 ms | 0.067 ms | 0.178 ms (73 %) |
| dialog-menu | 0.782 ms | 0.647 ms | 0.135 ms (17 %) |

On a page that mostly idles the JavaScript is most of the frame, because the tree is built and hashed every frame while
the pixels are only drawn when the hash moves. On the page with a backdrop the C side (the cut and its blur) is most of
it. This is Bun's JIT on an M2, not a phone's interpreter, so it bounds what an AOT or interpreter change could move:
at most the JavaScript column, 0.12 to 0.18 ms a frame here.

## Follow-ups

- 0008 is closed: a per-command paint cache buys the few percent 0007 measured, not the frame.
- 0009 asks the question the number points at: why a cut frame draws everything twice, and what the second pass needs.
