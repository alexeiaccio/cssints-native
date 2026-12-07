---
id: 0011
title: MyGo 1.0, run-once views, and what our first frame costs
type: research
status: closed
blocked_by: []
---

## Goal

[MyGo 1.0 beta](https://mygo.run/blog/introducing-mygo-1-0-beta) is a Go desktop framework whose native UI toolkit
moved from immediate mode to views that run once plus fine-grained signals - the move this repository made on the way to
Solid 2. Its release notes are the first outside measurement of that model on a desktop, so what is worth taking, and
what do its numbers say about ours?

## Same move, and its numbers

MyGo says the reactive core follows SolidJS 2's model, and its reason is the one already in the map: at rest a window
should do no work. Its three-point curve for a scene of 1,000 labels (Apple M5, median of 6, without a window) is the
useful shape of a retained benchmark:

| 1,000 labels | 0.11 (immediate) | 1.0 (signals) |
| --- | --- | --- |
| none changed | 239 us | 2.0 us |
| one changed | 308 us | 86 us |
| all changing | 298 us | 189 us |

The first row is our damage rule (0004: a frame at rest draws nothing; 0002: the host waits for input instead of laying
out 62 times a second), reached independently. The second row is the difference: MyGo owns elements that live as long as
they are shown, so one signal change re-runs only the properties that read it and lays out only what they changed. We
rebuild Clay's tree every frame and Clay lays out all of it; our damage view skips *drawing*, not layout.

## What is not taken

1. **A retained element tree with per-property invalidation.** It is the better model at 1,000 elements and the worse
   trade at our sizes: our pages are 10-40 commands and a whole frame - layout, commands, raster - is 0.29 ms, while
   keeping a mutable tree and an invalidation graph is a second source of truth beside Clay. The threshold is unmeasured
   and no page is near it; when one is, virtualising the list is the smaller fix than retaining the tree.
2. **`NewAsync` with `Loading`/`Errored` boundaries**: a value that reads its inputs on the UI thread, fetches on a
   goroutine, cancels when the inputs or the view go, and hands the result back to be read as if it were there, with the
   old value kept while the new one is pending. Our pages hand-roll it - the Sky feed's status line carries loading,
   end and error, and the terminal host replays the recorded promise - and one consumer is not a pattern. If it repeats,
   Solid's `createResource` and `Suspense` are the home, not a new primitive.
3. **The GPU renderer, GTK 4, Vulkan, DMA-BUF.** Not our targets: the desktop is ThorVG's CPU raster on purpose (the
   GPU canvas measured slower, and the board rules it out), and Linux is not a target.
4. **Accessibility through GTK's AT-SPI.** Right for a GTK app, and the platform's tree, not ours; the mobile plan's step
   3 already posts `solid/a11y.ts`'s tree to `UIAccessibility` and `AccessibilityNodeProvider`.
5. **No cgo, one binary.** Ours is C: one 221 KB binary against their 9.4 MB, with no runtime to link.

## The measurement its numbers prompted

MyGo's first-frame claim (0.66 ms for 1,000 labels, in-process and without a window) made the desktop host's own start
worth measuring. A one-shot headless frame of the Sensors page - 10 commands, 360x360, `--bench`'s raster 0.29 ms - took
**88.7 ms** and **54.3 MB** resident. Phases, timed in a 40-line program linking the same libraries:

| phase | ms |
| --- | --- |
| `SDL_Init(SDL_INIT_VIDEO)` | 82-114 |
| `SDL_Init(0)`, TTF init and font, software surface and renderer, text engine, ThorVG engine and font | 0.4 |
| loading the four dylibs (SDL3, TTF, image, ThorVG), end to end vs `/usr/bin/true` | ~8-9 |

So 93-99 % of the start was the video subsystem, which a headless run never uses: `--dump`, `--png`, `--expect`,
`--scene` and `--bench` create no window. The host now initialises SDL without it:

```c
const bool headless = png || expect || dump || scene;
if (!SDL_Init(headless ? 0 : SDL_INIT_VIDEO) || !TTF_Init()) { ... }
```

| | before | after |
| --- | --- | --- |
| `--dump`, first frame | 88.7 ms | 12.9 ms |
| `--png`, first frame | 100.9 ms | 16.7 ms |
| peak resident | 54.3 MB | 9.7 MB |
| `--bench 200` raster (p50/p95) | 0.282 / 0.302 ms | 0.282 / 0.302 ms |

The 12.9 ms that remain are ~9.7 of process load (a binary linking the same dylibs measured 9.7 ms end to end against
1.3 ms for `/usr/bin/true`), 0.4 of init, 0.29 of raster, and the rest Clay's arena, the dump write and teardown. The
PNG's extra 3.8 ms is the encoder.

The windowed path still pays the video init, as every SDL app does; that is the price of a window, not of the page. The
comparable in-process work is 0.7 ms (init and raster), the same order as MyGo's 0.66 ms first frame, which excludes
both the process and the window.

## Verified

- `--expect examples/sensors/expected-thorvg.png`: identical, 10 commands.
- `--raster sdl --expect examples/sensors/expected.png`: identical.
- `--generated --scene examples/sensors/scenes/sensors-click.json --expect examples/sensors/expected-thorvg-g.png`:
  identical after 33 frames, ending in state 4.
- `--bench 200`: the same p50 and p95 within noise, so no pixel path changed.
- `sh check.sh`: exit 0.

Measured under load average 3.1; before and after are the same window of the same machine, so the delta is the result
and the absolute numbers are a shared machine's. Medians of 15 runs, peak resident from `/usr/bin/time -l`.

## Decision

One line in `desktop/host.c`; nothing else is taken from MyGo. Its retained tree is the right answer if a page ever ships
with thousands of live elements, and the three-point curve (none / one / all changed) is how that page's cost should be
reported; until then Clay's rebuild is cheap and has one source of truth.
