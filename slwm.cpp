// slwm - a small X11 window manager. All configuration lives in slwm.hpp.
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/Xlib.h>
#include <X11/Xproto.h>
#include <X11/Xresource.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <fontconfig/fontconfig.h>

#include "slwm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <csignal>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

struct Rect { int x = 0, y = 0, w = 0, h = 0; };

struct Client {
    Window win = None;
    Rect r{};
    Rect fs_saved{};
    std::string title;
    bool floating = false;
    bool fullscreen = false;
    int unmap_skip = 0;
};

struct Loc {
    int ws = -1, idx = -1;
    explicit operator bool() const { return ws >= 0 && idx >= 0; }
};

// ignore lock/numlock-style modifiers in key/button state, so binds always match
unsigned int clean_mods(unsigned int s) {
    return s & ~(LockMask | Mod2Mask | Mod3Mask | Mod5Mask);
}

// parse "#RRGGBB" into 0xRRGGBB
constexpr unsigned long hex_rgb(const char* s) {
    unsigned long v = 0;
    for (int i = 1; i < 7; ++i) {
        const char c = s[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
        v = (v << 4) | static_cast<unsigned long>(d);
    }
    return v;
}

constexpr unsigned int lock_masks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};

// run a shell command in its own session (the WM itself ignores SIGCHLD)
void run_cmd(const char* cmd) {
    if (!cmd || !*cmd) return;
    if (fork() == 0) {
        std::signal(SIGCHLD, SIG_DFL);
        setsid();
        execl("/bin/sh", "sh", "-c", cmd, nullptr);
        _exit(127);
    }
}

class WM {
public:
    explicit WM(Display* d)
        : dpy(d), root(DefaultRootWindow(d)), scr(DefaultScreen(d)),
          sw(DisplayWidth(d, scr)), sh(DisplayHeight(d, scr)) {
        ws_mode.fill(slwm_cfg::default_mode);
        ws_ratio.fill(slwm_cfg::split_ratio);
        ws_scroll_ratio.fill(std::clamp(slwm_cfg::scroll_width, 0.1, 1.0));
        focus.fill(-1);
        scroll_x.fill(0);
    }

    ~WM() {
        free_bar_colors();
        if (xft_draw) XftDrawDestroy(xft_draw);
        if (bar_pm != None) XFreePixmap(dpy, bar_pm);
        if (xft_font) XftFontClose(dpy, xft_font);
        if (bar_gc != None) XFreeGC(dpy, bar_gc);
        if (bar_line_win != None) XDestroyWindow(dpy, bar_line_win);
        if (bar_win != None) XDestroyWindow(dpy, bar_win);
        if (cursor != None) XFreeCursor(dpy, cursor);
        if (wm_check != None) XDestroyWindow(dpy, wm_check);
    }

    WM(const WM&) = delete;
    WM& operator=(const WM&) = delete;

    bool setup() {
        std::signal(SIGCHLD, SIG_IGN);
        wm_del = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
        wm_protos = XInternAtom(dpy, "WM_PROTOCOLS", False);
        wm_take_focus = XInternAtom(dpy, "WM_TAKE_FOCUS", False);
        wm_state = XInternAtom(dpy, "WM_STATE", False);
        net_name = XInternAtom(dpy, "_NET_WM_NAME", False);

        // becoming the WM: selecting SubstructureRedirect fails (BadAccess) if one is already running
        XSetErrorHandler(&WM::xerr);
        XSelectInput(dpy, root, SubstructureRedirectMask | SubstructureNotifyMask | StructureNotifyMask | PropertyChangeMask);
        XSync(dpy, False);
        if (bad_wm) return false;

        cursor = XCreateFontCursor(dpy, XC_left_ptr);
        if (cursor == None) cursor = XCreateFontCursor(dpy, XC_arrow);
        if (cursor != None) XDefineCursor(dpy, root, cursor);
        setup_ewmh();
        init_bar();
        grab_keys();
        scan_existing();
        rearrange(false);
        return true;
    }

    void loop() {
        XEvent ev;
        while (alive) {
            XNextEvent(dpy, &ev);
            dispatch(ev);
            while (XPending(dpy) > 0) {
                XNextEvent(dpy, &ev);
                dispatch(ev);
            }
            XFlush(dpy);
        }
        teardown_ewmh();
    }

private:
    static inline bool bad_wm = false;
    static int xerr(Display*, XErrorEvent* e) {
        if (e->error_code == BadAccess && e->request_code == X_ChangeWindowAttributes) {
            bad_wm = true;
            return 0;
        }
        return 0;
    }

    Display* dpy;
    Window root;
    int scr, sw, sh;
    Cursor cursor = None;
    Atom wm_del = None, wm_protos = None, wm_take_focus = None, wm_state = None, net_name = None;
    Atom net_check = None;

    Window wm_check = None;
    Window bar_win = None;
    Window bar_line_win = None;
    Pixmap bar_pm = None;
    GC bar_gc = None;
    XftFont* xft_font = nullptr;
    XftDraw* xft_draw = nullptr;
    XftColor col_bg{}, col_act_bg{}, col_act_fg{}, col_fg{}, col_tag{}, col_line{}, col_mode_bg{}, col_mode_fg{};
    int bar_h = 20;
    int mode_x = 0;
    int mode_w = 0;
    bool bar_visible = true;
    bool alive = true;
    std::string status_text;

    std::array<slwm_cfg::LayoutMode, slwm_cfg::WS_COUNT> ws_mode{};
    std::array<double, slwm_cfg::WS_COUNT> ws_ratio{};
    std::array<double, slwm_cfg::WS_COUNT> ws_scroll_ratio{};
    int ws = 0;
    std::array<std::vector<Client>, slwm_cfg::WS_COUNT> clients;
    std::array<int, slwm_cfg::WS_COUNT> focus{};
    std::array<int, slwm_cfg::WS_COUNT> scroll_x{};

    unsigned long px(const char* s) const {
        const unsigned long c = hex_rgb(s);
        return DefaultDepth(dpy, scr) == 32 ? (0xFF000000u | c) : c;
    }

