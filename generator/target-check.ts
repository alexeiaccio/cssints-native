// A frame's dump says which effects the renderer was asked to draw (desktop/clay_dump.c writes the tables beside the
// commands). Some targets cannot draw one of them and do it silently, so this reads a dump and says, per target, which
// effects it drops: a stable code, the element they belong to, and what to do instead. The matrix is docs/targets.md.
//
//   bun generator/target-check.ts build/frame.json --target terminal
//   bun generator/target-check.ts --self-test

import { readFileSync } from "node:fs";

type Kind = "shadow" | "backdrop" | "gradient" | "group";
const NEWLINE = String.fromCharCode(10);

/** What each target draws. The keys match the dump's effects table; a row in docs/targets.md changes here. */
export const TARGETS: Record<string, Record<Kind, boolean>> = {
  // desktop/clay_renderer_thorvg.c, behind host.c and solid/native/ui.c: all four.
  desktop: { shadow: true, backdrop: true, gradient: true, group: true },
  // browser/draw.js: the same four over Canvas2D, with the same sigma and the same three-pass box blur.
  browser: { shadow: true, backdrop: true, gradient: true, group: true },
  // terminal/cells.c: cells of colour and text - no blur, no gradient, no composite for a group.
  terminal: { shadow: false, backdrop: false, gradient: false, group: false },
  // The board's render.c is the esp32 repository's, not imported here: the terminal's row until it says otherwise.
  esp32: { shadow: false, backdrop: false, gradient: false, group: false },
};

export interface Diagnostic {
  /** Stable, for tools to match on: "target/terminal-drops-shadow". */
  code: string;
  severity: "warning" | "error";
  /** The element: the page's id, or the dump id when the host passes no names. */
  path: string;
  message: string;
  fix: string;
}

interface DumpEffect {
  id?: number;
}
export interface Dump {
  size?: [number, number];
  commands?: { id?: number; element?: string | null }[];
  effects?: Partial<Record<"shadows" | "backdrops" | "gradients" | "groups", DumpEffect[]>>;
}

const TABLE: Record<Kind, { key: "shadows" | "backdrops" | "gradients" | "groups"; says: string; fix: string }> = {
  shadow: {
    key: "shadows",
    says: "has css.shadow(); this target has no blur, so the box is drawn without its shadow",
    fix: "drop css.shadow() on this element, or check this page on the desktop",
  },
  backdrop: {
    key: "backdrops",
    says: "has css.backdrop(); this target has no blur, so what is under it is drawn unblurred",
    fix: "drop css.backdrop(), or check this page on the desktop",
  },
  gradient: {
    key: "gradients",
    says: "has css.backgroundImage(); this target fills the box with its solid colour instead",
    fix: "drop css.backgroundImage(), or check this page on the desktop",
  },
  group: {
    key: "groups",
    says: "is a group (alpha, scale, translate or rotate); this target draws the subtree as it is",
    fix: "drop the group's values on this element, or check this page on the desktop",
  },
};

/** Every effect a target drops in a dump, one diagnostic each, by path. */
export function check(dump: Dump, target: string): Diagnostic[] {
  const caps = TARGETS[target];
  if (!caps) throw new Error("unknown target " + JSON.stringify(target) + ": " + Object.keys(TARGETS).join(", "));
  const name = new Map<number, string>();
  for (const c of dump.commands ?? []) if (c.id !== undefined && c.element) name.set(c.id, c.element);
  const at = (id?: number) => (id === undefined ? "id ?" : name.get(id) ?? "id " + id);
  const found: Diagnostic[] = [];
  for (const [kind, row] of Object.entries(TABLE) as [Kind, (typeof TABLE)[Kind]][]) {
    if (caps[kind]) continue;
    for (const effect of dump.effects?.[row.key] ?? []) {
      const path = at(effect.id);
      found.push({
        code: "target/" + target + "-drops-" + kind,
        severity: "warning",
        path,
        message: JSON.stringify(path) + " " + row.says,
        fix: row.fix,
      });
    }
  }
  return found.sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
}

/** One diagnostic as two lines, indented by indent: the finding, then the fix. */
export function format(d: Diagnostic, indent = ""): string {
  return indent + d.path + ": " + d.severity + " " + d.code + ": " + d.message + NEWLINE + indent + "  fix: " + d.fix;
}

function selfTest(): void {
  const assert = (ok: boolean, what: string) => ok || (console.error("FAIL: " + what), process.exit(1));
  const dump: Dump = {
    size: [360, 400],
    commands: [{ id: 7, element: "settings-panel" }, { id: 9, element: "menu" }, { id: 11, element: null }],
    effects: { shadows: [{ id: 7 }], backdrops: [{ id: 9 }], gradients: [{ id: 11 }], groups: [{ id: 7 }] },
  };
  const t = check(dump, "terminal");
  assert(t.length === 4, "the terminal drops four, got " + t.length);
  assert(t.filter((d) => d.path === "settings-panel").length === 2, "settings-panel has two effects");
  for (const kind of ["shadow", "backdrop", "gradient", "group"])
    assert(t.some((d) => d.code === "target/terminal-drops-" + kind), kind + " has its code");
  assert(t.some((d) => d.path === "id 11"), "an element with no name is its id");
  assert(check(dump, "desktop").length === 0 && check(dump, "browser").length === 0, "desktop and browser drop nothing");
  assert(format(t[0], "").includes(NEWLINE + "  fix: "), "a diagnostic says how to fix it");
  let threw = false;
  try {
    check(dump, "printer");
  } catch {
    threw = true;
  }
  assert(threw, "an unknown target is an error");
  console.log("ok  target-check: four effects, three targets, the codes and the fix");
}

const argv = process.argv.slice(2);
if (argv.includes("--self-test")) selfTest();
else {
  const targetAt = argv.indexOf("--target");
  const wanted = targetAt >= 0 ? [argv[targetAt + 1]] : Object.keys(TARGETS);
  const file = argv.find((a, i) => !a.startsWith("--") && argv[i - 1] !== "--target");
  if (!file) {
    console.error("usage: bun generator/target-check.ts DUMP --target NAME --strict");
    process.exit(2);
  }
  const dump = JSON.parse(readFileSync(file, "utf-8")) as Dump;
  let warnings = 0;
  for (const target of wanted) {
    const found = check(dump, target);
    if (!found.length) {
      console.log(target + ": nothing dropped");
      continue;
    }
    warnings += found.length;
    console.log(target + ": " + found.length + " dropped");
    for (const d of found) console.log(format(d, "  "));
  }
  process.exit(warnings > 0 && argv.includes("--strict") ? 1 : 0);
}
