---
id: 0010
title: tui, a TypeScript terminal library, measured against ours
type: research
status: closed
blocked_by: []
---

## Goal

[vercel-labs/tui](https://github.com/vercel-labs/tui) is a terminal UI library in TypeScript: `runApp` draws the whole
screen from a `view` function, and the same file runs on Node 24 or compiles to one native executable with `scriptc`.
It is the closest outside project to this repository's terminal target - same language, same whole-frame model, same
"compile it and ship a binary" claim - so the question is what it has that we do not, and what its numbers say about
ours.

## What it is

- `cells/` (a grid, SGR, truecolor/256/16/none, a diff with a 4-cell gap) and `terminal/` (escape sequences, paste,
  mouse) - its own renderer, because it has no termbox2.
- `components/` (Listbox, Tabs, Table, Input, Dialog, ScrollArea) on `definePrimitive`, and `prompt/` (select, confirm,
  spinner).
- `motion/` (springs, transitions, easings), `draw/` (charts, sparkline, meter, canvas, shader, image), `markdown/`
  (paragraphs, headings, lists, code, tables, inline styles laid out to a width), `text/` (`widthOf`, `wrap`,
  `truncate`, Unicode 17).
- `agent/`: an MCP server with `snapshot` (each component's ref, label, state, items and actions, plus the screen as
  text) and `act` (a ref and an action). `createTestApp` runs an app with no terminal, presses keys and reads the
  screen back.

## What duplicates ours

| tui | here |
| --- | --- |
| `cells/renderer.ts`, `cells/cells.ts` - grid, SGR, diff, colour depth | `terminal/vendor/termbox2.h`: `tb_present` diffs, `--colors auto\|truecolor\|256` picks the depth |
| `terminal/keys.ts` - escape sequences, paste, mouse | termbox2's input layer, `terminal/tb2.c` |
| `components/`, `definePrimitive` | `headless/` (thirteen APG patterns, parts with `press`/`keyDown`/`type`) and `solid/` |
| `motion/` | `solid/src/motion.ts` |
| `draw/` charts, meter, sparkline | the figure kinds (`sparkline`, `barChart`, `meter`, `frameStrip`, ...) |
| `createTestApp` | `--keys`, `--click`, `--dump` and `terminal/test.sh`'s pty run |

So the library is a parallel implementation of the terminal stack we already have in C, and its renderer is the part
termbox2 was taken for.

## Numbers

Their performance page measures a 200x60 screen, medians, peak resident from `/usr/bin/time -l`. The same method here,
on this Mac (Apple Silicon, load average 2.4, 5-11 runs a cell):

| | tui + scriptc | tui on Node 24 | our terminal, C | our terminal, Bun 1.3.1 |
| --- | --- | --- | --- | --- |
| start to first frame | 1.7 ms | 94 ms | 1.9 ms headless, 1.9 ms on a pty | 438 ms headless, 463 ms on a pty |
| peak memory (resident) | 3.6 MB | 101 MB | 1.75 MB | 307 MB |
| size of what runs | 1.7 MB | 123 MB | 309 KB | 57.8 MB (the Bun binary) |

- Their three columns are their published numbers; ours are measured today. Different machines, so the start row is
  "the same order", not a win.
- Ours is the whole process for one frame: `demo --dump /dev/null` headless, `demo --frames 1` on a pty (termbox2's
  init, raw mode and alternate screen included). Both read 1.9 ms at 200x60, so the terminal setup is not the cost.
- 309 KB is dynamically linked; libc and libm are already on the machine, as they are for scriptc's binary.
- Frame time is not in the table because the scopes differ: the terminal's frame is 0.077 ms at 80x26 (README's
  `--bench`), tui's "draw and diff" is 0.13 ms typing and 0.24 ms scrolling at 200x60. Same order; the start and the
  memory are where the two differ by 2x and 190x.
- The Bun column is not tui's: it is this repository's Solid Sensors page on `bun terminal/solid.ts`, the runtime path
  the mobile decision (B) would put on a device. 438 ms and 307 MB to draw one frame of a page whose frame compute is
  0.037 ms - the runtime, not the page.

## What is not taken

1. **The renderer and the input layer.** termbox2 is that, in C, and `tb_present` already diffs. Taking tui's would
   replace a vendored header with about 2,100 lines of TypeScript (`cells/`, `terminal/keys.ts`, `terminal/terminal.ts`)
   and a second diff to keep correct.
2. **The components.** `headless/` is the same contract (state, parts, focus) checked against Quint models and the APG
   scenarios; tui's are checked against their own tests, not against a generated model.
3. **The width table.** This is the one thing we do not have: `cells.c:99` and `measure.c:5` both say one cell a code
   point and name `wcwidth` as the upgrade. But the C table is already vendored - termbox2 carries `tb_wcwidth` and
   `wcwidth_table` - so the work, when a page mixes scripts, is calling it from `cells_put` and `term_measure_text`
   and writing the wide glyph's second cell as empty (termbox2 advances two columns, so a grid that puts the next glyph
   in the adjacent cell overlaps). It is a call, not a port of tui's 14 KB of ranges. No page here mixes scripts, so it
   stays deferred.
4. **The agent protocol.** Its snapshot is semantic (refs, labels, state, items) plus the screen as text, and `act` is a
   ref and a named action. That is `solid/a11y.ts`'s tree and `headless/`'s parts, and the transport would be a wrapper
   over `--dump` and `--keys`. The deterministic one-shot run is the better contract for goldens; revisit if a live app
   needs an agent in the loop.
5. **Markdown to a width.** No consumer: the terminal has to carry apps/csssky-tui and the docs' `/tui` page, and
   neither is markdown.

## Decision

Nothing is taken. tui is a well-built parallel of the terminal target, and its published numbers are the ones our C
target already meets - 1.9 against 1.7 ms, 1.75 against 3.6 MB, 309 KB against 1.7 MB - while its JavaScript path costs
what ours does on Bun. The one gap it names is the width table, whose C answer is already in the vendored termbox2 and
waits for a page that mixes scripts.
