# slwm

`slwm` is a small X11 window manager I wrote in C++ (Xlib + Xft). It’s meant to be simple, fast, and easy to mess with. No giant config system — you change stuff in `slwm.hpp`, rebuild, and you’re good.

## What it does

- **Tiling / Floating / Scrolling layouts** — normal tiling, free floating, or a lightweight niri-style horizontal scrolling strip. Each workspace keeps its own layout mode.
- **9 workspaces** — the usual setup, quick to switch.
- **Status bar** — shows workspace tags, current mode, focused window title, and your root window name/status.
- **Keyboard + mouse control** — move focus, move windows, resize stuff, and drag floating windows with the mouse.
- **Actually configurable** — colors, gaps, borders, keybinds, commands, mode symbols, bar position, underline color, scroll width, all in one header.

## What you need

Build stuff:
- `g++` / `make`
- `pkg-config`
- X11, Xft, fontconfig dev libs (`libx11`, `libxft`, `fontconfig`)

Runtime stuff (defaults, you can change them in `slwm.hpp`):
- `xterm` — default terminal (`MOD + Return`)
- `dmenu_run` — default launcher (`MOD + d`)
- `xsetroot` — optional, for setting bar status text
- `wireplumber` / `wpctl` — optional, for volume keybinds (PipeWire)

## Build it

```sh
make
```

Other useful commands:

```sh
make clean
make install
make uninstall
```

`make install` puts it in `/usr/local/bin` by default. You can change that with `PREFIX`, like:

```sh
make install PREFIX=/usr
```

## Run it

Put this in your `~/.xinitrc`:

```sh
exec slwm
```

If you want text on the right side of the bar, set the root window name:

```sh
xsetroot -name "battery: 90% | 7:42 PM"
```

## Default keybinds

`MOD` is Super/Windows key.

| Key | What it does |
| --- | --- |
| `MOD + Return` | Open terminal |
| `MOD + d` | Open launcher |
| `MOD + Shift + q` | Close focused window |
| `MOD + Shift + e` | Quit slwm |
| `MOD + b` | Toggle the bar |
| `MOD + f` | Toggle fullscreen |
| `MOD + Space` | Toggle focused window floating/tiled |
| `MOD + Shift + Space` | Cycle layout mode |
| `MOD + Arrows` | Focus left/down/up/right |
| `MOD + Shift + Arrows` | Move window left/down/up/right |
| `MOD + Ctrl + Arrows` | Resize window/split |
| `MOD + Alt + Arrows` | Resize window/split |
| `Volume Up/Down/Mute` | Adjust volume with `wpctl` (PipeWire) |
| `MOD + 1..9` | Switch workspace |
| `MOD + Shift + 1..9` | Send focused window to workspace |

Mouse stuff:
- `MOD + Left Click` drag = move floating window
- `MOD + Right Click` drag = resize floating window

## Config

Edit `slwm.hpp`, then rebuild. That’s the whole config system.

Some stuff you can change:

- **Gaps/borders:** `gap_inner`, `gap_outer`, `border_width`
- **Tiling behavior:** `split_ratio`, `split_step`, `min_pane_px`
- **Scrolling behavior:** `scroll_width`, `scroll_step`
- **Floating behavior:** default/min sizes and move/resize steps
- **Commands:** `terminal`, `launcher`
- **Bar:** `bar_bottom`, `bar_pad_h`, `bar_pad_v`
- **Colors:** bar colors, active colors, border colors, and `bar_underline` (the line under the bar, pink by default)
- **Mode symbols:** `symbol_tiling`, `symbol_floating`, `symbol_scrolling`
- **Workspaces/keybinds:** `ws_names` and `keybinds`

## Little details

- Scrolling layout is a simple horizontal strip: tiled windows sit side by side, and the view follows the focused window. No fancy animations, just fast and light.
- The bar has a separate underline window below it, and it’s set up to be compositor-friendly (bypass compositor/dock properties) so rounded corners shouldn’t mess it up.
- Occupied workspaces get a small indicator at the top of the tag; the selected workspace is fully filled.
- The mode badge background is sized to the font, so it doesn’t look chunky.
- If you change keybinds or config, don’t forget to `make` again. It won’t magically update itself.

## CODEBERG REPO!

its also on "https://codeberg.org/EliBytes/slwm" so go check it out there too!
