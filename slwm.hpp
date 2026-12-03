#pragma once

#include <X11/Xlib.h>
#include <X11/XF86keysym.h>
#include <X11/keysym.h>

#include <array>

namespace slwm_cfg {

constexpr int WS_COUNT = 9;
constexpr unsigned int MOD = Mod4Mask;
constexpr unsigned int SHIFT = ShiftMask;
constexpr unsigned int CTRL = ControlMask;
constexpr unsigned int ALT = Mod1Mask;

enum class LayoutMode { Tiling, Floating, Monocle };

constexpr int DEFAULT_GAP_INNER = 6;
constexpr int DEFAULT_GAP_OUTER = 8;
constexpr int DEFAULT_BORDER_WIDTH = 2;

struct Theme {
    unsigned long bar_bg;
    unsigned long bar_mode_bg;
    unsigned long bar_mode_fg;
    unsigned long bar_win_fg;
    unsigned long bar_status_fg;
    unsigned long bar_tag_fg;
    unsigned long bar_line_col;
    unsigned long border_focused;
    unsigned long border_unfocused;
};

inline Theme default_theme = {
    .bar_bg           = 0x2196f3,
    .bar_mode_bg      = 0xffffff,
    .bar_mode_fg      = 0x2196f3,
    .bar_win_fg       = 0xffffff,
    .bar_status_fg    = 0xded3fc,
    .bar_tag_fg       = 0xbca4f5,
    .bar_line_col     = 0xffffff,
    .border_focused   = 0xffffff,
    .border_unfocused = 0xbca4f5,
};

inline const std::array<const char*, WS_COUNT> ws_names = {
    "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"
};

inline const char* font = "Liberation Mono:style=Bold:size=10";

inline LayoutMode default_mode = LayoutMode::Tiling;
inline bool bar_bottom = false;
inline int bar_pad_v = 2;
inline int bar_pad_h = 8;

inline const char* label_tiling = "[Tiling]";
inline const char* label_floating = "[Floating]";
inline const char* label_monocle = "[Monocle]";
inline const char* label_fullscreen = "[F-Screen]";
inline const char* status_default = "slwm";

inline int gap_inner = DEFAULT_GAP_INNER;
inline int gap_outer = DEFAULT_GAP_OUTER;
inline int border_width = DEFAULT_BORDER_WIDTH;

inline double split_ratio = 0.5;
inline int min_pane_px = 80;

inline int float_move_step = 28;
inline int float_min_w = 120;
inline int float_min_h = 90;
inline int float_default_w = 800;
inline int float_default_h = 520;

inline const char* terminal = "xterm";
inline const char* launcher = "dmenu_run -i -p 'Search: ' -fn 'Liberation Mono:style=Bold:size=11' -nb '#2196f3' -nf '#ffffff' -sb '#ffffff' -sf '#2196f3'";
inline const char* browser = "librewolf";
inline const char* vol_up = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+";
inline const char* vol_down = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-";
inline const char* vol_mute = "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle";

enum class Action {
    ActNone,
    SpawnTerminal,
    SpawnLauncher,
    SpawnCustom,
    CloseWindow,
    ResetDefaults,
    QuitWM,
    PrevWorkspace,
    WorkspaceSwitch,
    WorkspaceMove,
    ToggleFullscreen,
    ToggleMonocle,
    ToggleTileFloat,
    ToggleBar,
    ModeCycle,
    FocusNext,
    FocusPrev,
    FocusLeft,
    FocusRight,
    FocusUp,
    FocusDown,
    SwapLeft,
    SwapRight,
    SwapUp,
    SwapDown,
    ResizeWider,
    ResizeNarrower,
    ResizeTaller,
    ResizeShorter,
    VolUp,
    VolDown,
    VolMute
};

struct KeyBind {
    unsigned int mods;
    KeySym sym;
    Action action;
    int arg_int = 0;
    const char* cmd = nullptr;
};

inline Action space_action = Action::ToggleTileFloat;

inline const KeyBind keybinds[] = {
    { 0, XF86XK_AudioRaiseVolume, Action::VolUp },
    { 0, XF86XK_AudioLowerVolume, Action::VolDown },
    { 0, XF86XK_AudioMute, Action::VolMute },

    { MOD, XK_Return, Action::SpawnTerminal },
    { MOD, XK_s, Action::SpawnLauncher },
    { MOD, XK_w, Action::SpawnCustom, 0, browser },
    { MOD | SHIFT, XK_q, Action::CloseWindow },
    { MOD | SHIFT, XK_r, Action::ResetDefaults },
    { MOD | SHIFT, XK_e, Action::QuitWM },

    { MOD, XK_j, Action::FocusNext },
    { MOD, XK_k, Action::FocusPrev },
    { MOD, XK_Left, Action::FocusLeft },
    { MOD, XK_Right, Action::FocusRight },
    { MOD, XK_Up, Action::FocusUp },
    { MOD, XK_Down, Action::FocusDown },

    { MOD | SHIFT, XK_Left, Action::SwapLeft },
    { MOD | SHIFT, XK_Right, Action::SwapRight },
    { MOD | SHIFT, XK_Up, Action::SwapUp },
    { MOD | SHIFT, XK_Down, Action::SwapDown },

    { MOD, XK_Tab, Action::PrevWorkspace },
    { MOD, XK_1, Action::WorkspaceSwitch, 0 },
    { MOD, XK_2, Action::WorkspaceSwitch, 1 },
    { MOD, XK_3, Action::WorkspaceSwitch, 2 },
    { MOD, XK_4, Action::WorkspaceSwitch, 3 },
    { MOD, XK_5, Action::WorkspaceSwitch, 4 },
    { MOD, XK_6, Action::WorkspaceSwitch, 5 },
    { MOD, XK_7, Action::WorkspaceSwitch, 6 },
    { MOD, XK_8, Action::WorkspaceSwitch, 7 },
    { MOD, XK_9, Action::WorkspaceSwitch, 8 },

    { MOD | SHIFT, XK_1, Action::WorkspaceMove, 0 },
    { MOD | SHIFT, XK_2, Action::WorkspaceMove, 1 },
    { MOD | SHIFT, XK_3, Action::WorkspaceMove, 2 },
    { MOD | SHIFT, XK_4, Action::WorkspaceMove, 3 },
    { MOD | SHIFT, XK_5, Action::WorkspaceMove, 4 },
    { MOD | SHIFT, XK_6, Action::WorkspaceMove, 5 },
    { MOD | SHIFT, XK_7, Action::WorkspaceMove, 6 },
    { MOD | SHIFT, XK_8, Action::WorkspaceMove, 7 },
    { MOD | SHIFT, XK_9, Action::WorkspaceMove, 8 },

    { MOD, XK_space, space_action },
    { MOD, XK_f, Action::ToggleFullscreen },
    { MOD, XK_b, Action::ToggleBar },
    { MOD, XK_m, Action::ModeCycle },

    { MOD | CTRL, XK_Right, Action::ResizeWider },
    { MOD | CTRL, XK_Left, Action::ResizeNarrower },
    { MOD | CTRL, XK_Down, Action::ResizeTaller },
    { MOD | CTRL, XK_Up, Action::ResizeShorter },
};

}
