# Targets: what each renderer can draw

The frame is one command array everywhere: the desktop's ThorVG raster (`desktop/clay_renderer_thorvg.c`, behind
`desktop/host.c` and `solid/native/ui.c`), the same effects over Canvas2D in the browser (`browser/draw.js`), the
terminal's cells (`terminal/cells.c`), and the board's own `render.c` (the esp32 repository, not this one). iOS and
Android are planned on the desktop's raster.

| effect | desktop | browser | terminal | esp32 |
| --- | --- | --- | --- | --- |
| `css.shadow({ x, y, blur, color })` | yes | yes | dropped | dropped |
| `css.backdrop({ blur })` | yes | yes | dropped | dropped |
| `css.backgroundImage(...)` | yes | yes | dropped | dropped |
| a group: `alpha`, `scale`, `translate`, `rotate` | yes | yes | dropped | dropped |

"Dropped" is silent today. The C pages carry none of the three effects - `header()` prints the box and the text, not
the effect - and the terminal and the board draw the box as its literal makes it. The page renders; nothing says what it
lost.

## `target-check`: what a target drops

`generator/target-check.ts` reads a frame's dump and says, per target, which effects that target drops: a stable code,
the element they belong to, and what to do instead.

```sh
bun generator/target-check.ts build/frame.json                    # every target
bun generator/target-check.ts build/frame.json --target terminal  # one
bun generator/target-check.ts --self-test                         # the codes and the matrix
```

A dump is one frame: `desktop/host.c --dump`, the Solid host's `ui_dump_json` (`solid/native/ui.c`), or the browser's
(`browser/page.c`). The effects travel in it as tables beside the commands (`desktop/clay_dump.h`), which is the only
place a run knows a shadow exists - no command carries one.

One diagnostic is two lines: the finding, then the fix.

```
terminal: 2 dropped
  settings-panel: warning target/terminal-drops-shadow: "settings-panel" has css.shadow(); this target has no blur, so the box is drawn without its shadow
    fix: drop css.shadow() on this element, or check this page on the desktop
  menu: warning target/terminal-drops-backdrop: "menu" has css.backdrop(); this target has no blur, so what is under it is drawn unblurred
    fix: drop css.backdrop(), or check this page on the desktop
```

Exit is 0 with warnings, and `--strict` makes a warning an error (exit 1) for a page that must not degrade on that
target. An unknown target is an error, not a pass: the matrix is a closed list.

## Adding a target, or an effect

Two places, and they must agree: the `TARGETS` table in `generator/target-check.ts` and the table above. A renderer that
gains an effect changes both; `--self-test` holds the four effects and their codes.
