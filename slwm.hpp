#pragma once

#include <X11/Xlib.h>
#include <X11/XF86keysym.h>
#include <X11/keysym.h>

namespace slwm_cfg {

// Layouts
enum class LayoutMode { Tiling, Floating, Scrolling, Monocle };

// Actions
enum class Action {
    SpawnTerminal, SpawnLauncher, SpawnFileManager, CloseWindow, QuitWM,
    WorkspaceSwitch, WorkspaceMove, ToggleBar, ToggleFloat, ToggleFullscreen,
    ModeCycle, ModeMonocle,
    FocusLeft, FocusRight, FocusUp, FocusDown,
    MoveLeft, MoveRight, MoveUp, MoveDown,
    ResizeWider, ResizeNarrower, ResizeTaller, ResizeShorter,
    VolumeUp, VolumeDown, VolumeMute
};

// Keybind
struct KeyBind {
    unsigned int mods;
    KeySym sym;
    Action action;
    int arg = 0;
};

// Workspaces
constexpr int WS_COUNT = 9;
constexpr LayoutMode default_mode = LayoutMode::Tiling;
constexpr const char* ws_names[WS_COUNT] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};

// Gaps and borders
constexpr int gap_inner = 8;
constexpr int gap_outer = 16;
constexpr int border_width = 2;
constexpr double split_ratio = 0.5;
constexpr double split_step = 0.05;
constexpr int min_pane_px = 64;

// Floating
constexpr int float_default_w = 720;
constexpr int float_default_h = 460;
constexpr int float_min_w = 120;
constexpr int float_min_h = 80;
constexpr int move_step = 24;
constexpr int resize_step = 28;

// Scrolling
constexpr double scroll_width = 0.5;
constexpr double scroll_step = 0.15;

// Modifiers
constexpr unsigned int MOD = Mod4Mask;
constexpr unsigned int SHIFT = ShiftMask;
constexpr unsigned int CTRL = ControlMask;
constexpr unsigned int ALT = Mod1Mask;

// Global font ("" = inherits the system font)
constexpr const char* font = "";

// Commands
constexpr const char* terminal = "xterm";
constexpr const char* launcher = "dmenu_run";
constexpr const char* file_manager = "pcmanfm";
constexpr const char* vol_up = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+";
constexpr const char* vol_down = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-";
constexpr const char* vol_mute = "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle";

// Bar
constexpr bool bar_bottom = false;
constexpr int bar_pad_h = 12;
constexpr int bar_pad_v = 4;

// Mode symbols
constexpr const char* symbol_tiling = "[#]";
constexpr const char* symbol_floating = "[~]";
constexpr const char* symbol_scrolling = "[+]";
constexpr const char* symbol_monocle = "[=]";

// Colors ("#RRGGBB")
constexpr const char* bar_bg = "#1d2021";
constexpr const char* bar_fg = "#ebdbb2";
constexpr const char* bar_tag_fg = "#928374";
constexpr const char* bar_line = "#3c3836";
constexpr const char* bar_active_bg = "#fabd2f";
constexpr const char* bar_active_fg = "#1d2021";
constexpr const char* bar_mode_bg = "#83a598";
constexpr const char* bar_mode_fg = "#1d2021";
constexpr const char* bar_underline = "#ebdbb2";
constexpr const char* border_focused = "#ebdbb2";
constexpr const char* border_unfocused = "#3c3836";

// Keybinds
constexpr KeyBind keybinds[] = {
    {MOD, XK_Return, Action::SpawnTerminal,    0},
    {MOD, XK_s, Action::SpawnLauncher,         0},
    {MOD, XK_w, Action::SpawnFileManager,      0},

    {MOD | SHIFT, XK_q, Action::CloseWindow,   0},
    {MOD | SHIFT, XK_e, Action::QuitWM,        0},

    {MOD, XK_b, Action::ToggleBar,             0},
    {MOD, XK_f, Action::ToggleFullscreen,      0},
    {MOD, XK_space, Action::ToggleFloat,       0},
    {MOD | SHIFT, XK_space, Action::ModeCycle, 0},
    {MOD, XK_m, Action::ModeMonocle,           0},

    {MOD, XK_Left, Action::FocusLeft,          0},
    {MOD, XK_Right, Action::FocusRight,        0},
    {MOD, XK_Up, Action::FocusUp,              0},
    {MOD, XK_Down, Action::FocusDown,          0},

    {MOD | SHIFT, XK_Left, Action::MoveLeft,   0},
    {MOD | SHIFT, XK_Right, Action::MoveRight, 0},
    {MOD | SHIFT, XK_Up, Action::MoveUp,       0},
    {MOD | SHIFT, XK_Down, Action::MoveDown,   0},

    {MOD | CTRL, XK_Left, Action::ResizeNarrower, 0},
    {MOD | CTRL, XK_Right, Action::ResizeWider,   0},
    {MOD | CTRL, XK_Up, Action::ResizeShorter,    0},
    {MOD | CTRL, XK_Down, Action::ResizeTaller,   0},

    {MOD | ALT, XK_Left, Action::ResizeNarrower,  0},
    {MOD | ALT, XK_Right, Action::ResizeWider,    0},
    {MOD | ALT, XK_Up, Action::ResizeShorter,     0},
    {MOD | ALT, XK_Down, Action::ResizeTaller,    0},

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