    XftColor mkcol(const char* s) {
        const unsigned long c = hex_rgb(s);
        XRenderColor rc{};
        rc.red = static_cast<unsigned short>(((c >> 16) & 0xff) * 257);
        rc.green = static_cast<unsigned short>(((c >> 8) & 0xff) * 257);
        rc.blue = static_cast<unsigned short>((c & 0xff) * 257);
        rc.alpha = 0xffff;
        XftColor col{};
        XftColorAllocValue(dpy, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr), &rc, &col);
        return col;
    }

    void free_bar_colors() {
        if (!xft_font) return;
        XftColor* cols[] = {&col_bg, &col_act_bg, &col_act_fg, &col_fg,
                            &col_tag, &col_line, &col_mode_bg, &col_mode_fg};
        for (XftColor* c : cols) XftColorFree(dpy, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr), c);
    }

    int tw(const std::string& s) const {
        if (s.empty()) return 0;
        if (xft_font) {
            XGlyphInfo e{};
            XftTextExtentsUtf8(dpy, xft_font, reinterpret_cast<const FcChar8*>(s.c_str()), static_cast<int>(s.size()), &e);
            return e.xOff;
        }
        return static_cast<int>(s.size()) * 8;
    }

    int tag_width(int i) const {
        return tw(slwm_cfg::ws_names[i]) + 2 * std::max(4, slwm_cfg::bar_pad_h);
    }

    void tx(const std::string& s, XftColor* col, const char* gpx, int x, int y) {
        if (s.empty()) return;
        if (xft_draw && xft_font && col) {
            XftDrawStringUtf8(xft_draw, col, xft_font, x, y, reinterpret_cast<const FcChar8*>(s.c_str()), static_cast<int>(s.size()));
        } else {
            XSetForeground(dpy, bar_gc, px(gpx));
            XDrawString(dpy, bar_pm, bar_gc, x, y, s.c_str(), static_cast<int>(s.size()));
        }
    }

    int bar_y() const { return slwm_cfg::bar_bottom ? std::max(0, sh - bar_h) : 0; }
    int bar_line_y() const { return slwm_cfg::bar_bottom ? std::max(0, bar_y() - 1) : bar_h; }
    int top_off() const { return (bar_visible && !slwm_cfg::bar_bottom) ? bar_h + 1 : 0; }
    int bot_off() const { return (bar_visible && slwm_cfg::bar_bottom) ? bar_h + 1 : 0; }

    // font fallback chain: config font -> Xft.font resource -> fontconfig sans-serif -> fixed
    XftFont* open_system_font() {
        if (slwm_cfg::font && *slwm_cfg::font) {
            if (XftFont* f = XftFontOpenName(dpy, scr, slwm_cfg::font)) return f;
        }

        if (const char* rms = XResourceManagerString(dpy)) {
            XrmInitialize();
            XrmDatabase db = XrmGetStringDatabase(rms);
            if (db) {
                const char* names[] = {"Xft.font", "slwm.font"};
                const char* classes[] = {"Xft.Font", "Slwm.Font"};
                for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
                    char* type = nullptr;
                    XrmValue val{};
                    if (!XrmGetResource(db, names[i], classes[i], &type, &val) || !val.addr || val.size == 0) continue;
                    std::string name(val.addr, val.size);
                    const size_t nul = name.find('\0');
                    if (nul != std::string::npos) name.resize(nul);
                    if (name.empty()) continue;
                    if (XftFont* f = XftFontOpenName(dpy, scr, name.c_str())) {
                        XrmDestroyDatabase(db);
                        return f;
                    }
                }
                XrmDestroyDatabase(db);
            }
        }

        FcPattern* pat = FcNameParse(reinterpret_cast<const FcChar8*>("sans-serif:size=10"));
        if (pat) {
            FcConfigSubstitute(nullptr, pat, FcMatchPattern);
            FcDefaultSubstitute(pat);
            FcResult result = FcResultNoMatch;
            FcPattern* match = FcFontMatch(nullptr, pat, &result);
            FcPatternDestroy(pat);
            if (match) {
                if (XftFont* f = XftFontOpenPattern(dpy, match)) return f;
                FcPatternDestroy(match);
            }
        }

        const char* names[] = {"sans-serif:size=10", "monospace:size=10", "fixed"};
        for (const char* name : names) {
            if (XftFont* f = XftFontOpenName(dpy, scr, name)) return f;
        }
        return nullptr;
    }

    // reserve the bar's space via EWMH struts, so other tools keep clear of it
    void update_bar_struts() {
        if (bar_win == None) return;
        const int reserve = bar_visible ? bar_h + 1 : 0;
        Atom strut = XInternAtom(dpy, "_NET_WM_STRUT", False);
        Atom strut_partial = XInternAtom(dpy, "_NET_WM_STRUT_PARTIAL", False);
        long s[4] = {};
        long sp[12] = {};
        if (bar_visible) {
            if (slwm_cfg::bar_bottom) {
                s[3] = reserve;
                sp[3] = reserve;
                sp[10] = 0;
                sp[11] = sw - 1;
            } else {
                s[2] = reserve;
                sp[2] = reserve;
                sp[8] = 0;
                sp[9] = sw - 1;
            }
        }
        XChangeProperty(dpy, bar_win, strut, XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<unsigned char*>(s), 4);
        XChangeProperty(dpy, bar_win, strut_partial, XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<unsigned char*>(sp), 12);
    }

    // Advertise this WM via EWMH (_NET_SUPPORTING_WM_CHECK -> a window named
    // "slwm") so tools like fastfetch/neofetch can report "slwm (X11)".
    void setup_ewmh() {
        wm_check = XCreateSimpleWindow(dpy, root, 0, 0, 1, 1, 0, 0, 0);
        if (wm_check == None) return;
        net_check = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
        if (net_check == None) return;
        static constexpr char wm_name[] = "slwm";
        constexpr int wm_name_len = static_cast<int>(sizeof(wm_name) - 1);
        const auto* bytes = reinterpret_cast<const unsigned char*>(wm_name);
        XChangeProperty(dpy, wm_check, XA_WM_NAME, XA_STRING, 8, PropModeReplace, bytes, wm_name_len);
        if (net_name != None) {
            const Atom utf8 = XInternAtom(dpy, "UTF8_STRING", False);
            if (utf8 != None)
                XChangeProperty(dpy, wm_check, net_name, utf8, 8, PropModeReplace, bytes, wm_name_len);
        }
        const Atom pid_atom = XInternAtom(dpy, "_NET_WM_PID", False);
        if (pid_atom != None) {
            const long pid = static_cast<long>(getpid());
            XChangeProperty(dpy, wm_check, pid_atom, XA_CARDINAL, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char*>(&pid), 1);
        }
        XChangeProperty(dpy, root, net_check, XA_WINDOW, 32, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(&wm_check), 1);
        const Atom supported = XInternAtom(dpy, "_NET_SUPPORTED", False);
        if (supported != None) {
            Atom sup[] = {supported, net_check, net_name, pid_atom};
            int n = 0;
            for (Atom a : sup) if (a != None) sup[n++] = a;
            XChangeProperty(dpy, root, supported, XA_ATOM, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char*>(sup), n);
        }
    }

    void teardown_ewmh() {
        if (wm_check == None) return;
        if (net_check != None) XDeleteProperty(dpy, root, net_check);
        XDestroyWindow(dpy, wm_check);
        wm_check = None;
    }

    void apply_window_properties(Window w) {
        if (w == None) return;
        Atom bypass = XInternAtom(dpy, "_NET_WM_BYPASS_COMPOSITOR", False);
        Atom win_type = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
        Atom dock = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
        Atom state = XInternAtom(dpy, "_NET_WM_STATE", False);
        Atom above = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
        Atom opacity = XInternAtom(dpy, "_NET_WM_WINDOW_OPACITY", False);
        const long bypass_value = 1;
        const unsigned long opaque = 0xFFFFFFFFu;
        XChangeProperty(dpy, w, bypass, XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(&bypass_value), 1);
        XChangeProperty(dpy, w, win_type, XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(&dock), 1);
        XChangeProperty(dpy, w, state, XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(&above), 1);
        XChangeProperty(dpy, w, opacity, XA_CARDINAL, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(&opaque), 1);
    }

    void update_bar_line_window() {
        const int ly = bar_line_y();
        if (bar_line_win == None) {
            XSetWindowAttributes wa{};
            wa.background_pixel = px(slwm_cfg::bar_underline);
            wa.override_redirect = True;
            wa.event_mask = ExposureMask;
            unsigned long mask = CWBackPixel | CWOverrideRedirect | CWEventMask;
            if (cursor != None) {
                wa.cursor = cursor;
                mask |= CWCursor;
            }
            bar_line_win = XCreateWindow(dpy, root, 0, ly, static_cast<unsigned int>(sw), 1,
                                         0, DefaultDepth(dpy, scr), InputOutput, DefaultVisual(dpy, scr), mask, &wa);
        } else {
            XMoveResizeWindow(dpy, bar_line_win, 0, ly, static_cast<unsigned int>(sw), 1);
            XSetWindowBackground(dpy, bar_line_win, px(slwm_cfg::bar_underline));
            XClearWindow(dpy, bar_line_win);
        }
        apply_window_properties(bar_line_win);
        if (bar_visible) XMapRaised(dpy, bar_line_win);
        else XUnmapWindow(dpy, bar_line_win);
    }

    void apply_bar_properties() {
        apply_window_properties(bar_win);
        update_bar_line_window();
        update_bar_struts();
    }

    void create_bar_drawable() {
        if (bar_pm != None) {
            XFreePixmap(dpy, bar_pm);
            bar_pm = None;
        }
        if (xft_draw) {
            XftDrawDestroy(xft_draw);
            xft_draw = nullptr;
        }
        bar_pm = XCreatePixmap(dpy, root, static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h), static_cast<unsigned int>(DefaultDepth(dpy, scr)));
        if (xft_font) {
            xft_draw = XftDrawCreate(dpy, bar_pm, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr));
        }
    }

    void init_bar() {
        xft_font = open_system_font();
        const int fh = xft_font ? (xft_font->ascent + xft_font->descent) : 14;
        bar_h = fh + 2 * std::max(2, slwm_cfg::bar_pad_v);

        XSetWindowAttributes wa{};
        wa.background_pixel = px(slwm_cfg::bar_bg);
        wa.override_redirect = True;
        wa.event_mask = ExposureMask | ButtonPressMask;
        unsigned long mask = CWBackPixel | CWOverrideRedirect | CWEventMask;
        if (cursor != None) {
            wa.cursor = cursor;
            mask |= CWCursor;
        }
        bar_win = XCreateWindow(dpy, root, 0, bar_y(), static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h),
                                0, DefaultDepth(dpy, scr), InputOutput, DefaultVisual(dpy, scr),
                                mask, &wa);
        bar_gc = XCreateGC(dpy, bar_win, 0, nullptr);
        if (xft_font) {
            col_bg = mkcol(slwm_cfg::bar_bg);
            col_act_bg = mkcol(slwm_cfg::bar_active_bg);
            col_act_fg = mkcol(slwm_cfg::bar_active_fg);
            col_fg = mkcol(slwm_cfg::bar_fg);
            col_tag = mkcol(slwm_cfg::bar_tag_fg);
            col_line = mkcol(slwm_cfg::bar_line);
            col_mode_bg = mkcol(slwm_cfg::bar_mode_bg);
            col_mode_fg = mkcol(slwm_cfg::bar_mode_fg);
        }
        create_bar_drawable();
        apply_bar_properties();
        XMapRaised(dpy, bar_win);
        update_status();
    }

    void update_status() {
        status_text = net_name != None ? get_prop(root, net_name) : "";
        if (status_text.empty()) {
            char* name = nullptr;
            if (XFetchName(dpy, root, &name) && name) {
                status_text = name;
                XFree(name);
            }
        }
        while (!status_text.empty() && (status_text.back() == '\n' || status_text.back() == '\r' || status_text.back() == '\0')) {
            status_text.pop_back();
        }
        const char* fb = slwm_cfg::bar_status_fallback;
        if (status_text.find_first_not_of(" \t\r\n") == std::string::npos && fb && *fb) status_text = fb;
    }

    // work area: screen minus the bar and the outer gaps; layouts tile inside this
    Rect usable() const {
        const int top = top_off(), bot = bot_off();
        const int ah = std::max(2, sh - top - bot);
        const int go = std::clamp(slwm_cfg::gap_outer, 0, std::max(0, sw / 2 - 1));
        const int gy = std::clamp(slwm_cfg::gap_outer, 0, std::max(0, ah / 2 - 1));
        return {go, top + gy, std::max(2, sw - 2 * go), std::max(2, ah - 2 * gy)};
    }

    // keep a floating window on screen, at least the minimum size
    Rect clamp_float(Rect r) const {
        const Rect a{0, top_off(), sw, std::max(2, sh - top_off() - bot_off())};
        const int mw = std::min(std::max(1, slwm_cfg::float_min_w), a.w);
        const int mh = std::min(std::max(1, slwm_cfg::float_min_h), a.h);
        r.w = std::clamp(r.w, mw, a.w);
        r.h = std::clamp(r.h, mh, a.h);
        r.x = std::clamp(r.x, a.x, std::max(a.x, a.x + a.w - r.w));
        r.y = std::clamp(r.y, a.y, std::max(a.y, a.y + a.h - r.h));
        return r;
    }

    // where a newly floated window goes: top-left corner at the default size
    Rect default_float_rect() const {
        const Rect a = usable();
        const int minw = std::min(std::max(1, slwm_cfg::float_min_w), a.w);
        const int minh = std::min(std::max(1, slwm_cfg::float_min_h), a.h);
        const int w = std::clamp(slwm_cfg::float_default_w, minw, a.w);
        const int h = std::clamp(slwm_cfg::float_default_h, minh, a.h);
        return clamp_float({a.x, a.y, w, h});
    }

    void send_notify(Window w, int x, int y, int cw, int ch, int bw) {
        XConfigureEvent ce{};
        ce.type = ConfigureNotify;
        ce.display = dpy;
        ce.event = w;
        ce.window = w;
        ce.x = x; ce.y = y; ce.width = cw; ce.height = ch;
        ce.border_width = bw;
        ce.above = None;
        ce.override_redirect = False;
        XSendEvent(dpy, w, False, StructureNotifyMask, reinterpret_cast<XEvent*>(&ce));
    }

    Loc locate(Window w) const {
        for (int i = 0; i < slwm_cfg::WS_COUNT; ++i)
            for (size_t j = 0; j < clients[i].size(); ++j)
                if (clients[i][j].win == w) return {i, static_cast<int>(j)};
        return {};
    }

    // a click may land on a child window; walk up the tree to the managed client
    Loc locate_inside(Window w) const {
        Window cur = w;
        for (int g = 0; cur != None && cur != root && g < 32; ++g) {
            if (Loc l = locate(cur)) return l;
            Window rr = None, pr = None, *kids = nullptr;
            unsigned int nk = 0;
            if (!XQueryTree(dpy, cur, &rr, &pr, &kids, &nk)) break;
            if (kids) XFree(kids);
            if (pr == None || pr == cur) break;
            cur = pr;
        }
        return {};
    }

    void set_geom(const Loc& loc, Rect r) {
        Client& c = clients[loc.ws][loc.idx];
        c.r = r;
        const int bw = std::max(0, slwm_cfg::border_width);
        const int cw = std::max(1, r.w - 2 * bw);
        const int ch = std::max(1, r.h - 2 * bw);
        XMoveResizeWindow(dpy, c.win, r.x, r.y, static_cast<unsigned int>(cw), static_cast<unsigned int>(ch));
        send_notify(c.win, r.x, r.y, cw, ch, bw);
    }

    // indices (in order) of windows taking part in tiling: not floating, not fullscreen
    std::vector<int> tiled_ids(bool include_fullscreen = false) const {
        std::vector<int> ids;
        ids.reserve(clients[ws].size());
        for (size_t i = 0; i < clients[ws].size(); ++i) {
            const Client& c = clients[ws][i];
            if (!c.floating && (include_fullscreen || !c.fullscreen)) ids.push_back(static_cast<int>(i));
        }
        return ids;
    }

    int nav_target(int cur, int step) const {
        const std::vector<int> ids = tiled_ids(true);
        const auto it = std::find(ids.begin(), ids.end(), cur);
        if (it == ids.end() || ids.size() < 2) return -1;
        const size_t pos = static_cast<size_t>(it - ids.begin());
        return ids[(pos + ids.size() + step) % ids.size()];
    }

    bool scrolling() const { return ws_mode[ws] == slwm_cfg::LayoutMode::Scrolling; }
    bool monocle() const { return ws_mode[ws] == slwm_cfg::LayoutMode::Monocle; }

    // tiling: recursively split the area in half, along the longer axis first
    void tile_bsp(const std::vector<int>& ids, int lo, int hi, Rect area) {
        if (hi <= lo) return;
        if (hi - lo == 1) { set_geom({ws, ids[lo]}, area); return; }
        const int mid = lo + (hi - lo) / 2;
        const bool horiz = area.w >= area.h;
        const int span_axis = horiz ? area.w : area.h;
        const int gap = std::clamp(slwm_cfg::gap_inner, 0, std::max(0, span_axis - 2));
        const int span = std::max(2, span_axis - gap);
        const int minp = std::max(1, slwm_cfg::min_pane_px);
        int first = (span >= 2 * minp)
            ? std::clamp(static_cast<int>(span * ws_ratio[ws]), minp, span - minp)
            : std::clamp(static_cast<int>(span * ws_ratio[ws]), 1, span - 1);
        int second = std::max(1, span - first);
        if (horiz) {
            tile_bsp(ids, lo, mid, {area.x, area.y, first, area.h});
            tile_bsp(ids, mid, hi, {area.x + first + gap, area.y, second, area.h});
        } else {
            tile_bsp(ids, lo, mid, {area.x, area.y, area.w, first});
            tile_bsp(ids, mid, hi, {area.x, area.y + first + gap, area.w, second});
        }
    }

    // scrolling: fixed-width columns in a row; scroll just enough to keep the focused one visible
    void layout_scroll(const std::vector<int>& ids, const Rect& area) {
        if (ids.empty()) {
            scroll_x[ws] = 0;
            return;
        }
        const int gap = std::clamp(slwm_cfg::gap_inner, 0, std::max(0, area.w - 2));
        const int win_w = std::clamp(static_cast<int>(std::round(area.w * ws_scroll_ratio[ws])),
                                     std::min(std::max(1, slwm_cfg::min_pane_px), area.w), area.w);
        const int n = static_cast<int>(ids.size());
        const int step = win_w + gap;
        const int total = n * win_w + (n - 1) * gap;
        int focused_idx = -1;
        for (size_t i = 0; i < ids.size(); ++i) {
            if (ids[i] == focus[ws]) {
                focused_idx = static_cast<int>(i);
                break;
            }
        }

        if (focused_idx >= 0) {
            const int focus_left = focused_idx * step;
            const int focus_right = focus_left + win_w;
            if (focus_left - scroll_x[ws] < 0) scroll_x[ws] = focus_left;
            if (focus_right - scroll_x[ws] > area.w) scroll_x[ws] = focus_right - area.w;
        }

        const int max_scroll = std::max(0, total - area.w);
        scroll_x[ws] = std::clamp(scroll_x[ws], 0, max_scroll);

        for (size_t i = 0; i < ids.size(); ++i) {
            const int x = area.x + static_cast<int>(i) * step - scroll_x[ws];
            set_geom({ws, ids[i]}, {x, area.y, win_w, area.h});
        }
    }

    void layout_monocle(const std::vector<int>& ids, const Rect& area) {
        for (int id : ids) set_geom({ws, id}, area);
    }

    // stacking order: tiled < floating < bar < fullscreen (focused monocle window above the tiled stack)
    void restack(bool raise_focused) {
        auto& cs = clients[ws];
        const int f = focus[ws];
        const bool valid = f >= 0 && f < static_cast<int>(cs.size());

        if (valid && monocle() && !cs[f].floating && !cs[f].fullscreen) {
            XRaiseWindow(dpy, cs[f].win);
        }

        for (const auto& c : cs) {
            if (c.floating && !c.fullscreen) XRaiseWindow(dpy, c.win);
        }

        if (valid && raise_focused && cs[f].floating) XRaiseWindow(dpy, cs[f].win);
        if (bar_visible && bar_line_win != None) XRaiseWindow(dpy, bar_line_win);
        if (bar_visible && bar_win != None) XRaiseWindow(dpy, bar_win);
        if (valid && cs[f].fullscreen) XRaiseWindow(dpy, cs[f].win);
    }

    bool has_take_focus(Window w) const {
        int n = 0; Atom* protos = nullptr; bool has = false;
        if (XGetWMProtocols(dpy, w, &protos, &n)) {
            for (int i = 0; i < n; ++i) if (protos[i] == wm_take_focus) { has = true; break; }
            if (protos) XFree(protos);
        }
        return has;
    }

    void set_focus(int ci, bool raise) {
        auto& cs = clients[ws];
        // focusing another window first drops fullscreen on the previously focused one
        bool cleared_fullscreen = false;
        for (size_t i = 0; i < cs.size(); ++i) {
            if (static_cast<int>(i) != ci && cs[i].fullscreen) {
                cs[i].fullscreen = false;
                cleared_fullscreen = true;
                if (cs[i].floating && cs[i].fs_saved.w > 0 && cs[i].fs_saved.h > 0) {
                    cs[i].r = clamp_float(cs[i].fs_saved);
                }
            }
        }
        focus[ws] = ci;
        if (cleared_fullscreen) {
            rearrange(raise);
            return;
        }
        for (size_t i = 0; i < cs.size(); ++i) {
            const char* col = (static_cast<int>(i) == ci) ? slwm_cfg::border_focused : slwm_cfg::border_unfocused;
            XSetWindowBorder(dpy, cs[i].win, px(col));
        }
        if (ci >= 0 && ci < static_cast<int>(cs.size())) {
            const Window w = cs[ci].win;
            XSetInputFocus(dpy, w, RevertToPointerRoot, CurrentTime);
            if (has_take_focus(w)) {
                XEvent ev{};
                ev.xclient.type = ClientMessage;
                ev.xclient.window = w;
                ev.xclient.message_type = wm_protos;
                ev.xclient.format = 32;
                ev.xclient.data.l[0] = static_cast<long>(wm_take_focus);
                ev.xclient.data.l[1] = CurrentTime;
                XSendEvent(dpy, w, False, NoEventMask, &ev);
            }
        } else {
            XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
        }
        if (scrolling()) {
            layout_scroll(tiled_ids(), usable());
        } else if (monocle()) {
            layout_monocle(tiled_ids(), usable());
        }
        restack(raise);
        draw_bar();
    }

    // lay out the current workspace: tiled area, floats, fullscreen, then borders/focus/bar
    void rearrange(bool raise) {
        const unsigned int bw = static_cast<unsigned int>(std::max(0, slwm_cfg::border_width));
        for (auto& list : clients)
            for (auto& c : list)
                XSetWindowBorderWidth(dpy, c.win, bw);

        const Rect area = usable();
        auto& cs = clients[ws];
        const std::vector<int> ids = tiled_ids();
        if (scrolling()) {
            layout_scroll(ids, area);
        } else if (monocle()) {
            layout_monocle(ids, area);
        } else if (ws_mode[ws] != slwm_cfg::LayoutMode::Floating) {
            tile_bsp(ids, 0, static_cast<int>(ids.size()), area);
        }
        for (size_t i = 0; i < cs.size(); ++i) {
            if (cs[i].floating) {
                if (cs[i].r.w <= 0 || cs[i].r.h <= 0) cs[i].r = default_float_rect();
                cs[i].r = clamp_float(cs[i].r);
                set_geom({ws, static_cast<int>(i)}, cs[i].r);
            }
        }
        for (size_t i = 0; i < cs.size(); ++i) {
            if (!cs[i].fullscreen) continue;
            XSetWindowBorderWidth(dpy, cs[i].win, 0);
            cs[i].r = {0, 0, sw, sh};
            XMoveResizeWindow(dpy, cs[i].win, 0, 0, static_cast<unsigned int>(sw), static_cast<unsigned int>(sh));
            send_notify(cs[i].win, 0, 0, sw, sh, 0);
        }
        if (focus[ws] >= 0 && focus[ws] < static_cast<int>(cs.size())) {
            set_focus(focus[ws], raise);
        } else {
            focus[ws] = -1;
            XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
            restack(raise);
            draw_bar();
        }
        XFlush(dpy);
    }

    void grab_btns(Window w) {
        XUngrabButton(dpy, AnyButton, AnyModifier, w);
        for (unsigned int lk : lock_masks) {
            XGrabButton(dpy, Button1, slwm_cfg::MOD | lk, w, False,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None);
            XGrabButton(dpy, Button3, slwm_cfg::MOD | lk, w, False,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None);
        }
        for (int b = Button1; b <= Button3; ++b) {
            XGrabButton(dpy, static_cast<unsigned int>(b), AnyModifier, w, False,
                        ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);
        }
    }

    void grab_keys() {
        XUngrabKey(dpy, AnyKey, AnyModifier, root);
        for (const auto& kb : slwm_cfg::keybinds) {
            if (kb.sym == NoSymbol) continue;
            const KeyCode kc = XKeysymToKeycode(dpy, kb.sym);
            if (!kc) continue;
            for (unsigned int lk : lock_masks) {
                XGrabKey(dpy, kc, kb.mods | lk, root, True, GrabModeAsync, GrabModeAsync);
            }
        }
    }

    void on_mapping(const XMappingEvent& e) {
        if (e.request == MappingKeyboard || e.request == MappingModifier) {
            XRefreshKeyboardMapping(const_cast<XMappingEvent*>(&e));
            grab_keys();
        }
    }

    std::string get_prop(Window w, Atom prop) const {
        std::string t;
        if (prop == None) return t;
        Atom type = None; int fmt = 0; unsigned long n = 0, left = 0; unsigned char* p = nullptr;
        if (XGetWindowProperty(dpy, w, prop, 0, 256, False, AnyPropertyType, &type, &fmt, &n, &left, &p) == Success && p) {
            t.assign(reinterpret_cast<char*>(p), n);
            XFree(p);
        }
        return t;
    }

    std::string get_title(Window w) const {
        std::string t = get_prop(w, net_name);
        if (t.empty()) {
            char* nm = nullptr;
            if (XFetchName(dpy, w, &nm) && nm) { t = nm; XFree(nm); }
        }
        return t;
    }

    // register a new window; it starts floating only if the workspace is in Floating mode
    void attach_client(Window w) {
        XSelectInput(dpy, w, PropertyChangeMask);
        grab_btns(w);
        Client c{};
        c.win = w;
        c.title = get_title(w);
        c.floating = (ws_mode[ws] == slwm_cfg::LayoutMode::Floating);
        XWindowAttributes wa{};
        const int bw = std::max(0, slwm_cfg::border_width);
        if (XGetWindowAttributes(dpy, w, &wa)) {
            c.r = {wa.x, wa.y, std::max(1, wa.width + 2 * bw), std::max(1, wa.height + 2 * bw)};
        } else {
            c.r = {0, top_off(), slwm_cfg::float_default_w + 2 * bw, slwm_cfg::float_default_h + 2 * bw};
        }
        XSetWindowBorderWidth(dpy, w, static_cast<unsigned int>(bw));
        clients[ws].push_back(std::move(c));
        focus[ws] = static_cast<int>(clients[ws].size()) - 1;
    }

    void scan_existing() {
        Window rr, pr, *kids = nullptr;
        unsigned int nk = 0;
        if (!XQueryTree(dpy, root, &rr, &pr, &kids, &nk)) return;
        for (unsigned int i = 0; i < nk; ++i) {
            if (kids[i] == bar_win || kids[i] == wm_check) continue;
            XWindowAttributes wa{};
            if (!XGetWindowAttributes(dpy, kids[i], &wa)) continue;
            if (wa.override_redirect || wa.map_state != IsViewable) continue;
            attach_client(kids[i]);
            set_wm_state(kids[i], NormalState);
        }
        if (kids) XFree(kids);
    }

    void detach(const Loc& loc) {
        auto& cs = clients[loc.ws];
        cs.erase(cs.begin() + loc.idx);
        int& f = focus[loc.ws];
        if (f == loc.idx) f = cs.empty() ? -1 : std::min(loc.idx, static_cast<int>(cs.size()) - 1);
        else if (f > loc.idx) --f;
    }

    void go_ws(int n) {
        if (n < 0 || n >= slwm_cfg::WS_COUNT || n == ws) return;
        const int old = ws;
        ws = n;
        for (auto& c : clients[ws]) {
            set_wm_state(c.win, NormalState);
            XMapWindow(dpy, c.win);
        }
        for (auto& c : clients[old]) {
            c.unmap_skip = 1;
            set_wm_state(c.win, IconicState);
            XUnmapWindow(dpy, c.win);
        }
        rearrange(true);
    }

    void send_ws(int n) {
        if (n < 0 || n >= slwm_cfg::WS_COUNT || n == ws) return;
        const int ci = focus[ws];
        if (ci < 0) return;
        Client c = std::move(clients[ws][ci]);
        clients[ws].erase(clients[ws].begin() + ci);
        if (ws_mode[n] == slwm_cfg::LayoutMode::Floating) c.floating = true;
        else if (ws_mode[ws] == slwm_cfg::LayoutMode::Floating) c.floating = false;
        c.unmap_skip = 1;
        set_wm_state(c.win, IconicState);
        XUnmapWindow(dpy, c.win);
        clients[n].push_back(std::move(c));
        focus[n] = static_cast<int>(clients[n].size()) - 1;
        focus[ws] = clients[ws].empty() ? -1 : std::min(ci, static_cast<int>(clients[ws].size()) - 1);
        rearrange(true);
    }

    void set_wm_state(Window w, long st) {
        long data[2] = {st, None};
        XChangeProperty(dpy, w, wm_state, wm_state, 32, PropModeReplace, reinterpret_cast<unsigned char*>(data), 2);
    }

    void kill_client() {
        const int ci = focus[ws];
        if (ci < 0) return;
        const Window w = clients[ws][ci].win;
        int n = 0; Atom* protos = nullptr; bool has_del = false;
        if (XGetWMProtocols(dpy, w, &protos, &n)) {
            for (int i = 0; i < n; ++i) if (protos[i] == wm_del) { has_del = true; break; }
            if (protos) XFree(protos);
        }
        if (has_del) {
            XEvent ev{};
            ev.xclient.type = ClientMessage;
            ev.xclient.window = w;
            ev.xclient.message_type = wm_protos;
            ev.xclient.format = 32;
            ev.xclient.data.l[0] = static_cast<long>(wm_del);
            ev.xclient.data.l[1] = CurrentTime;
            XSendEvent(dpy, w, False, NoEventMask, &ev);
        } else {
            XKillClient(dpy, w);
        }
    }

    const char* layout_label() const {
        switch (ws_mode[ws]) {
            case slwm_cfg::LayoutMode::Floating: return slwm_cfg::symbol_floating;
            case slwm_cfg::LayoutMode::Scrolling: return slwm_cfg::symbol_scrolling;
            case slwm_cfg::LayoutMode::Monocle: return slwm_cfg::symbol_monocle;
            default: return slwm_cfg::symbol_tiling;
        }
    }

    static void utf8_pop_back(std::string& s) {
        if (s.empty()) return;
        size_t i = s.size() - 1;
        while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
        s.erase(i);
    }

    void draw_rect(int x, int y, int w, int h, XftColor* col, const char* gpx) {
        if (w <= 0 || h <= 0) return;
        if (xft_draw && col) {
            XftDrawRect(xft_draw, col, x, y, static_cast<unsigned int>(w), static_cast<unsigned int>(h));
        } else {
            XSetForeground(dpy, bar_gc, px(gpx));
            XFillRectangle(dpy, bar_pm, bar_gc, x, y, static_cast<unsigned int>(w), static_cast<unsigned int>(h));
        }
    }

    // bar, left to right: workspace tags | separator | layout label | focused title ... status text
    void draw_bar() {
        if (bar_win == None || bar_pm == None) return;
        const unsigned int bw = static_cast<unsigned int>(sw);
        const unsigned int bh = static_cast<unsigned int>(bar_h);
        draw_rect(0, 0, sw, bar_h, &col_bg, slwm_cfg::bar_bg);

        const int pad = std::max(4, slwm_cfg::bar_pad_h);
        const int y = xft_font ? ((bar_h - (xft_font->ascent + xft_font->descent)) / 2 + xft_font->ascent) : bar_h / 2 + 4;
        int x = 0;

        for (int i = 0; i < slwm_cfg::WS_COUNT; ++i) {
            const std::string tag = slwm_cfg::ws_names[i];
            const int wtag = tag_width(i);
            const bool cur = (i == ws);
            const bool occ = !clients[i].empty();
            if (cur) {
                draw_rect(x, 0, wtag, bar_h, &col_act_bg, slwm_cfg::bar_active_bg);
            }
            tx(tag, cur ? &col_act_fg : (occ ? &col_fg : &col_tag), cur ? slwm_cfg::bar_active_fg : (occ ? slwm_cfg::bar_fg : slwm_cfg::bar_tag_fg), x + pad, y);
            if (!cur && occ) {
                draw_rect(x, 0, wtag, 2, &col_act_bg, slwm_cfg::bar_active_bg);
            }
            x += wtag;
        }

        const int sep_x = x + 2;
        draw_rect(sep_x, 4, 1, std::max(1, bar_h - 8), &col_line, slwm_cfg::bar_line);

        const std::string mlabel = layout_label();
        const int text_w = tw(mlabel);
        mode_x = sep_x + 6;
        mode_w = text_w + 2 * pad;
        draw_rect(mode_x, 0, mode_w, bar_h, &col_mode_bg, slwm_cfg::bar_mode_bg);
        tx(mlabel, &col_mode_fg, slwm_cfg::bar_mode_fg, mode_x + pad, y);
        x = mode_x + mode_w + pad;

        const int rw = tw(status_text) + 2 * pad;
        const int sx = std::max(x, sw - rw);
        if (!status_text.empty() && sx < sw) {
            draw_rect(sx, 0, sw - sx, bar_h, &col_bg, slwm_cfg::bar_bg);
            tx(status_text, &col_fg, slwm_cfg::bar_fg, sw - pad - tw(status_text), y);
        }

        std::string title;
        if (focus[ws] >= 0 && focus[ws] < static_cast<int>(clients[ws].size())) {
            title = clients[ws][focus[ws]].title;
        }
        if (!title.empty() && sx > x + pad) {
            while (!title.empty() && tw(title) > (sx - x - pad)) {
                utf8_pop_back(title);
            }
            tx(title, &col_fg, slwm_cfg::bar_fg, x, y);
        }

        XCopyArea(dpy, bar_pm, bar_win, bar_gc, 0, 0, bw, bh, 0, 0);
    }

    // nearest window centre in the given direction (-1, 0, 1 per axis)
    int directional(int dx, int dy) const {
        const int n = static_cast<int>(clients[ws].size());
        const int cur = focus[ws];
        if (cur < 0 || cur >= n) return -1;
        const Rect& fr = clients[ws][cur].r;
        const double cx = fr.x + fr.w / 2.0, cy = fr.y + fr.h / 2.0;
        int best = -1; double bests = 1e18;
        for (int i = 0; i < n; ++i) {
            if (i == cur) continue;
            const Rect& tr = clients[ws][i].r;
            const double txp = tr.x + tr.w / 2.0 - cx;
            const double typ = tr.y + tr.h / 2.0 - cy;
            double primary = 0, secondary = 0; bool ok = false;
            if (dx > 0) { ok = txp > 4; primary = txp; secondary = std::abs(typ); }
            else if (dx < 0) { ok = txp < -4; primary = -txp; secondary = std::abs(typ); }
            else if (dy > 0) { ok = typ > 4; primary = typ; secondary = std::abs(txp); }
            else if (dy < 0) { ok = typ < -4; primary = -typ; secondary = std::abs(txp); }
            if (!ok) continue;
            const double sc = primary + secondary * 2.5;
            if (sc < bests) { bests = sc; best = i; }
        }
        return best;
    }

    void focus_dir(int dx, int dy) {
        const int cur = focus[ws];
        if (cur < 0) return;
        // scrolling/monocle have no spatial neighbours: just step through the tiled order
        if ((scrolling() || monocle()) && !clients[ws][cur].floating) {
            const int next = nav_target(cur, (dx > 0 || dy > 0) ? 1 : -1);
            if (next >= 0) set_focus(next, true);
            return;
        }
        const int tgt = directional(dx, dy);
        if (tgt >= 0) set_focus(tgt, true);
    }

    void move_dir(int dx, int dy) {
        const int cur = focus[ws];
        if (cur < 0) return;
        if (clients[ws][cur].floating) {
            Rect r = clients[ws][cur].r;
            const int st = std::max(1, slwm_cfg::move_step);
            if (dx < 0) r.x -= st;
            if (dx > 0) r.x += st;
            if (dy < 0) r.y -= st;
            if (dy > 0) r.y += st;
            clients[ws][cur].r = clamp_float(r);
            set_geom({ws, cur}, clients[ws][cur].r);
            set_focus(cur, true);
            return;
        }
        if (scrolling() || monocle()) {
            const int other = nav_target(cur, (dx > 0 || dy > 0) ? 1 : -1);
            if (other < 0) return;
            std::swap(clients[ws][cur], clients[ws][other]);
            focus[ws] = other;
            rearrange(true);
            return;
        }
        const int tgt = directional(dx, dy);
        if (tgt < 0 || tgt == cur) return;
        std::swap(clients[ws][cur], clients[ws][tgt]);
        focus[ws] = tgt;
        rearrange(true);
    }

    void resize_dir(int dx, int dy) {
        const int ci = focus[ws];
        if (ci < 0) return;
        if (clients[ws][ci].floating) {
            const int st = std::max(4, slwm_cfg::resize_step);
            Rect r = clients[ws][ci].r;
            r.w = std::max(slwm_cfg::float_min_w, r.w + dx * st);
            r.h = std::max(slwm_cfg::float_min_h, r.h + dy * st);
            clients[ws][ci].r = clamp_float(r);
            set_geom({ws, ci}, clients[ws][ci].r);
            set_focus(ci, true);
            return;
        }
        if (scrolling()) {
            const double delta = (dx != 0 ? dx : dy) * slwm_cfg::scroll_step;
            ws_scroll_ratio[ws] = std::clamp(ws_scroll_ratio[ws] + delta, 0.1, 1.0);
        } else {
            const double delta = (dx != 0 ? dx : dy) * slwm_cfg::split_step;
            ws_ratio[ws] = std::clamp(ws_ratio[ws] + delta, 0.15, 0.85);
        }
        rearrange(true);
    }

    void set_mode(slwm_cfg::LayoutMode m) {
        ws_mode[ws] = m;
        const bool fl = (m == slwm_cfg::LayoutMode::Floating);
        for (auto& c : clients[ws]) c.floating = fl;
        const int ci = focus[ws];
        if (fl && ci >= 0 && ci < static_cast<int>(clients[ws].size())) {
            clients[ws][ci].r = default_float_rect();
        }
        rearrange(true);
    }

    // MOD+Space: in Floating mode, leave Floating for Tiling; otherwise float/unfloat just the focused window
    void toggle_float() {
        auto& cs = clients[ws];
        const int ci = focus[ws];
        if (ci < 0 || ci >= static_cast<int>(cs.size())) {
            set_mode(ws_mode[ws] == slwm_cfg::LayoutMode::Floating ? slwm_cfg::LayoutMode::Tiling : slwm_cfg::LayoutMode::Floating);
            return;
        }
        if (cs[ci].fullscreen) return;
        if (ws_mode[ws] == slwm_cfg::LayoutMode::Floating) {
            set_mode(slwm_cfg::LayoutMode::Tiling);
            return;
        }
        cs[ci].floating = !cs[ci].floating;
        if (cs[ci].floating) cs[ci].r = default_float_rect();
        rearrange(true);
    }

    void toggle_fullscreen() {
        const int ci = focus[ws];
        if (ci < 0 || ci >= static_cast<int>(clients[ws].size())) return;
        Client& c = clients[ws][ci];
        c.fullscreen = !c.fullscreen;
        if (c.fullscreen) {
            c.fs_saved = c.r;
        } else if (c.floating && c.fs_saved.w > 0 && c.fs_saved.h > 0) {
            c.r = clamp_float(c.fs_saved);
        }
        rearrange(true);
    }

    // next entry in slwm_cfg::mode_cycle (wraps around; a mode not in the list goes to the first entry)
    void toggle_mode() {
        int next = 0;
        for (int i = 0; i < slwm_cfg::mode_cycle_count; ++i) {
            if (slwm_cfg::mode_cycle[i] == ws_mode[ws]) {
                next = (i + 1) % slwm_cfg::mode_cycle_count;
                break;
            }
        }
        set_mode(slwm_cfg::mode_cycle[next]);
    }

    void toggle_monocle() {
        set_mode(monocle() ? slwm_cfg::LayoutMode::Tiling : slwm_cfg::LayoutMode::Monocle);
    }

    void exec_action(const slwm_cfg::KeyBind& kb) {
        switch (kb.action) {
            case slwm_cfg::Action::SpawnTerminal: run_cmd(slwm_cfg::terminal); break;
            case slwm_cfg::Action::SpawnLauncher: run_cmd(slwm_cfg::launcher); break;
            case slwm_cfg::Action::SpawnFileManager: run_cmd(slwm_cfg::file_manager); break;
            case slwm_cfg::Action::CloseWindow: kill_client(); break;
            case slwm_cfg::Action::QuitWM: alive = false; break;
            case slwm_cfg::Action::WorkspaceSwitch: go_ws(kb.arg); break;
            case slwm_cfg::Action::WorkspaceMove: send_ws(kb.arg); break;
            case slwm_cfg::Action::ToggleBar:
                bar_visible = !bar_visible;
                if (bar_visible) {
                    XMapRaised(dpy, bar_win);
                    apply_bar_properties();
                } else {
                    XUnmapWindow(dpy, bar_win);
                    if (bar_line_win != None) XUnmapWindow(dpy, bar_line_win);
                    update_bar_struts();
                }
                rearrange(false);
                break;

            case slwm_cfg::Action::ToggleFloat: toggle_float(); break;
            case slwm_cfg::Action::ToggleFullscreen: toggle_fullscreen(); break;
            case slwm_cfg::Action::ModeCycle: toggle_mode(); break;
            case slwm_cfg::Action::ModeMonocle: toggle_monocle(); break;
            case slwm_cfg::Action::FocusLeft: focus_dir(-1, 0); break;
            case slwm_cfg::Action::FocusRight: focus_dir(1, 0); break;
            case slwm_cfg::Action::FocusUp: focus_dir(0, -1); break;
            case slwm_cfg::Action::FocusDown: focus_dir(0, 1); break;
            case slwm_cfg::Action::MoveLeft: move_dir(-1, 0); break;
            case slwm_cfg::Action::MoveRight: move_dir(1, 0); break;
            case slwm_cfg::Action::MoveUp: move_dir(0, -1); break;
            case slwm_cfg::Action::MoveDown: move_dir(0, 1); break;
            case slwm_cfg::Action::ResizeWider: resize_dir(1, 0); break;
            case slwm_cfg::Action::ResizeNarrower: resize_dir(-1, 0); break;
            case slwm_cfg::Action::ResizeTaller: resize_dir(0, 1); break;
            case slwm_cfg::Action::ResizeShorter: resize_dir(0, -1); break;
            case slwm_cfg::Action::VolumeUp: run_cmd(slwm_cfg::vol_up); break;
            case slwm_cfg::Action::VolumeDown: run_cmd(slwm_cfg::vol_down); break;
            case slwm_cfg::Action::VolumeMute: run_cmd(slwm_cfg::vol_mute); break;
        }
    }

    void drag_mouse(const Loc& loc, int sx, int sy, bool resize) {
        if (XGrabPointer(dpy, root, False, PointerMotionMask | ButtonReleaseMask,
                         GrabModeAsync, GrabModeAsync, None, cursor, CurrentTime) != GrabSuccess) return;
        const Window target = clients[loc.ws][loc.idx].win;
        const Rect orig = clients[loc.ws][loc.idx].r;
        XEvent ev;
        for (;;) {
            XNextEvent(dpy, &ev);
            if (ev.type == MotionNotify) {
                while (XCheckTypedEvent(dpy, MotionNotify, &ev)) {}
                const Loc cur = locate(target);
                if (!cur) break;
                Rect r = orig;
                if (resize) {
                    r.w = std::max(slwm_cfg::float_min_w, orig.w + (ev.xmotion.x_root - sx));
                    r.h = std::max(slwm_cfg::float_min_h, orig.h + (ev.xmotion.y_root - sy));
                } else {
                    r.x = orig.x + (ev.xmotion.x_root - sx);
                    r.y = orig.y + (ev.xmotion.y_root - sy);
                }
                clients[cur.ws][cur.idx].r = clamp_float(r);
                set_geom(cur, clients[cur.ws][cur.idx].r);
                if (cur.ws == ws) set_focus(cur.idx, true);
            } else if (ev.type == ButtonRelease) {
                break;
            } else {
                dispatch(ev);
            }
        }
        XUngrabPointer(dpy, CurrentTime);
        const Loc end_loc = locate(target);
        if (end_loc && end_loc.ws == ws) set_focus(end_loc.idx, true);
        XFlush(dpy);
    }

    void on_btn(const XButtonEvent& b) {
        if (b.window == bar_win) {
            if (b.button != Button1) return;
            int x = 0;
            for (int i = 0; i < slwm_cfg::WS_COUNT; ++i) {
                const int wtag = tag_width(i);
                if (b.x >= x && b.x < x + wtag) { go_ws(i); return; }
                x += wtag;
            }
            if (b.x >= mode_x && b.x < mode_x + mode_w) toggle_mode();
            return;
        }
        const Window w = (b.subwindow != None && b.window == root) ? b.subwindow : b.window;
        const Loc loc = locate_inside(w);
        if (!loc || loc.ws != ws) {
            XAllowEvents(dpy, ReplayPointer, CurrentTime);
            return;
        }
        const int ci = loc.idx;
        set_focus(ci, true);

        const unsigned int m = clean_mods(b.state);
        const bool move_b = (b.button == Button1 && m == slwm_cfg::MOD);
        const bool size_b = (b.button == Button3 && m == slwm_cfg::MOD);
        if (!move_b && !size_b) {
            XAllowEvents(dpy, ReplayPointer, CurrentTime);
            return;
        }
        if (clients[ws][ci].fullscreen) {
            XAllowEvents(dpy, ReplayPointer, CurrentTime);
            return;
        }
        // MOD+dragging a tiled window floats it first, so it can be moved/resized freely
        if (!clients[ws][ci].floating) {
            clients[ws][ci].floating = true;
            rearrange(true);
        }
        drag_mouse(loc, b.x_root, b.y_root, size_b);
        set_focus(ci, true);
    }

    void on_key(const XKeyEvent& k) {
        const KeySym sym = XkbKeycodeToKeysym(dpy, k.keycode, 0, 0);
        const unsigned int m = clean_mods(k.state);
        for (const auto& kb : slwm_cfg::keybinds) {
            if (kb.sym == sym && clean_mods(kb.mods) == m) { exec_action(kb); return; }
        }
    }

    void on_map(const XMapRequestEvent& e) {
        XWindowAttributes wa{};
        if (!XGetWindowAttributes(dpy, e.window, &wa)) return;
        if (wa.override_redirect) { XMapWindow(dpy, e.window); return; }
        if (const Loc loc = locate(e.window)) {
            if (loc.ws != ws) {
                set_wm_state(e.window, IconicState);
                return;
            }
            set_wm_state(e.window, NormalState);
            XMapWindow(dpy, e.window);
            rearrange(true);
            return;
        }
        attach_client(e.window);
        set_wm_state(e.window, NormalState);
        XMapWindow(dpy, e.window);
        XRaiseWindow(dpy, e.window);
        rearrange(true);
    }

    void on_destroy(const XDestroyWindowEvent& e) {
        const Loc loc = locate(e.window);
        if (!loc) return;
        detach(loc);
        if (loc.ws == ws) rearrange(false); else draw_bar();
    }

    void on_unmap(const XUnmapEvent& e) {
        if (e.send_event) return;
        const Loc loc = locate(e.window);
        if (!loc) return;
        // unmap_skip: ignore unmaps we caused ourselves (workspace switch / move to another workspace)
        Client& c = clients[loc.ws][loc.idx];
        if (c.unmap_skip > 0) { --c.unmap_skip; return; }
        detach(loc);
        if (loc.ws == ws) rearrange(false); else draw_bar();
    }

    // clients may only move/resize themselves when floating (or fullscreen, which stays put)
    void on_cfg_request(const XConfigureRequestEvent& e) {
        const Loc loc = locate(e.window);
        const int bw = std::max(0, slwm_cfg::border_width);
        if (loc) {
            Client& c = clients[loc.ws][loc.idx];
            if (c.fullscreen) {
                send_notify(e.window, c.r.x, c.r.y, std::max(1, c.r.w), std::max(1, c.r.h), 0);
                XFlush(dpy);
                return;
            }
            if (!c.floating) {
                send_notify(e.window, c.r.x, c.r.y, std::max(1, c.r.w - 2 * bw), std::max(1, c.r.h - 2 * bw), bw);
                XFlush(dpy);
                return;
            }
            if (e.value_mask & CWX) c.r.x = e.x;
            if (e.value_mask & CWY) c.r.y = e.y;
            if (e.value_mask & CWWidth) c.r.w = e.width + 2 * bw;
            if (e.value_mask & CWHeight) c.r.h = e.height + 2 * bw;
            c.r = clamp_float(c.r);
            set_geom(loc, c.r);
            XFlush(dpy);
            return;
        }
        XWindowChanges wc{};
        wc.x = e.x;
        wc.y = e.y;
        wc.width = e.width;
        wc.height = e.height;
        wc.border_width = e.border_width;
        wc.sibling = e.above;
        wc.stack_mode = e.detail;
        XConfigureWindow(dpy, e.window, static_cast<unsigned int>(e.value_mask), &wc);
        XFlush(dpy);
    }

    // root window resized (e.g. screen resolution change): rebuild the bar and re-layout
    void on_configure_notify(const XConfigureEvent& e) {
        if (e.window != root) return;
        const int ns = e.width;
        const int nh = e.height;
        if (ns == sw && nh == sh) return;
        sw = ns;
        sh = nh;
        if (bar_win != None) {
            XMoveResizeWindow(dpy, bar_win, 0, bar_y(), static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h));
            create_bar_drawable();
            apply_bar_properties();
        }
        rearrange(false);
    }

    void on_prop(const XPropertyEvent& e) {
        if (e.window == root && (e.atom == XA_WM_NAME || e.atom == net_name)) {
            update_status();
            draw_bar();
            XFlush(dpy);
            return;
        }
        if (e.atom == XA_WM_NAME || e.atom == net_name) {
            const Loc loc = locate(e.window);
            if (loc) {
                clients[loc.ws][loc.idx].title = get_title(e.window);
                if (loc.ws == ws && loc.idx == focus[ws]) {
                    draw_bar();
                    XFlush(dpy);
                }
            }
        }
    }

    void on_expose(const XExposeEvent& e) {
        if (e.window == bar_win && e.count == 0) {
            draw_bar();
            XFlush(dpy);
            return;
        }
        if (e.window == bar_line_win && e.count == 0) {
            XClearWindow(dpy, bar_line_win);
            XFlush(dpy);
        }
    }

    void dispatch(const XEvent& e) {
        switch (e.type) {
            case KeyPress: on_key(e.xkey); break;
            case ButtonPress: on_btn(e.xbutton); break;
            case MapRequest: on_map(e.xmaprequest); break;
            case DestroyNotify: on_destroy(e.xdestroywindow); break;
            case UnmapNotify: on_unmap(e.xunmap); break;
            case ConfigureRequest: on_cfg_request(e.xconfigurerequest); break;
            case ConfigureNotify: on_configure_notify(e.xconfigure); break;
            case PropertyNotify: on_prop(e.xproperty); break;
            case Expose: on_expose(e.xexpose); break;
            case MappingNotify: on_mapping(e.xmapping); break;
            default: break;
        }
    }
};

}

int main() {
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) return 1;
    WM wm(dpy);
    if (!wm.setup()) { XCloseDisplay(dpy); return 1; }
    wm.loop();
    XCloseDisplay(dpy);
    return 0;
}
