# DesmosCE

A native eZ80 port of the **Desmos Graphing Calculator (Ohio Test Mode UI)** for the **TI-84 Plus CE** / TI-83 Premium CE family. Built to be picked up in minutes by students and existing Desmos users.

![Home](docs/screenshots/ohio-home.png)

| Fractions | Linked tables | Pan / Home |
|---|---|---|
| ![](docs/screenshots/fractions.png) | ![](docs/screenshots/linked-table.png) | ![](docs/screenshots/pan-home.png) |

> **Unofficial fan project.** Not affiliated with, endorsed by, or sponsored by Desmos Studio PBC or Texas Instruments. "Desmos" and the Desmos logo are trademarks of their owners and are used here only to identify the interface being ported. See [NOTICE.md](NOTICE.md).

## Features
- Sidebar expression list + graph, laid out like the Ohio Desmos test UI (`#127a3d` header).
- `y=f(x)`, `f(x)=…` functions, bare expressions with inline results, inequalities with shading, and `x=c` vertical lines that also define `x` (so `x+4` evaluates to `9`, while `y=x+4` still graphs).
- Desmos-style stacked fractions (`/` builds a 2D fraction with a bar) that preserve user parentheses (`(3232)/(3232)`, `(343243/2312)`).
- Auto-closing formulas (`gcd(12,18`, `sin(30`) with gray ghost `)` that evaluate without requiring a trailing `)`.
- Sliders (with live dependent updates and play), tables (`x1 | y1`), linked `f(x)` tables that auto-update, `Enter` adds auto-incremented rows.
- Points of interest (roots, y-intercept, extrema, intersections) and trace.
- Smooth panning (8px preview, world-space POI tracking, quick sharpen settle) and instant popup scrolling; timer-gated hold auto-repeat on D-pad and `Del`.
- Ohio test restrictions: starts blank every launch, Degrees by default, only Expression and Table items, disabled functions report `Disabled in Ohio`.

## Controls
| Key | Action |
|---|---|
| `y=` | Expression list |
| `graph` | Pan graph / collapse sidebar |
| `trace` | Trace and snap to points of interest |
| `zoom` | Zoom menu |
| `window` | Wrench (settings) |
| `2nd` `y=` | Color / hide expression |
| `2nd` `2nd` | Enter shortcut |
| `sto→` | Cycle `=  <  >  <=  >=` |
| `2nd` `sto→` | Toggle fraction / decimal result |
| `math` | Function drawer |
| `vars` | Symbol / ABC picker |
| `mode` | Quick help card |
| `2nd` `mode` | Quit |

## Install
1. Install the CE C Libraries once: send `tools/clibs.8xg` (from the [CE toolchain releases](https://github.com/CE-Programming/toolchain/releases)) to your calculator or emulator.
2. Send `DESMOS.8xp` (from [Releases](../../releases) or `bin/` after building) to the calculator.
3. Run with `Asm(prgmDESMOS)` or launch from Cesium/the Programs menu.

## Build
Requires the [CE C/C++ Toolchain](https://ce-programming.github.io/toolchain/) (CEdev v15+) on `PATH` and Python 3.12+.

```
python tools/gen_assets.py   # regenerate sprites, fonts, icon
make gfx                     # convert PNGs with convimg
make                         # builds bin/DESMOS.8xp
```

The compiled program must stay under the 65,535-byte `userMem` limit once decompressed (currently ~64.5 KB). Check `bin/DESMOS.map` after each change; see [AGENTS.md](AGENTS.md).

## Test / screenshots
`tools/cemu_shot.py` drives [CEmu](https://ce-programming.github.io/CEmu/) headlessly and saves screenshots. It needs your own ROM dump: set `CEMU_ROM` or `TI84CE_ROM` (and optionally `CEMU_EXE` if CEmu isn't at `C:\CEmu\CEmu.exe`).

```
python tools/cemu_shot.py --out tests/shot.png --keys "key|1" "key|/" "key|2"
```

## Project layout
```
src/main.c        app state machine, event handlers, render loop
src/input.*       keypad polling (timer-gated hold auto-repeat, 2nd/alpha, 2nd+2nd Enter)
src/math/         parser, bytecode evaluator, grapher, points of interest
src/ui/           chrome, expression list, graph, popups, fonts, pretty-printer
src/asm/          eZ80 assembly hot loops
src/gfx/          sprites (generated from PNG by convimg)
tools/            asset generator, CEmu screenshot helper
docs/screenshots/ README images
```

## Contributing
See [CONTRIBUTING.md](CONTRIBUTING.md).

## Legal & credits
- Independent, non-commercial fan project. Not affiliated with Desmos Studio PBC, Amplify, or Texas Instruments.
- "Desmos", its wordmark and icon, and "TI-84 Plus CE" belong to their respective owners and are used only to identify and visually match the interface being ported. If a rights holder objects, the assets will be removed or replaced on request.
- Built with the [CE C/C++ Toolchain](https://github.com/CE-Programming/toolchain) and its libraries (`graphx`, `keypadc`), which have their own licenses.
- The [MIT license](LICENSE) covers only the original source code in this repository, not third-party trademarks or assets.
- Don't use this to cheat on exams. Check your test's calculator policy.

Full details: [NOTICE.md](NOTICE.md).
