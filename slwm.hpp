#pragma once
#include <X11/Xlib.h>
#include <X11/XF86keysym.h>
#include <X11/keysym.h>

namespace slwm_cfg {

// layouts
enum class LayoutMode { Tiling, Floating, Scrolling, Monocle };

// actions (referenced by the keybinds at the bottom)
enum class Action {
    SpawnTerminal, SpawnLauncher, SpawnFileManager, CloseWindow, QuitWM,
    WorkspaceSwitch, WorkspaceMove, ToggleBar, ToggleFloat, ToggleFullscreen,
    ModeCycle, ModeMonocle,
    FocusLeft, FocusRight, FocusUp, FocusDown,
    MoveLeft, MoveRight, MoveUp, MoveDown,
    ResizeWider, ResizeNarrower, ResizeTaller, ResizeShorter,
    VolumeUp, VolumeDown, VolumeMute
};

// a keybind entry: modifiers + keysym -> action (+ arg, e.g. workspace number)
struct KeyBind {
    unsigned int mods;
    KeySym sym;
    Action action;
    int arg = 0;
};

// workspaces
constexpr int WS_COUNT = 9;
constexpr LayoutMode default_mode = LayoutMode::Tiling;

// layout cycle order (MOD + Shift + Space, or clicking the mode label)
// reorder these entries to change how cycling goes
// (a layout missing here is simply not cycled to)
constexpr LayoutMode mode_cycle[] = {
    LayoutMode::Monocle,
    LayoutMode::Floating,
    LayoutMode::Scrolling,
    LayoutMode::Tiling,
};
constexpr int mode_cycle_count = static_cast<int>(sizeof(mode_cycle) / sizeof(mode_cycle[0]));
static_assert(mode_cycle_count > 0, "mode_cycle must contain at least one layout");

//Workspace names (for Aesthetics)
constexpr const char* ws_names[WS_COUNT] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};

// gaps and tiling
constexpr int gap_inner = 4;
constexpr int gap_outer = 8;
constexpr int border_width = 2;
constexpr double split_ratio = 0.5;
constexpr double split_step = 0.05;
constexpr int min_pane_px = 64;

// floating (size for new floats, minimums, keyboard move/resize steps)
constexpr int float_default_w = 720;
constexpr int float_default_h = 460;
constexpr int float_min_w = 120;
constexpr int float_min_h = 80;
constexpr int move_step = 25;
constexpr int resize_step = 15;

// scrolling (column width as a fraction of the screen, resize step)
constexpr double scroll_width = 0.5;
constexpr double scroll_step = 0.05;

// modifiers
constexpr unsigned int MOD = Mod4Mask;
constexpr unsigned int SHIFT = ShiftMask;
constexpr unsigned int CTRL = ControlMask;
constexpr unsigned int ALT = Mod1Mask;

// font ("" = system font)
constexpr const char* font = "JetBrainsMono Nerd Font:style=Bold:size=10";

// commands
constexpr const char* terminal = "xterm";
constexpr const char* launcher = "dmenu_run -i";
constexpr const char* file_manager = "pcmanfm";
constexpr const char* vol_up = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+";
constexpr const char* vol_down = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-";
constexpr const char* vol_mute = "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle";

// bar
constexpr bool bar_bottom = false;
constexpr int bar_pad_h = 6;
constexpr int bar_pad_v = 2;
constexpr const char* bar_status_fallback = "slwm";

// layout symbols shown in the bar
constexpr const char* symbol_tiling = "(#)";
constexpr const char* symbol_floating = "(~)";
constexpr const char* symbol_scrolling = "(+)";
constexpr const char* symbol_monocle = "(=)";

