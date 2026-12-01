---
id: 0006
title: A shadow damages its own box, not the whole frame
type: task
status: open
blocked_by: [0005]
---

## Goal

Any frame with a shadow, a backdrop or a group in it — or in the one before — is a whole frame today, because those
pixels are not where the commands' boxes are. That is most of `dialog-menu`: 71 % of a frame uploaded a draw, and no
raster saved at all (26.1/30.3 ms against 25.5/32.7 ms whole).

They do have boxes. A shadow of an element reaches `box + |offset| + 2 * blur + a margin`; a backdrop reaches
`box + blur`; a group reaches its subtree's box grown by the translate and scaled by the scale. A frame that changes only
a shadow's colour should damage the shadow's box.

## Scope

- Diff the renderer's side tables by element id (shadow offset/blur/colour, backdrop blur, gradient angle/stops/alpha,
  group alpha/scale/translate/rotate) between the drawn frame and this one.
- A changed table entry damages its element's box grown by the effect's reach; a table entry added or removed damages
  the element's box grown by both reaches.
- The frame is whole only when an effect cannot be attributed (an element with no id, a cut in two by a second
  backdrop) or when the damage threshold from 0005 says so.

## Acceptance

- `dialog-menu`: uploaded under 20 % of a frame, raster measurably under the whole-frame number.
- All scenes and stored frames byte-identical (the gate is the same as 0004: a faster wrong frame is not a result).
- A test that changes only a shadow's colour and only a backdrop's blur, and requires the damage to be that element's box.

## Not doing

Blur-margin exactness. The gaussian's true reach is `~3 sigma`; the box is grown by `2 * blur` plus a margin and that is
a budget, not a proof — the same choice CPUI makes with its fixed 2 px for antialiasing.
