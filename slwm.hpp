#pragma once

#include <X11/Xlib.h>
#include <X11/XF86keysym.h>
#include <X11/keysym.h>
#include <array>

namespace slwm_cfg {

// Workspace count and modifier masks
constexpr int WS_COUNT = 9;
constexpr unsigned int MOD = Mod4Mask;
constexpr unsigned int SHIFT = ShiftMask;
constexpr unsigned int CTRL = ControlMask;
constexpr unsigned int ALT = Mod1Mask;

// Layout modes
enum class LayoutMode { Tiling, BSP, Floating, Monocle };

// Default constants
constexpr int DEFAULT_GAP_INNER = 6;
constexpr int DEFAULT_GAP_OUTER = 6;
constexpr int DEFAULT_BORDER_WIDTH = 2;

// Theme structure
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

// Educational color palette - each color is distinct and named for easy learning
// when ricing your window manager
//
// Base/neutral colors:
inline constexpr unsigned long c_black   = 0x000000;
inline constexpr unsigned long c_white   = 0xffffff;
inline constexpr unsigned long c_dark    = 0x1e1e2e;
inline constexpr unsigned long c_darker  = 0x121212;
inline constexpr unsigned long c_gray    = 0x999999;
inline constexpr unsigned long c_light   = 0xf0f0f0;

// Accent/primary colors (distinct hues for easy identification):
inline constexpr unsigned long c_blue     = 0x3498db;
inline constexpr unsigned long c_blue2    = 0x2980b9;
inline constexpr unsigned long c_blue3    = 0x1a5c8a;
inline constexpr unsigned long c_red      = 0xe74c3c;
inline constexpr unsigned long c_red2     = 0xc0392b;
inline constexpr unsigned long c_red3     = 0x962929;
inline constexpr unsigned long c_green    = 0x2ecc71;
inline constexpr unsigned long c_green2   = 0x27ae60;
inline constexpr unsigned long c_green3   = 0x1e8449;
inline constexpr unsigned long c_purple   = 0x9b59b6;
inline constexpr unsigned long c_purple2  = 0x8e44ad;
inline constexpr unsigned long c_purple3  = 0x6c3483;
inline constexpr unsigned long c_orange   = 0xe67e22;
inline constexpr unsigned long c_orange2  = 0xd35400;
inline constexpr unsigned long c_yellow   = 0xf1c40f;

// Default theme using the educational color palette
// Colors chosen to be distinct and help users identify UI elements
inline constexpr Theme default_theme = {
    .bar_bg           = c_dark,
    .bar_mode_bg      = c_purple,
    .bar_mode_fg      = c_white,
    .bar_win_fg       = c_light,
    .bar_status_fg    = c_light,
    .bar_tag_fg       = c_gray,
    .bar_line_col     = c_blue,
    .border_focused   = c_red,
    .border_unfocused = c_darker,
};

// Workspace names "1"-"9"
inline constexpr std::array<const char*, WS_COUNT> ws_names = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9"
};

// Font and mode settings
inline constexpr const char* font = "Liberation Mono:size=10:antialias=true";
inline constexpr LayoutMode default_mode = LayoutMode::Tiling;
inline constexpr bool bar_bottom = false;
inline constexpr int bar_pad_v = 3;
inline constexpr int bar_pad_h = 8;

// Labels for bar display
inline constexpr const char* label_tiling = "[Tiling]=";
inline constexpr const char* label_bsp = "[BSP]";
inline constexpr const char* label_floating = "[Floating]";
inline constexpr const char* label_monocle = "[Monocle]";
inline constexpr const char* label_fullscreen = "[F-Screen]";
inline constexpr const char* status_default = "slwm";

// Gap and border settings
inline int gap_inner = DEFAULT_GAP_INNER;
inline int gap_outer = DEFAULT_GAP_OUTER;
inline int border_width = DEFAULT_BORDER_WIDTH;

// Split ratio settings
inline double split_ratio_default = 0.50;
inline double split_ratio = 0.50;
inline double split_ratio_step = 0.05;
inline double split_ratio_min = 0.15;
inline double split_ratio_max = 0.85;
inline int min_pane_px = 60;

// Float window settings
inline int float_move_step = 24;
inline int float_resize_step = 28;
inline int float_min_w = 120;
inline int float_min_h = 80;
inline int float_default_w = 800;
inline int float_default_h = 520;

// Terminal and app settings
inline constexpr const char* terminal = "xterm";
inline constexpr const char* launcher = "dmenu_run";
inline constexpr const char* browser = "librewolf";
inline constexpr const char* vol_up = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%+";
inline constexpr const char* vol_down = "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-";
inline constexpr const char* vol_mute = "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle";

// Action enum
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

// Keybind structure
struct KeyBind {
    unsigned int mods;
    KeySym sym;
    Action action;
    int arg_int = 0;
    const char* cmd = nullptr;
};

// Default space action
inline Action space_action = Action::ToggleTileFloat;

// Keybinds array - all keyboard-based
inline const KeyBind keybinds[] = {
    // Multimedia keys (no mod)
    { 0, XF86XK_AudioRaiseVolume, Action::VolUp },
    { 0, XF86XK_AudioLowerVolume, Action::VolDown },
    { 0, XF86XK_AudioMute, Action::VolMute },

    // Mod + key bindings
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

    // Ctrl + key bindings for power users
    { MOD | CTRL, XK_Right, Action::ResizeWider },
    { MOD | CTRL, XK_Left, Action::ResizeNarrower },
    { MOD | CTRL, XK_Down, Action::ResizeTaller },
    { MOD | CTRL, XK_Up, Action::ResizeShorter },
};

}  // namespace slwm_cfg