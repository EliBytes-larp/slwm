# slwm

A small X11 window manager written in C++ with Xlib + Xft. Configured entirely through `slwm.hpp`: edit a value, run `make`, restart.

## Install

```sh
git clone https://github.com/EliBytes-larp/slwm.git
cd slwm
make
sudo make clean install
```

Dependencies: `g++`, `make`, and the X11, Xft, and fontconfig development headers.

The Makefile also supports `make clean`, `make install PREFIX=/usr`, and `make uninstall`.

## Run

Add to `~/.xinitrc`:

```sh
exec slwm
```

Optional bar text via `xsetroot -name "..."` using a `MOD + s` launcher, `xterm` terminal, and `pcmanfm` file manager by default.

## Keybinds

`MOD` is Super/Windows (`Mod4`).

| Key | Action |
| --- | --- |
| `MOD + Return` | Terminal |
| `MOD + s` | Launcher |
| `MOD + e` | File manager |
| `MOD + Shift + q` | Close window |
| `MOD + Shift + e` | Quit slwm |
| `MOD + b` | Toggle bar |
| `MOD + f` | Toggle fullscreen |
| `MOD + Space` | Toggle floating |
| `MOD + Shift + Space` | Cycle layout |
| `MOD + m` | Monocle layout |
| `MOD + Arrows` | Focus |
| `MOD + Shift + Arrows` | Move window |
| `MOD + Ctrl/Alt + Arrows` | Resize |
| `MOD + 1..9` | Switch workspace |
| `MOD + Shift + 1..9` | Move window to workspace |
| `Volume Up/Down/Mute` | Volume (`wpctl`) |

Mouse: `MOD + Left` drag moves a floating window, `MOD + Right` drag resizes it, plain click focuses and passes through.

## Configuration

Everything lives in `slwm.hpp`:

```cpp
constexpr const char* font = "";
constexpr const char* bar_bg = "#282828";
constexpr const char* terminal = "xterm";
```

Layouts are tiling, floating, scrolling, and monocle, each workspace remembering its own mode. Rebuild with `make` after editing.

Also mirrored at <https://codeberg.org/EliBytes/slwm>.
