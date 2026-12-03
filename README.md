# slwm

slwm - Super Lightweight Window Manager is a Minimal, lightweight X11 window manager written in C++; (Xlib/Xft). Single source file (`slwm.cpp`) + single header (`slwm.hpp`), no runtime config parser.

## Layouts

- **Tiling** ([Tiling]=): Default tiling mode with master/stack area. 4 windows automatically tile in a 2x2 grid.
- **BSP** ([BSP]): Binary Space Partitioning tiling. 4 windows automatically tile in a 2x2 grid with the same gap settings as tiling mode.
- **Floating** ([Floating]): Free-floating windows with resize support.
- **Monocle** ([Monocle]): Fullscreen windows filling the screen, one at a time.

**Mode cycle:** `Tiling → BSP → Floating → Monocle → Tiling` (via `MOD + m`)

## 2x2 Grid Tiling

When you have exactly 4 tiled windows, they automatically arrange in a 2x2 grid layout. The gap between windows is controlled by `gap_inner` config (default 6px). This works in both Tiling and BSP modes.

## Keybinds

`MOD` = Super (Mod4Mask)

### Multimedia (no mod required)
| Key | Action |
| :--- | :--- |
| `XF86AudioUp` | Volume up |
| `XF86AudioDown` | Volume down |
| `XF86AudioMute` | Volume mute |

### Mod + key
| Key | Action |
| :--- | :--- |
| `MOD + Return` | Terminal |
| `MOD + s` | Launcher |
| `MOD + w` | Browser |
| `MOD + Shift + q` | Close window |
| `MOD + Shift + r` | Reset gaps/borders/layout |
| `MOD + Shift + e` | Quit |

### Focus & Arrange
| Key | Action |
| :--- | :--- |
| `MOD + j/k` | Focus next/previous window |
| `MOD + Arrows` | Focus by direction (left/right/up/down) |
| `MOD + Shift + Arrows` | Swap/move window by direction |
| `MOD + Tab` | Previous workspace |

### Workspaces
| Key | Action |
| :--- | :--- |
| `MOD + 1..9` | Switch workspace |
| `MOD + Shift + 1..9` | Send window to workspace |

### Layout & Mode
| Key | Action |
| :--- | :--- |
| `MOD + space` | Toggle tile/float (configurable via `space_action`) |
| `MOD + f` | Toggle fullscreen |
| `MOD + b` | Toggle bar visibility |
| `MOD + m` | Cycle layout (Tiling/Floating/BSP/Monocle) |

### Resize (Power Users with Ctrl/Alt)
| Key | Action |
| :--- | :--- |
| `MOD + Ctrl + Arrows` | Resize floating/tiling window |
| `MOD + Ctrl + Right` | Wider |
| `MOD + Ctrl + Left` | Narrower |
| `MOD + Ctrl + Down` | Taller |
| `MOD + Ctrl + Up` | Shorter |
| `MOD + Alt + Up` | Taller |
| `MOD + Alt + Down` | Shorter |

### Volume (no mod)
| Key | Action |
| :--- | :--- |
| `XF86AudioUp` | Volume up |
| `XF86AudioDown` | Volume down |
| `XF86AudioMute` | Volume mute |

## Configuration

Edit `slwm.hpp` and recompile. Key defaults:

- **Terminal:** `xterm`
- **Launcher:** `dmenu_run`
- **Browser:** `librewolf`
- **Volume:** `wpctl`
- **Font:** `Liberation Mono:size=10:antialias=true`
- **Bar position:** `bar_bottom = false` (set `true` for bottom)
- **Gap inner:** 6 (also used for 2x2 grid spacing)
- **Gap outer:** 6
- **Border width:** 2

**Educational color palette** (all colors named for easy ricing):

| Color | Hex | Used for |
| :--- | :--- | :--- |
| `c_dark` | 0x1e1e2e | Main background |
| `c_darker` | 0x121212 | Even darker areas |
| `c_gray` | 0x999999 | Inactive workspace tags |
| `c_light` | 0xf0f0f0 | Window titles/text |
| `c_blue` | 0x3498db | Separator line accent |
| `c_red` | 0xe74c3c | Focused window border |
| `c_purple` | 0x9b59b6 | Mode tag background |
| `c_orange` | 0xe67e22 | Alternative accent |
| `c_yellow` | 0xf1c40f | Alternative accent |
| `c_green` | 0x2ecc71 | Alternative accent |

## Build & Install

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

## Notes

- Status text comes from the root window name (`xsetroot -n "..."`).
- Fullscreen windows are borderless, raised above the bar, and exempt from the click-focus sync grab for better game/input behavior.
- Floating resize is available by mouse (`MOD + Right-drag`) and keyboard (`MOD + Ctrl + Arrows`) for floating windows.
- The bar mode label reflects the focused window state (`[Tiling]`, `[BSP]`, `[Floating]`, `[Monocle]`).
- Occupied non-current workspaces show a top indicator line across the workspace tag.
- 2x2 grid tiling activates automatically when 4 tiled windows are open.

## Preview

![Screenshot](sc.jpg)

## Getting the WM

You can obtain the source from the git repository:

```sh
# GitHub
git clone https://github.com/EliBytes-larp/slwm.git

# Or Codeberg (first release location)
git clone https://codeberg.org/EliBytes/slwm.git
```

Then build and install:

```sh
make            # build and install to $(PREFIX)/bin
make clean      # remove built files
make slwm       # build ./slwm only
```

single command : `(sudo make && sudo make clean install)` to build.

After building, add `exec slwm` to your `~/.xinitrc` and log out/in to start slwm.