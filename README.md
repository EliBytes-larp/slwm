# slwm

slwm-Super Lightweight Window Manager is a Minimal, lightweight X11 window manager written in C++; (Xlib/Xft). Single source file (`slwm.cpp`) + single header (`slwm.hpp`), no runtime config parser.

- **Layouts:** BSP tiling, floating, monocle, per-window fullscreen.
- **Workspaces:** 9 workspaces (`I`–`IX`).
- **Focus:** Click-to-focus and focus-follows-mouse with `WM_TAKE_FOCUS` support.
- **Screen:** Fullscreen configure handling, no sync-grab interference on fullscreen windows, and `_NET_WM_STATE_FULLSCREEN` support.
- **Bar:** Always-on, override-redirect dock bar with workspace tags, mode, title, and root-window status.

## Build & Install

Requires a C++ compiler, X11, Xft, and FreeType2, plus:

- **xterm** - default terminal (or configure `terminal` in `slwm.hpp`)
- **dmenu** - default launcher (`dmenu_run`)
- **librewolf** - default browser (or configure `browser` in `slwm.hpp`)
- **wpctl** - default volume control (or configure `vol_up`, `vol_down`, `vol_mute` in `slwm.hpp`)

```sh
make            # build and install to $(PREFIX)/bin (default: /usr/local/bin)
make slwm       # build ./slwm only
make clean      # remove built files
```

Install the binary:

```sh
make install    # install to $(PREFIX)/bin
```

Add `exec slwm` to `~/.xinitrc` and log out/in to start slwm.

## Configuration

Edit [`slwm.hpp`](slwm.hpp) and recompile. Key defaults:

- Terminal: `xterm`
- Launcher: `dmenu_run`
- Browser: `librewolf`
- Volume: `wpctl`
- Font: `Liberation Mono:style=Bold:size=10`
- Bar position: `bar_bottom = true` (set `false` for top)

## Controls

`MOD` = Super.

### Mouse

| Action | Binding |
| :--- | :--- |
| Focus window | Click or hover |
| Move floating window (auto-floats tiled) | `MOD + Left-drag` |
| Resize floating window (auto-floats tiled) | `MOD + Right-drag` |
| Switch workspace | Click tag on bar |
| Cycle layout | Click mode label on bar |

### Keyboard

| Key | Action |
| :--- | :--- |
| `MOD + Return` | Terminal |
| `MOD + s` | Launcher |
| `MOD + w` | Browser |
| `MOD + Shift + q` | Close window |
| `MOD + Shift + r` | Reset gaps/borders/layout |
| `MOD + Shift + e` | Quit |
| `XF86Audio*` | Volume up/down/mute |
| `MOD + j/k` | Focus next/previous |
| `MOD + Arrows` | Focus by direction |
| `MOD + Shift + Arrows` | Move/swap by direction (keeps moved window selected) |
| `MOD + Space` | Toggle Tile/Float by default (configurable via `space_action` in `slwm.hpp`) |
| `MOD + m` | Cycle layout (Tiling/Floating/Monocle) and force all workspace windows to that mode |
| `MOD + f` | Toggle fullscreen |
| `MOD + b` | Toggle bar visibility |
| `MOD + Ctrl + Arrows` | Resize floating window (auto-floats tiled) |
| `MOD + 1..9` | Switch workspace |
| `MOD + Shift + 1..9` | Send window to workspace |
| `MOD + Tab` | Previous workspace |

## Notes

- Status text comes from the root window name (`xsetroot -name "..."`).
- Fullscreen windows are borderless, raised above the bar, and exempt from the click-focus sync grab for better game/input behavior.
- Floating resize is available by mouse (`MOD + Right-drag`) and keyboard (`MOD + Ctrl + Arrows`).
- `MOD+m` mode cycling forces workspace windows to the selected mode (Tiling/Floating/Monocle). `MOD+Space` defaults to `ToggleTileFloat`; change `space_action` in `slwm.hpp` (e.g. `ModeCycle`, `ToggleTileFloat`, `ToggleMonocle`) to customize it.
- Resizing a tiled window (mouse or `MOD+Ctrl+Arrows`) auto-floats that window while keeping others in their current layout.
- The bar mode label reflects the focused window state (`[T]`, `[F]`, `[M]`, `[FS]`).
- Occupied non-current workspaces show a top indicator line across the workspace tag.
- EWMH `_NET_SUPPORTED`/`_NET_WM_STATE_FULLSCREEN` advertised for better app fullscreen compatibility.

## Preview (personal rice i made)
![Screenshot](sc.jpg)

## Getting the WM

You can obtain the source from the git repository:

```sh
# GitHub
git clone https://github.com/EliBytes-larp/slwm.git

# Or Codeberg (first release location)
git clone https://codeberg.org/EliBytes/slwm.git

cd slwm
```

Then build and install:

```sh
make            # build and install to $(PREFIX)/bin (default: /usr/local/bin)
make clean      # remove built files
make slwm       # build ./slwm only
```
single command : (sudo make && sudo make clean install) to build.
```

After building, add `exec slwm` to your `~/.xinitrc` and log out/in to start slwm.