// colors ("#RRGGBB")
constexpr const char* bar_bg = "#06283d";            // bar background
constexpr const char* bar_fg = "#e0f7fa";            // occupied tag text, focused title, status text (right)
constexpr const char* bar_tag_fg = "#67e8f9";        // empty workspace tag text
constexpr const char* bar_line = "#0e7490";          // vertical separator after the tags
constexpr const char* bar_active_bg = "#ec4899";     // current tag background (+ strip on occupied tags)
constexpr const char* bar_active_fg = "#f0fdfa";     // current tag text
constexpr const char* bar_mode_bg = "#0284c7";       // layout label background
constexpr const char* bar_mode_fg = "#a7f3d0";       // layout label text
constexpr const char* bar_underline = "#facc15";     // 1px line along the bar (its own window)
constexpr const char* border_focused = "#22d3ee";    // focused window border
constexpr const char* border_unfocused = "#0e7490";  // other windows' borders

// keybinds
constexpr KeyBind keybinds[] = {
    {MOD, XK_Return, Action::SpawnTerminal, 0},
    {MOD, XK_s, Action::SpawnLauncher,      0},
    {MOD, XK_w, Action::SpawnFileManager,   0},

    {MOD | SHIFT, XK_q, Action::CloseWindow, 0},
    {MOD | SHIFT, XK_e, Action::QuitWM,      0},

    {MOD, XK_b, Action::ToggleBar,             0},
    {MOD, XK_f, Action::ToggleFullscreen,      0},
    {MOD, XK_space, Action::ToggleFloat,       0},
    {MOD | SHIFT, XK_space, Action::ModeCycle, 0},
    {MOD, XK_m, Action::ModeMonocle,           0},

    {MOD, XK_Left, Action::FocusLeft,   0},
    {MOD, XK_Right, Action::FocusRight, 0},
    {MOD, XK_Up, Action::FocusUp,       0},
    {MOD, XK_Down, Action::FocusDown,   0},

    {MOD | SHIFT, XK_Left, Action::MoveLeft,   0},
    {MOD | SHIFT, XK_Right, Action::MoveRight, 0},
    {MOD | SHIFT, XK_Up, Action::MoveUp,       0},
    {MOD | SHIFT, XK_Down, Action::MoveDown,   0},

    {MOD | CTRL, XK_Left, Action::ResizeNarrower, 0},
    {MOD | CTRL, XK_Right, Action::ResizeWider,   0},
    {MOD | CTRL, XK_Up, Action::ResizeShorter,    0},
    {MOD | CTRL, XK_Down, Action::ResizeTaller,   0},

    {MOD | ALT, XK_Left, Action::ResizeNarrower, 0},
    {MOD | ALT, XK_Right, Action::ResizeWider,   0},
    {MOD | ALT, XK_Up, Action::ResizeShorter,    0},
    {MOD | ALT, XK_Down, Action::ResizeTaller,   0},

    {0, XF86XK_AudioRaiseVolume, Action::VolumeUp,   0},
    {0, XF86XK_AudioLowerVolume, Action::VolumeDown, 0},
    {0, XF86XK_AudioMute, Action::VolumeMute,        0},

    {MOD, XK_1, Action::WorkspaceSwitch, 0},
    {MOD, XK_2, Action::WorkspaceSwitch, 1},
    {MOD, XK_3, Action::WorkspaceSwitch, 2},
    {MOD, XK_4, Action::WorkspaceSwitch, 3},
    {MOD, XK_5, Action::WorkspaceSwitch, 4},
    {MOD, XK_6, Action::WorkspaceSwitch, 5},
    {MOD, XK_7, Action::WorkspaceSwitch, 6},
    {MOD, XK_8, Action::WorkspaceSwitch, 7},
    {MOD, XK_9, Action::WorkspaceSwitch, 8},

    {MOD | SHIFT, XK_1, Action::WorkspaceMove, 0},
    {MOD | SHIFT, XK_2, Action::WorkspaceMove, 1},
    {MOD | SHIFT, XK_3, Action::WorkspaceMove, 2},
    {MOD | SHIFT, XK_4, Action::WorkspaceMove, 3},
    {MOD | SHIFT, XK_5, Action::WorkspaceMove, 4},
    {MOD | SHIFT, XK_6, Action::WorkspaceMove, 5},
    {MOD | SHIFT, XK_7, Action::WorkspaceMove, 6},
    {MOD | SHIFT, XK_8, Action::WorkspaceMove, 7},
    {MOD | SHIFT, XK_9, Action::WorkspaceMove, 8},
};

}
