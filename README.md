# slwm

`slwm` is a small X11 window manager written in C++ using Xlib + Xft. It is
configured entirely through `slwm.hpp`: change a value, run `make`, and restart
the window manager. No separate config parser and no runtime reload system.

## Features

- **Four layouts** — tiling, floating, horizontal scrolling, and monocle. Each
  workspace remembers its own layout.
- **Nine workspaces** with numeric tags (`1`–`9`).
- **Gruvbox Dark theme** — exact Gruvbox hex colors are defined in `slwm.hpp`.
- **Global font setting** — one font pattern controls the status bar, tags, mode
  badge, title, and the dmenu launcher.
- **Fullscreen everywhere** — `MOD + f` works in tiling, floating, scrolling,
  and monocle layouts.
- **Monocle focus handling** — switching windows in monocle also focuses and
  raises the selected window.
- **Status bar** — workspace tags, current layout badge, focused window title,
  and optional root-window status text.
- **Mouse support** — drag floating windows with `MOD + Left Click`, resize with
  `MOD + Right Click`.
- **Click-to-focus** — normal clicks still reach the application after focus is
  updated.

## Requirements

### Build dependencies

- `g++` or `clang++`
- `make`
- `pkg-config` (optional; the Makefile has a fallback)
- X11, Xft, and fontconfig development headers/libraries:
  - `libx11`
  - `libxft`
  - `fontconfig`

### Runtime commands

Defaults are defined in `slwm.hpp` and can be changed there:

| Program | Used for | Default keybind |
| --- | --- | --- |
| `xterm` | Terminal | `MOD + Return` |
| `dmenu_run` | Application launcher | `MOD + s` |
| `pcmanfm` | File manager | `MOD + e` |
| `xsetroot` | Optional status text | — |
| `wpctl` | Volume control (PipeWire) | Volume keys |

## Build and install

```sh
make
```

Other targets:

```sh
make clean
make install          # installs to /usr/local/bin
make install PREFIX=/usr
make uninstall
```

The Makefile uses `pkg-config` for X11/Xft/fontconfig when available and falls
back to `-lX11 -lXft -lfontconfig` otherwise.

## Run

Put this in `~/.xinitrc`:

```sh
exec slwm
```

To show text on the right side of the bar:

```sh
xsetroot -name "battery: 90% | 7:42 PM"
```

## Default keybinds

`MOD` is Super/Windows (`Mod4`) by default.

| Key | Action |
| --- | --- |
| `MOD + Return` | Open terminal |
| `MOD + s` | Open application launcher |
| `MOD + e` | Open file manager |
| `MOD + Shift + q` | Close focused window |
| `MOD + Shift + e` | Quit slwm |
| `MOD + b` | Toggle the bar |
| `MOD + f` | Toggle fullscreen |
| `MOD + Space` | Toggle focused window floating/tiled |
| `MOD + Shift + Space` | Cycle layout: tiling → floating → scrolling → monocle |
| `MOD + m` | Toggle monocle layout |
| `MOD + Arrows` | Focus left/right/up/down |
| `MOD + Shift + Arrows` | Move focused window |
| `MOD + Ctrl + Arrows` | Resize window/split |
| `MOD + Alt + Arrows` | Resize window/split |
| `Volume Up/Down/Mute` | Adjust volume with `wpctl` |
| `MOD + 1..9` | Switch workspace |
| `MOD + Shift + 1..9` | Send focused window to workspace |

### Mouse

- `MOD + Left Click` drag: move a floating window.
- `MOD + Right Click` drag: resize a floating window.
- Plain click: focus the window and pass the click through to the application.

## Configuration

Everything lives in `slwm.hpp`. The file is intentionally compact with short
section comments.

### Global font

`font` is a single Xft/fontconfig font pattern used by the bar and passed to
dmenu. Leave it empty to inherit the system font from X resources/fontconfig:

```cpp
constexpr const char* font = "";
```

Examples:

```cpp
constexpr const char* font = "monospace:size=10";
constexpr const char* font = "sans-serif:size=10";
constexpr const char* font = "JetBrainsMono Nerd Font:size=10";
constexpr const char* font = "Iosevka Nerd Font:pixelsize=14";
```

### Colors

All colors are plain `0xRRGGBB` values. Edit them directly:

```cpp
constexpr unsigned long bar_bg = 0x282828;
constexpr unsigned long bar_active_bg = 0xfabd2f;
```

The default theme is Gruvbox Dark. The palette used in the config comments is:

| Name | Hex | Name | Hex |
| --- | --- | --- | --- |
| bg0 | `#282828` | fg0 | `#fbf1c7` |
| bg1 | `#3c3836` | fg1 | `#ebdbb2` |
| bg2 | `#504945` | fg2 | `#d5c4a1` |
| bg3 | `#665c54` | fg3 | `#bdae93` |
| bg4 | `#7c6f64` | fg4 | `#a89984` |
| gray | `#928374` | red | `#fb4934` |
| green | `#b8bb26` | yellow | `#fabd2f` |
| blue | `#83a598` | purple | `#d3869b` |
| aqua | `#8ec07c` | orange | `#fe8019` |

The selected workspace and the mode badge both use full-height bar backgrounds.
The selected workspace uses the yellow accent; the mode badge uses the blue
accent. Both have separate `*_bg` and `*_fg` settings so they are easy to rice.

### Layout and sizing

- Tiling: `gap_inner`, `gap_outer`, `border_width`, `split_ratio`,
  `split_step`, `min_pane_px`
- Floating: `float_default_w`, `float_default_h`, `float_min_w`,
  `float_min_h`, `move_step`, `resize_step`
- Scrolling: `scroll_width`, `scroll_step`
- Bar: `bar_bottom`, `bar_pad_h`, `bar_pad_v`

### Commands

- `terminal`
- `launcher`
- `file_manager`
- `vol_up`, `vol_down`, `vol_mute`

### Keybinds

`keybinds` is a plain array. Add, remove, or reorder entries without changing a
size constant. Each entry is:

```cpp
{MOD | SHIFT, XK_key, Action::Something, 0}
```

Workspace actions use the final `arg`: `0` means workspace 1, `8` means
workspace 9.

## Layout behavior

- **Tiling** uses a binary split tree.
- **Floating** puts windows above tiled windows and lets you drag/resize them.
- **Scrolling** arranges tiled windows in a horizontal strip and keeps the
  focused window visible.
- **Monocle** gives every tiled window the same work area and raises the focused
  window, so switching focus also switches the visible window and keyboard
  focus.
- **Fullscreen** removes the window from the normal layout while active, so it
  does not get reset by scrolling or monocle relayouts.

## Notes

- Occupied workspaces get a small indicator at the top of their tag.
- The mode badge background fills the bar vertically, matching the selected
  workspace style.
- The bar and its underline are override-redirect windows with compositor
  bypass/dock properties.
- After changing `slwm.hpp`, rebuild with `make` and restart slwm.

## Repository

Also available at <https://codeberg.org/EliBytes/slwm>.
