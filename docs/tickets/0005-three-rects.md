---
id: 0005
title: Three rectangles, not one, and a whole frame when the damage is big
type: task
status: closed
blocked_by: []
---

## Goal

`Clay_FrameDiff` returns one box: the union of the changed commands. Two changes at opposite sides of a page — a caret
in a field and a row in a status bar — upload and rasterise the whole band between them.

CPUI's `Region` (`crates/cpui-render/src/region.rs`) is the same idea with a shape: **up to three disjoint
rectangles**, overlapping ones merged, a fourth joining the rectangle whose area grows least, so nothing is lost and the
region is never smaller than the true union. It also falls back to a whole frame when the damage is large — `area * 10 <
total * 6`, i.e. under 60 % of the target — and grows a node's box by `outset + 2` pixels "to cover text antialiasing"
(we grow by 1).

## Scope

- `desktop/clay_frame.c`: a `Clay_FrameRects` of three boxes with `add`/merge-by-least-growth, and `Clay_FrameDiff`
  returning it. The boxes are still in Clay units until the frame's scale is known.
- The 2 px outset in `Clay_FrameBoxScaled`, and the 60 % threshold at the same place: past it, the frame is whole.
- Upload: `SDL_UpdateTexture` once per rectangle in both hosts (rows are copied, nothing is re-rastered).
- Raster: the union of the region with one viewport, as now; drawing the scene once per rectangle is measured and kept
  only if it wins (a scene traversal per rectangle against one pass over the union).

## Acceptance

- Every scene and every stored frame still byte-identical; `frame.test.c` covers merging, the three-rectangle limit, the
  least-growth join and the threshold.
- Bytes uploaded per draw on the scenes that have two distant changes — `list-select` (39 % today) and a scene built for
  it: a caret and a status row, where the union is the band and the region is two small boxes.
- Raster time on the same scenes, per rectangle against the union.

## Not doing

More than three rectangles: CPUI caps at three for the same reason (the cost of describing a rectangle outweighs what a
fourth saves). A list of rectangles that grows with the damage is a different data structure with its own budget.

## Resolution

`Clay_FrameRects` (three boxes, merge-on-overlap with the scan restarted after each merge, a fourth joining the least
growth) and `Clay_FrameRectsScaled` (device pixels, 2 px a side, cut to the target) are in `desktop/clay_frame.c`; both
hosts clear and upload per rectangle, and `SDL_UpdateTexture` is called once per rectangle.

The raster stays one pass over the union: a second viewport on a canvas that already holds the scene needs the scene
removed and added again, which is the rebuild 0008 is about, not a win here.

| scene | uploaded, one box (0003) | uploaded, region |
|---|---|---|
| `list-select` 360x400 | 39 % | **37 %** |
| `widgets-switch-on` 360x760 | 8 % | 12 % (the 2 px outset on a small box) |
| `dialog-menu` 360x480 | 71 % | 71 % (0006's job) |

The threshold: cpui's 60 % was measured on our renderer and rejected — 5 interleaved runs of `list-select`, 43.1 ms
partial against 45.8 ms whole, and partial never lost a pair. Our raster is one clipped pass, so its cost follows the
area; the default is 10 (nothing is ever too big) and `CSSINTS_PARTIAL_LIMIT` is the dial. The raster A/B could not be
repeated cleanly later: another job on the machine held the load average at 14 on 8 cores.

Correctness: every scene and every stored frame byte-identical, and `CSSINTS_PRESENT_CHECK=1` presents a frame drawn
through two rectangles at opposite corners and reads the window back identical — the per-rectangle upload, which the
goldens cannot see.
