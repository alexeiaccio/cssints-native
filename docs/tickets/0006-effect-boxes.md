---
id: 0006
title: A shadow damages its own box, not the whole frame
type: task
status: closed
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

## Resolution — measured, not landed

Implemented (a shadow's ink grown by `1.5 * blur + |offset| + 2`, a backdrop's by its blur, the tables diffed by element
id, a removed effect damaging the box it left), measured on the scenes, and reverted. It does not pay on these pages:

| scene | uploaded, whole frames for effects (0005) | uploaded, effect boxes |
|---|---|---|
| `dialog-menu` 360x480 | 71 % | 72 % |
| `list-select` 360x400 | 37 % | 60 % |
| `widgets-switch-on` 360x760 | 12 % | 92 % |

Two reasons, both in the pages rather than in the code:

- **An effect's reach is most of the page.** The Dialog's panel is 280x152 with a blur of 32 on a 360-wide page: its
  shadow's ink is 280 + 2 * 48 + 2 wide, wider than the page. Growing the box honestly leaves little outside it.
- **A page-level group already makes those frames whole.** The widgets scene opens with a subtree transform over the
  whole page (alpha 0 to 255, translate y 8 to 0); a group's pixels are not where its boxes are, which is the ticket's
  own rule. The 92 % is that rule plus the effect boxes adding to it.

The pixels were identical throughout — the change was correct and not worth its weight. One thing was not chased: why
the widgets scene showed its page-level group on 21 of 25 draws in the experimental build and on 1 in the merged one.
The pixels agreed, the change is not landing, and the answer would not move the decision.

When 0007 says whether a kept scene is worth it, this ticket comes back with it: with the paints kept, redrawing a
shadow is cheap and the question of its box becomes worth asking again.