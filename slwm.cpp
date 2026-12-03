// slwm.cpp
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <X11/Xlib.h>
#include <X11/Xproto.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>

#include "slwm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct Rect { int x = 0, y = 0, w = 0, h = 0; };

struct Client {
    Window win = None;
    Rect r{};
    std::string title;
    bool floating = false;
    bool fullscreen = false;
    int unmap_skip = 0;
};

struct Loc {
    int ws = -1, idx = -1;
    explicit operator bool() const { return ws >= 0 && idx >= 0; }
};

static unsigned int clean_mods(unsigned int s) {
    return s & ~(LockMask | Mod2Mask | Mod3Mask | Mod5Mask);
}

static void run_cmd(const char* cmd) {
    if (!cmd || !*cmd) return;
    if (fork() == 0) {
        setsid();
        execl("/bin/sh", "sh", "-c", cmd, nullptr);
        _exit(127);
    }
}

class WM {
public:
    explicit WM(Display* d)
        : dpy(d), root(DefaultRootWindow(d)), scr(DefaultScreen(d)),
          sw(DisplayWidth(d, scr)), sh(DisplayHeight(d, scr)),
          mode(slwm_cfg::LayoutMode::Tiling) {
        focus.fill(-1);
        split_ratios.fill(slwm_cfg::split_ratio_default);
    }

    ~WM() {
        if (xft_draw) XftDrawDestroy(xft_draw);
        if (xft_font) XftFontClose(dpy, xft_font);
        if (bar_gc != None) XFreeGC(dpy, bar_gc);
        if (bar_win != None) XDestroyWindow(dpy, bar_win);
        if (cursor != None) XFreeCursor(dpy, cursor);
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
        net_state = XInternAtom(dpy, "_NET_WM_STATE", False);
        net_fs = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);

        Atom net_supported = XInternAtom(dpy, "_NET_SUPPORTED", False);
        Atom net_wm_check = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
        Atom utf8str = XInternAtom(dpy, "UTF8_STRING", False);
        Atom supp[] = { net_supported, net_wm_check, net_name, net_state, net_fs };
        XChangeProperty(dpy, root, net_supported, XA_ATOM, 32, PropModeReplace,
                        reinterpret_cast<unsigned char*>(supp), 5);
        Window check = XCreateSimpleWindow(dpy, root, 0, 0, 1, 1, 0, 0, 0);
        XChangeProperty(dpy, root, net_wm_check, XA_WINDOW, 32, PropModeReplace,
                        reinterpret_cast<unsigned char*>(&check), 1);
        XChangeProperty(dpy, check, net_wm_check, XA_WINDOW, 32, PropModeReplace,
                        reinterpret_cast<unsigned char*>(&check), 1);
        XChangeProperty(dpy, check, net_name, utf8str, 8, PropModeReplace,
                        reinterpret_cast<const unsigned char*>("slwm"), 4);

        XSetErrorHandler(&WM::xerr);
        XSelectInput(dpy, root, SubstructureRedirectMask | SubstructureNotifyMask | PropertyChangeMask);
        XSync(dpy, False);
        if (bad_wm) return false;

        cursor = XCreateFontCursor(dpy, XC_left_ptr);
        XDefineCursor(dpy, root, cursor);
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
            XFlush(dpy);
        }
    }

private:
    static inline bool bad_wm = false;
    static int xerr(Display*, XErrorEvent* e) {
        if (e->error_code == BadAccess && e->request_code == X_ChangeWindowAttributes) bad_wm = true;
        return 0;
    }

    Display* dpy;
    Window root;
    int scr, sw, sh;
    Cursor cursor = None;
    Atom wm_del = None, wm_protos = None, wm_take_focus = None, wm_state = None;
    Atom net_name = None, net_state = None, net_fs = None;

    Window bar_win = None;
    GC bar_gc = None;
    XftFont* xft_font = nullptr;
    XftDraw* xft_draw = nullptr;
    XftColor col_bg{}, col_mode_bg{}, col_mode{}, col_win{}, col_stat{}, col_tag{}, col_line{};
    int bar_h = 22, mode_x = 0, mode_w = 0;
    bool bar_visible = true, alive = true, gaps_enabled = true;
    int saved_gap_i = slwm_cfg::DEFAULT_GAP_INNER, saved_gap_o = slwm_cfg::DEFAULT_GAP_OUTER;

    std::string status_text;
    slwm_cfg::LayoutMode mode;
    int last_bw = -1, ws = 0, prev_ws = 0;
    std::array<std::vector<Client>, slwm_cfg::WS_COUNT> clients;
    std::array<int, slwm_cfg::WS_COUNT> focus{};
    std::array<float, slwm_cfg::WS_COUNT> split_ratios{};

    unsigned long px(unsigned long rgb) const {
        return DefaultDepth(dpy, scr) == 32 ? (0xFF000000u | (rgb & 0xFFFFFFu)) : rgb;
    }

    XftColor mkcol(unsigned long rgb) {
        XRenderColor rc{};
        rc.red = static_cast<unsigned short>(((rgb >> 16) & 0xff) * 257);
        rc.green = static_cast<unsigned short>(((rgb >> 8) & 0xff) * 257);
        rc.blue = static_cast<unsigned short>((rgb & 0xff) * 257);
        rc.alpha = 0xffff;
        XftColor c{};
        XftColorAllocValue(dpy, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr), &rc, &c);
        if (DefaultDepth(dpy, scr) == 32) c.pixel = px(rgb);
        return c;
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

    void tx(const std::string& s, XftColor* col, unsigned long gpx, int x, int y) {
        if (s.empty()) return;
        if (xft_draw && xft_font && col) {
            XftDrawStringUtf8(xft_draw, col, xft_font, x, y, reinterpret_cast<const FcChar8*>(s.c_str()), static_cast<int>(s.size()));
        } else {
            XSetForeground(dpy, bar_gc, px(gpx));
            XDrawString(dpy, bar_win, bar_gc, x, y, s.c_str(), static_cast<int>(s.size()));
        }
    }

    int bar_y() const { return slwm_cfg::bar_bottom ? std::max(0, sh - bar_h) : 0; }
    int top_off() const { return (bar_visible && !slwm_cfg::bar_bottom) ? bar_h : 0; }
    int bot_off() const { return (bar_visible && slwm_cfg::bar_bottom) ? bar_h : 0; }

    void init_bar() {
        xft_font = XftFontOpenName(dpy, scr, slwm_cfg::font);
        if (!xft_font) xft_font = XftFontOpenName(dpy, scr, "monospace");
        const int fh = xft_font ? (xft_font->ascent + xft_font->descent) : 14;
        bar_h = fh + 2 * std::max(2, slwm_cfg::bar_pad_v);

        XSetWindowAttributes wa{};
        wa.background_pixel = px(slwm_cfg::default_theme.bar_bg);
        wa.override_redirect = True;
        wa.event_mask = ExposureMask | ButtonPressMask;
        bar_win = XCreateWindow(dpy, root, 0, bar_y(), static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h),
                                0, DefaultDepth(dpy, scr), InputOutput, DefaultVisual(dpy, scr),
                                CWBackPixel | CWOverrideRedirect | CWEventMask, &wa);
        bar_gc = XCreateGC(dpy, bar_win, 0, nullptr);
        if (xft_font) {
            xft_draw = XftDrawCreate(dpy, bar_win, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr));
            col_bg = mkcol(slwm_cfg::default_theme.bar_bg);
            col_mode_bg = mkcol(slwm_cfg::default_theme.bar_mode_bg);
            col_mode = mkcol(slwm_cfg::default_theme.bar_mode_fg);
            col_win = mkcol(slwm_cfg::default_theme.bar_win_fg);
            col_stat = mkcol(slwm_cfg::default_theme.bar_status_fg);
            col_tag = mkcol(slwm_cfg::default_theme.bar_tag_fg);
            col_line = mkcol(slwm_cfg::default_theme.bar_line_col);
        }
        const Atom dock = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
        const Atom wtype = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
        const Atom above = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
        XChangeProperty(dpy, bar_win, wtype, XA_ATOM, 32, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(&dock), 1);
        XChangeProperty(dpy, bar_win, net_state, XA_ATOM, 32, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(&above), 1);
        XMapRaised(dpy, bar_win);
        update_status();
    }

    void update_status() {
        char* name = nullptr;
        status_text.clear();
        if (XFetchName(dpy, root, &name) && name) {
            status_text = name;
            XFree(name);
            while (!status_text.empty() && (status_text.back() == '\n' || status_text.back() == '\r')) status_text.pop_back();
            if (status_text == slwm_cfg::status_default) status_text.clear();
        }
    }

    Rect usable() const {
        const int top = top_off(), bot = bot_off();
        const int ah = std::max(2, sh - top - bot);
        const int go = std::clamp(slwm_cfg::gap_outer, 0, std::max(0, sw / 2 - 1));
        const int gy = std::clamp(slwm_cfg::gap_outer, 0, std::max(0, ah / 2 - 1));
        return {go, top + gy, std::max(2, sw - 2 * go), std::max(2, ah - 2 * gy)};
    }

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
        const int bw = c.fullscreen ? 0 : std::max(0, slwm_cfg::border_width);
        const int cw = std::max(1, r.w - 2 * bw);
        const int ch = std::max(1, r.h - 2 * bw);
        XMoveResizeWindow(dpy, c.win, r.x, r.y, static_cast<unsigned int>(cw), static_cast<unsigned int>(ch));
        send_notify(c.win, r.x, r.y, cw, ch, bw);
    }

    std::vector<int> tiled_ids() const {
        std::vector<int> ids;
        ids.reserve(clients[ws].size());
        for (size_t i = 0; i < clients[ws].size(); ++i) {
            const Client& c = clients[ws][i];
            if (!c.floating && !c.fullscreen) ids.push_back(static_cast<int>(i));
        }
        return ids;
    }

    bool monocle() const { return mode == slwm_cfg::LayoutMode::Monocle; }

    bool bsp() const { return mode == slwm_cfg::LayoutMode::BSP; }

    void tile_tiled(const std::vector<int>& ids, Rect area, float ratio) {
        const int n = static_cast<int>(ids.size());
        if (n <= 0) return;
        if (n == 1) {
            set_geom({ws, ids[0]}, area);
            return;
        }
        if (n == 4) {
            // 2x2 grid tiling
            const int gap = slwm_cfg::gap_inner;
            const int qw = (area.w - 3 * gap) / 2;
            const int qh = (area.h - 3 * gap) / 2;
            for (int i = 0; i < 4; ++i) {
                int row = i / 2;
                int col = i % 2;
                int x = area.x + col * (qw + gap);
                int y = area.y + row * (qh + gap);
                set_geom({ws, ids[i]}, {x, y, qw + gap, qh + gap});
            }
            return;
        }
        const int gap = std::clamp(slwm_cfg::gap_inner, 0, std::max(0, area.w - 2));
        const int span = std::max(2, area.w - gap);
        const int minp = std::max(1, slwm_cfg::min_pane_px);
        const int master_w = (span >= 2 * minp)
            ? std::clamp(static_cast<int>(span * ratio), minp, span - minp)
            : std::clamp(static_cast<int>(span * ratio), 1, span - 1);
        const int stack_w = std::max(1, span - master_w);
        set_geom({ws, ids[0]}, {area.x, area.y, master_w, area.h});

        const int s_cnt = n - 1;
        const int vgap = std::clamp(slwm_cfg::gap_inner, 0, std::max(0, area.h / std::max(1, s_cnt) - 1));
        const int total_vgap = vgap * std::max(0, s_cnt - 1);
        const int avail_h = std::max(s_cnt, area.h - total_vgap);
        const int base_h = avail_h / s_cnt;
        const int rem_h = avail_h % s_cnt;
        int cur_y = area.y;
        for (int i = 0; i < s_cnt; ++i) {
            const int h = base_h + (i < rem_h ? 1 : 0);
            set_geom({ws, ids[1 + i]}, {area.x + master_w + gap, cur_y, stack_w, h});
            cur_y += h + vgap;
        }
    }

    void tile_bsp(const std::vector<int>& ids, Rect area, float ratio) {
        const int n = static_cast<int>(ids.size());
        if (n <= 0) return;
        if (n == 1) {
            set_geom({ws, ids[0]}, area);
            return;
        }
        if (n == 4) {
            // 2x2 grid: split area into quadrants
            const int gap = slwm_cfg::gap_inner;
            const int qw = (area.w - 3 * gap) / 2;  // quadrant width
            const int qh = (area.h - 3 * gap) / 2;  // quadrant height
            for (int i = 0; i < 4; ++i) {
                int row = i / 2;
                int col = i % 2;
                int x = area.x + col * (qw + gap);
                int y = area.y + row * (qh + gap);
                set_geom({ws, ids[i]}, {x, y, qw + gap, qh + gap});
            }
            return;
        }
        bool horizontal = (area.w > area.h);
        const int gap = std::clamp(slwm_cfg::gap_inner, 0, std::max(0, horizontal ? area.w : area.h) - 1);
        if (horizontal && n >= 2) {
            const int master_w = std::max(1, static_cast<int>(area.w * ratio));
            const int stack_w = std::max(1, area.w - master_w - gap);
            set_geom({ws, ids[0]}, {area.x, area.y, master_w, area.h});
            Rect stack_area{area.x + master_w + gap, area.y, stack_w, area.h};
            std::vector<int> stack_ids(ids.begin() + 1, ids.end());
            tile_bsp(stack_ids, stack_area, ratio);
        } else {
            const int master_h = std::max(1, static_cast<int>(area.h * ratio));
            const int stack_h = std::max(1, area.h - master_h - gap);
            set_geom({ws, ids[0]}, {area.x, area.y, area.w, master_h});
            Rect stack_area{area.x, area.y + master_h + gap, area.w, stack_h};
            std::vector<int> stack_ids(ids.begin() + 1, ids.end());
            tile_bsp(stack_ids, stack_area, ratio);
        }
    }

    void sync_borders() {
        const int bw = std::max(0, slwm_cfg::border_width);
        if (bw == last_bw) return;
        last_bw = bw;
        for (auto& list : clients)
            for (auto& c : list)
                XSetWindowBorderWidth(dpy, c.win, static_cast<unsigned int>(c.fullscreen ? 0 : bw));
    }

    void restack(bool raise_focused) {
        auto& cs = clients[ws];
        const int f = focus[ws];
        const bool valid = f >= 0 && f < static_cast<int>(cs.size());
        for (size_t i = 0; i < cs.size(); ++i) {
            if (cs[i].floating && !cs[i].fullscreen) XRaiseWindow(dpy, cs[i].win);
        }
        if (valid && (monocle() || raise_focused)) XRaiseWindow(dpy, cs[f].win);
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
        focus[ws] = ci;
        auto& cs = clients[ws];
        for (size_t i = 0; i < cs.size(); ++i) {
            unsigned long col = (static_cast<int>(i) == ci) ? slwm_cfg::default_theme.border_focused
                                                             : slwm_cfg::default_theme.border_unfocused;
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
        restack(raise);
        draw_bar();
    }

    void apply_fullscreen(const Loc& loc, bool on) {
        Client& c = clients[loc.ws][loc.idx];
        c.fullscreen = on;
        if (on) {
            XUngrabButton(dpy, AnyButton, AnyModifier, c.win);
            XSetWindowBorderWidth(dpy, c.win, 0);
            XMoveResizeWindow(dpy, c.win, 0, 0, static_cast<unsigned int>(sw), static_cast<unsigned int>(sh));
            send_notify(c.win, 0, 0, sw, sh, 0);
            c.r = {0, 0, sw, sh};
            if (net_state != None && net_fs != None)
                XChangeProperty(dpy, c.win, net_state, XA_ATOM, 32, PropModeReplace,
                                reinterpret_cast<const unsigned char*>(&net_fs), 1);
        } else {
            grab_btns(c.win);
            XSetWindowBorderWidth(dpy, c.win, static_cast<unsigned int>(std::max(0, slwm_cfg::border_width)));
            if (net_state != None) XDeleteProperty(dpy, c.win, net_state);
        }
    }

    void set_fullscreen(const Loc& loc, bool on) {
        if (!loc) return;
        Client& c = clients[loc.ws][loc.idx];
        if (c.fullscreen == on) return;
        apply_fullscreen(loc, on);
        if (loc.ws == ws) rearrange(true);
    }

    void toggle_fullscreen() {
        const int ci = focus[ws];
        if (ci >= 0) set_fullscreen({ws, ci}, !clients[ws][ci].fullscreen);
    }

    void rearrange(bool raise) {
        sync_borders();
        const Rect area = usable();
        auto& cs = clients[ws];
        const std::vector<int> ids = tiled_ids();
        if (monocle()) {
            for (int id : ids) set_geom({ws, id}, area);
        } else if (bsp()) {
            tile_bsp(ids, area, split_ratios[ws]);
        } else {
            tile_tiled(ids, area, split_ratios[ws]);
        }
        for (size_t i = 0; i < cs.size(); ++i) {
            if (cs[i].fullscreen) {
                XSetWindowBorderWidth(dpy, cs[i].win, 0);
                XMoveResizeWindow(dpy, cs[i].win, 0, 0, static_cast<unsigned int>(sw), static_cast<unsigned int>(sh));
                send_notify(cs[i].win, 0, 0, sw, sh, 0);
                cs[i].r = {0, 0, sw, sh};
            } else if (cs[i].floating) {
                if (cs[i].r.w <= 0 || cs[i].r.h <= 0) {
                    cs[i].r = {area.x + area.w / 6, area.y + area.h / 6,
                               std::max(slwm_cfg::float_min_w, slwm_cfg::float_default_w),
                               std::max(slwm_cfg::float_min_h, slwm_cfg::float_default_h)};
                }
                cs[i].r = clamp_float(cs[i].r);
                set_geom({ws, static_cast<int>(i)}, cs[i].r);
            }
        }
        if (focus[ws] >= 0 && focus[ws] < static_cast<int>(cs.size())) set_focus(focus[ws], raise);
        else { restack(raise); draw_bar(); }
        XFlush(dpy);
    }

    void grab_btns(Window w) {
        XUngrabButton(dpy, AnyButton, AnyModifier, w);
        XGrabButton(dpy, AnyButton, AnyModifier, w, False, ButtonPressMask, GrabModeSync, GrabModeAsync, None, None);
        constexpr unsigned int locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
        for (unsigned int lk : locks) {
            XGrabButton(dpy, Button1, slwm_cfg::MOD | lk, w, False,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None);
            XGrabButton(dpy, Button3, slwm_cfg::MOD | lk, w, False,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, None, None);
        }
    }

    void grab_keys() {
        XUngrabKey(dpy, AnyKey, AnyModifier, root);
        constexpr unsigned int locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
        for (const auto& kb : slwm_cfg::keybinds) {
            KeyCode kc = XKeysymToKeycode(dpy, kb.sym);
            if (!kc) continue;
            for (unsigned int lk : locks) XGrabKey(dpy, kc, kb.mods | lk, root, True, GrabModeAsync, GrabModeAsync);
        }
    }

    void attach_client(Window w) {
        XSelectInput(dpy, w, PropertyChangeMask);
        grab_btns(w);
        Client c{};
        c.win = w;
        c.title = get_title(w);
        c.floating = (mode == slwm_cfg::LayoutMode::Floating);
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
            if (kids[i] == bar_win) continue;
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
        for (auto& c : clients[ws]) { c.unmap_skip = 1; set_wm_state(c.win, IconicState); XUnmapWindow(dpy, c.win); }
        prev_ws = ws;
        ws = n;
        for (auto& c : clients[ws]) { set_wm_state(c.win, NormalState); XMapWindow(dpy, c.win); }
        rearrange(true);
    }

    void send_ws(int n) {
        if (n < 0 || n >= slwm_cfg::WS_COUNT || n == ws) return;
        const int ci = focus[ws];
        if (ci < 0) return;
        Client c = std::move(clients[ws][ci]);
        clients[ws].erase(clients[ws].begin() + ci);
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

    std::string get_title(Window w) const {
        std::string t;
        if (net_name != None) {
            Atom type = None; int fmt = 0; unsigned long n = 0, left = 0; unsigned char* p = nullptr;
            if (XGetWindowProperty(dpy, w, net_name, 0, 128, False, AnyPropertyType, &type, &fmt, &n, &left, &p) == Success && p) {
                t.assign(reinterpret_cast<char*>(p), n);
                XFree(p);
            }
        }
        if (t.empty()) {
            char* nm = nullptr;
            if (XFetchName(dpy, w, &nm) && nm) { t = nm; XFree(nm); }
        }
        return t;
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

    void draw_bar() {
        if (bar_win == None) return;
        if (xft_draw) XftDrawRect(xft_draw, &col_bg, 0, 0, static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h));
        else { XSetForeground(dpy, bar_gc, px(slwm_cfg::default_theme.bar_bg)); XFillRectangle(dpy, bar_win, bar_gc, 0, 0, static_cast<unsigned int>(sw), static_cast<unsigned int>(bar_h)); }

        const int pad = std::max(4, slwm_cfg::bar_pad_h);
        const int y = xft_font ? ((bar_h - (xft_font->ascent + xft_font->descent)) / 2 + xft_font->ascent) : bar_h / 2 + 4;
        int x = 0;
        for (int i = 0; i < slwm_cfg::WS_COUNT; ++i) {
            std::string tag = slwm_cfg::ws_names[i];
            const int wtag = tw(tag) + 2 * pad;
            const bool cur = (i == ws);
            if (xft_draw) XftDrawRect(xft_draw, cur ? &col_mode_bg : &col_bg, x, 0, static_cast<unsigned int>(wtag), static_cast<unsigned int>(bar_h));
            else { XSetForeground(dpy, bar_gc, px(cur ? slwm_cfg::default_theme.bar_mode_bg : slwm_cfg::default_theme.bar_bg)); XFillRectangle(dpy, bar_win, bar_gc, x, 0, static_cast<unsigned int>(wtag), static_cast<unsigned int>(bar_h)); }
            tx(tag, cur ? &col_mode : &col_tag, cur ? slwm_cfg::default_theme.bar_mode_fg : slwm_cfg::default_theme.bar_tag_fg, x + pad, y);
            if (!cur && !clients[i].empty()) {
                if (xft_draw) XftDrawRect(xft_draw, &col_mode_bg, x, 0, static_cast<unsigned int>(wtag), 2);
                else { XSetForeground(dpy, bar_gc, px(slwm_cfg::default_theme.bar_mode_bg)); XFillRectangle(dpy, bar_win, bar_gc, x, 0, static_cast<unsigned int>(wtag), 2); }
            }
            x += wtag;
        }

        const char* ml = slwm_cfg::label_tiling;
        if (focus[ws] >= 0 && focus[ws] < static_cast<int>(clients[ws].size())) {
            const Client& fc = clients[ws][focus[ws]];
            if (fc.fullscreen) ml = slwm_cfg::label_fullscreen;
            else if (fc.floating) ml = slwm_cfg::label_floating;
            else if (monocle()) ml = slwm_cfg::label_monocle;
        } else if (monocle()) ml = slwm_cfg::label_monocle;
        else if (mode == slwm_cfg::LayoutMode::Floating) ml = slwm_cfg::label_floating;
        else if (mode == slwm_cfg::LayoutMode::BSP) ml = slwm_cfg::label_bsp;
        std::string mlabel = ml ? ml : "[]=";
        mode_x = x;
        mode_w = tw(mlabel) + 2 * pad;
        if (xft_draw) XftDrawRect(xft_draw, &col_mode_bg, x, 0, static_cast<unsigned int>(mode_w), static_cast<unsigned int>(bar_h));
        else { XSetForeground(dpy, bar_gc, px(slwm_cfg::default_theme.bar_mode_bg)); XFillRectangle(dpy, bar_win, bar_gc, x, 0, static_cast<unsigned int>(mode_w), static_cast<unsigned int>(bar_h)); }
        tx(mlabel, &col_mode, slwm_cfg::default_theme.bar_mode_fg, x + pad, y);
        x += mode_w;

        std::string right = status_text.empty() ? slwm_cfg::status_default : status_text;
        const int rw = tw(right) + 2 * pad;
        const int sx = std::max(x, sw - rw);
        if (sx < sw) {
            if (xft_draw) XftDrawRect(xft_draw, &col_bg, sx, 0, static_cast<unsigned int>(sw - sx), static_cast<unsigned int>(bar_h));
            else { XSetForeground(dpy, bar_gc, px(slwm_cfg::default_theme.bar_bg)); XFillRectangle(dpy, bar_win, bar_gc, sx, 0, static_cast<unsigned int>(sw - sx), static_cast<unsigned int>(bar_h)); }
            tx(right, &col_stat, slwm_cfg::default_theme.bar_status_fg, sw - pad - tw(right), y);
        }

        std::string title;
        if (focus[ws] >= 0 && focus[ws] < static_cast<int>(clients[ws].size())) title = clients[ws][focus[ws]].title;
        if (!title.empty() && sx > x + 2 * pad) {
            while (!title.empty() && tw(title) > (sx - x - 2 * pad)) title.pop_back();
            tx(title, &col_win, slwm_cfg::default_theme.bar_win_fg, x + pad, y);
        }

        const int ly = slwm_cfg::bar_bottom ? 0 : bar_h - 2;
        if (xft_draw) XftDrawRect(xft_draw, &col_line, 0, ly, static_cast<unsigned int>(sw), 2);
        else { XSetForeground(dpy, bar_gc, px(slwm_cfg::default_theme.bar_line_col)); XFillRectangle(dpy, bar_win, bar_gc, 0, ly, static_cast<unsigned int>(sw), 2); }
    }

    void focus_step(int dir) {
        auto& cs = clients[ws];
        if (cs.size() < 2) return;
        const int n = static_cast<int>(cs.size());
        const int cur = focus[ws];
        const int next = cur < 0 ? (dir > 0 ? 0 : n - 1) : (cur + dir + n) % n;
        set_focus(next, true);
        XFlush(dpy);
    }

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
        if (monocle() && !clients[ws][cur].floating) {
            const std::vector<int> ids = tiled_ids();
            auto it = std::find(ids.begin(), ids.end(), cur);
            if (it == ids.end() || ids.size() < 2) return;
            const int step = (dx > 0 || dy > 0) ? 1 : -1;
            const size_t pos = static_cast<size_t>(it - ids.begin());
            set_focus(ids[(pos + ids.size() + step) % ids.size()], true);
            XFlush(dpy);
            return;
        }
        const int tgt = directional(dx, dy);
        if (tgt >= 0) { set_focus(tgt, true); XFlush(dpy); }
    }

    void move_dir(int dx, int dy) {
        const int cur = focus[ws];
        if (cur < 0 || clients[ws][cur].fullscreen) return;
        if (clients[ws][cur].floating) {
            Rect r = clients[ws][cur].r;
            const int st = std::max(1, slwm_cfg::float_move_step);
            if (dx < 0) r.x -= st;
            if (dx > 0) r.x += st;
            if (dy < 0) r.y -= st;
            if (dy > 0) r.y += st;
            clients[ws][cur].r = clamp_float(r);
            set_geom({ws, cur}, clients[ws][cur].r);
            set_focus(cur, true);
            XFlush(dpy);
            return;
        }
        if (monocle()) {
            const std::vector<int> ids = tiled_ids();
            auto it = std::find(ids.begin(), ids.end(), cur);
            if (it == ids.end() || ids.size() < 2) return;
            const int step = (dx > 0 || dy > 0) ? 1 : -1;
            const size_t pos = static_cast<size_t>(it - ids.begin());
            const int other = ids[(pos + ids.size() + step) % ids.size()];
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

    void resize_focused(int dx, int dy) {
        const int ci = focus[ws];
        if (ci < 0 || clients[ws][ci].fullscreen) return;
        if (clients[ws][ci].floating) {
            Rect r = clients[ws][ci].r;
            r.w = std::max(slwm_cfg::float_min_w, r.w + dx * slwm_cfg::float_resize_step);
            r.h = std::max(slwm_cfg::float_min_h, r.h + dy * slwm_cfg::float_resize_step);
            clients[ws][ci].r = clamp_float(r);
            set_geom({ws, ci}, clients[ws][ci].r);
            set_focus(ci, true);
            XFlush(dpy);
            return;
        }
        if (monocle()) return;
        const std::vector<int> ids = tiled_ids();
        if (ids.size() < 2) return;
        if (dx == 0) return;
        split_ratios[ws] = std::clamp(
            split_ratios[ws] + dx * slwm_cfg::split_ratio_step,
            slwm_cfg::split_ratio_min,
            slwm_cfg::split_ratio_max
        );
        rearrange(true);
    }

    void position_float_window(int idx) {
        auto& cs = clients[ws];
        if (idx < 0 || idx >= static_cast<int>(cs.size())) return;
        Client& c = cs[idx];
        const Rect a = usable();
        const int w = std::clamp(c.r.w > 0 ? c.r.w : slwm_cfg::float_default_w,
                                std::min(slwm_cfg::float_min_w, a.w), a.w);
        const int h = std::clamp(c.r.h > 0 ? c.r.h : slwm_cfg::float_default_h,
                                std::min(slwm_cfg::float_min_h, a.h), a.h);
        const int x = a.x + (a.w - w) / 2;
        const int y = a.y + (a.h - h) / 2;
        c.r = clamp_float({x, y, w, h});
        set_geom({ws, idx}, c.r);
    }

    void set_mode(slwm_cfg::LayoutMode m) {
        mode = m;
        if (mode == slwm_cfg::LayoutMode::Floating) {
            for (auto& c : clients[ws]) {
                if (!c.fullscreen) c.floating = true;
            }
            rearrange(true);
            if (focus[ws] >= 0 && focus[ws] < static_cast<int>(clients[ws].size())) {
                position_float_window(focus[ws]);
                set_focus(focus[ws], true);
            }
        } else if (bsp()) {
            rearrange(true);
        } else {
            for (auto& c : clients[ws]) {
                if (!c.fullscreen) c.floating = false;
            }
            rearrange(true);
        }
    }

    void toggle_mode() {
        if (mode == slwm_cfg::LayoutMode::Tiling) set_mode(slwm_cfg::LayoutMode::BSP);
        else if (mode == slwm_cfg::LayoutMode::BSP) set_mode(slwm_cfg::LayoutMode::Floating);
        else if (mode == slwm_cfg::LayoutMode::Floating) set_mode(slwm_cfg::LayoutMode::Monocle);
        else set_mode(slwm_cfg::LayoutMode::Tiling);
        XFlush(dpy);
    }

    void toggle_tile_float() {
        auto& cs = clients[ws];
        const int ci = focus[ws];
        if (ci >= 0 && ci < static_cast<int>(cs.size()) && !cs[ci].fullscreen) {
            if (cs[ci].floating) {
                cs[ci].floating = false;
                if (mode == slwm_cfg::LayoutMode::Floating) mode = slwm_cfg::LayoutMode::Tiling;
                else if (mode == slwm_cfg::LayoutMode::BSP) mode = slwm_cfg::LayoutMode::Tiling;
                rearrange(true);
                set_focus(ci, true);
            } else {
                cs[ci].floating = true;
                rearrange(true);
                position_float_window(ci);
                set_focus(ci, true);
            }
            XFlush(dpy);
            return;
        }
        if (mode == slwm_cfg::LayoutMode::Floating) set_mode(slwm_cfg::LayoutMode::Tiling);
        else if (mode == slwm_cfg::LayoutMode::BSP) set_mode(slwm_cfg::LayoutMode::Tiling);
        else set_mode(slwm_cfg::LayoutMode::Floating);
        XFlush(dpy);
    }

    void reset_defaults() {
        slwm_cfg::gap_inner = slwm_cfg::DEFAULT_GAP_INNER;
        slwm_cfg::gap_outer = slwm_cfg::DEFAULT_GAP_OUTER;
        slwm_cfg::border_width = slwm_cfg::DEFAULT_BORDER_WIDTH;
        gaps_enabled = true;
        split_ratios[ws] = slwm_cfg::split_ratio_default;
        mode = slwm_cfg::default_mode;
        for (auto& c : clients[ws]) {
            if (!c.fullscreen) c.floating = (mode == slwm_cfg::LayoutMode::Floating);
        }
        rearrange(true);
    }

    void exec_action(const slwm_cfg::KeyBind& kb) {
        switch (kb.action) {
        case slwm_cfg::Action::ActNone: break;
        case slwm_cfg::Action::SpawnTerminal: run_cmd(slwm_cfg::terminal); break;
        case slwm_cfg::Action::SpawnLauncher: run_cmd(slwm_cfg::launcher); break;
        case slwm_cfg::Action::SpawnCustom: run_cmd(kb.cmd); break;
        case slwm_cfg::Action::CloseWindow: kill_client(); break;
        case slwm_cfg::Action::ResetDefaults: reset_defaults(); break;
        case slwm_cfg::Action::QuitWM: alive = false; break;
        case slwm_cfg::Action::PrevWorkspace: go_ws(prev_ws); break;
        case slwm_cfg::Action::WorkspaceSwitch: go_ws(kb.arg_int); break;
        case slwm_cfg::Action::WorkspaceMove: send_ws(kb.arg_int); break;
        case slwm_cfg::Action::ToggleFullscreen: toggle_fullscreen(); break;
        case slwm_cfg::Action::ToggleBar:
            bar_visible = !bar_visible;
            if (bar_visible) XMapRaised(dpy, bar_win); else XUnmapWindow(dpy, bar_win);
            rearrange(false);
            break;
        case slwm_cfg::Action::ToggleMonocle: set_mode(mode == slwm_cfg::LayoutMode::Monocle ? slwm_cfg::LayoutMode::Tiling : slwm_cfg::LayoutMode::Monocle); break;
        case slwm_cfg::Action::ToggleTileFloat: toggle_tile_float(); break;
        case slwm_cfg::Action::ModeCycle: toggle_mode(); break;
        case slwm_cfg::Action::FocusNext: focus_step(1); break;
        case slwm_cfg::Action::FocusPrev: focus_step(-1); break;
        case slwm_cfg::Action::FocusLeft: focus_dir(-1, 0); break;
        case slwm_cfg::Action::FocusRight: focus_dir(1, 0); break;
        case slwm_cfg::Action::FocusUp: focus_dir(0, -1); break;
        case slwm_cfg::Action::FocusDown: focus_dir(0, 1); break;
        case slwm_cfg::Action::SwapLeft: move_dir(-1, 0); break;
        case slwm_cfg::Action::SwapRight: move_dir(1, 0); break;
        case slwm_cfg::Action::SwapUp: move_dir(0, -1); break;
        case slwm_cfg::Action::SwapDown: move_dir(0, 1); break;
        case slwm_cfg::Action::ResizeWider: resize_focused(1, 0); break;
        case slwm_cfg::Action::ResizeNarrower: resize_focused(-1, 0); break;
        case slwm_cfg::Action::ResizeTaller: resize_focused(0, 1); break;
        case slwm_cfg::Action::ResizeShorter: resize_focused(0, -1); break;
        case slwm_cfg::Action::VolUp: run_cmd(slwm_cfg::vol_up); break;
        case slwm_cfg::Action::VolDown: run_cmd(slwm_cfg::vol_down); break;
        case slwm_cfg::Action::VolMute: run_cmd(slwm_cfg::vol_mute); break;
        }
    }

    void drag_window(const Loc& loc, int sx, int sy) {
        if (XGrabPointer(dpy, root, False, PointerMotionMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, cursor, CurrentTime) != GrabSuccess) return;
        const Window target_win = clients[loc.ws][loc.idx].win;
        const Rect orig = clients[loc.ws][loc.idx].r;
        XEvent ev;
        for (;;) {
            XNextEvent(dpy, &ev);
            if (ev.type == MotionNotify) {
                while (XCheckTypedEvent(dpy, MotionNotify, &ev)) {}
                const Loc cur_loc = locate(target_win);
                if (!cur_loc) break;
                Rect r = orig;
                r.x = orig.x + (ev.xmotion.x_root - sx);
                r.y = orig.y + (ev.xmotion.y_root - sy);
                clients[cur_loc.ws][cur_loc.idx].r = clamp_float(r);
                set_geom(cur_loc, clients[cur_loc.ws][cur_loc.idx].r);
                set_focus(cur_loc.idx, true);
            } else if (ev.type == ButtonRelease) {
                break;
            } else {
                dispatch(ev);
            }
        }
        XUngrabPointer(dpy, CurrentTime);
        const Loc end_loc = locate(target_win);
        if (end_loc) set_focus(end_loc.idx, true);
        XFlush(dpy);
    }

    void drag_resize(const Loc& loc, int sx, int sy) {
        if (XGrabPointer(dpy, root, False, PointerMotionMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, cursor, CurrentTime) != GrabSuccess) return;
        const Window target_win = clients[loc.ws][loc.idx].win;
        const Rect orig = clients[loc.ws][loc.idx].r;
        XEvent ev;
        for (;;) {
            XNextEvent(dpy, &ev);
            if (ev.type == MotionNotify) {
                while (XCheckTypedEvent(dpy, MotionNotify, &ev)) {}
                const Loc cur_loc = locate(target_win);
                if (!cur_loc) break;
                Rect r = orig;
                r.w = std::max(40, orig.w + (ev.xmotion.x_root - sx));
                r.h = std::max(40, orig.h + (ev.xmotion.y_root - sy));
                clients[cur_loc.ws][cur_loc.idx].r = clamp_float(r);
                set_geom(cur_loc, clients[cur_loc.ws][cur_loc.idx].r);
                set_focus(cur_loc.idx, true);
            } else if (ev.type == ButtonRelease) {
                break;
            } else {
                dispatch(ev);
            }
        }
        XUngrabPointer(dpy, CurrentTime);
        const Loc end_loc = locate(target_win);
        if (end_loc) set_focus(end_loc.idx, true);
        XFlush(dpy);
    }

    void on_btn(const XButtonEvent& b) {
        if (b.window == bar_win) {
            const int pad = std::max(4, slwm_cfg::bar_pad_h);
            int x = 0;
            for (int i = 0; i < slwm_cfg::WS_COUNT; ++i) {
                const int wtag = tw(slwm_cfg::ws_names[i]) + 2 * pad;
                if (b.x >= x && b.x < x + wtag) { go_ws(i); return; }
                x += wtag;
            }
            if (b.x >= mode_x && b.x < mode_x + mode_w) toggle_mode();
            return;
        }
        const Window w = (b.subwindow != None && b.window == root) ? b.subwindow : b.window;
        const Loc loc = locate_inside(w);
        if (!loc || loc.ws != ws) { XAllowEvents(dpy, ReplayPointer, b.time); XFlush(dpy); return; }
        const int ci = loc.idx;
        const unsigned int m = clean_mods(b.state);
        const bool drag_move = (b.button == Button1 && m == slwm_cfg::MOD);
        const bool do_resize = (b.button == Button3 && m == slwm_cfg::MOD);
        if (!drag_move && !do_resize) {
            XAllowEvents(dpy, ReplayPointer, b.time);
            if (ci != focus[ws]) set_focus(ci, true);
            XFlush(dpy);
            return;
        }
        set_focus(ci, true);
        if (clients[ws][ci].fullscreen) return;
        if (!clients[ws][ci].floating) {
            clients[ws][ci].floating = true;
            rearrange(true);
            set_focus(ci, true);
        }
        if (do_resize) drag_resize(loc, b.x_root, b.y_root);
        else drag_window(loc, b.x_root, b.y_root);
        set_focus(ci, true);
    }

    void on_key(const XKeyEvent& k) {
        KeySym sym = XkbKeycodeToKeysym(dpy, k.keycode, 0, 0);
        const unsigned int m = clean_mods(k.state);
        for (const auto& kb : slwm_cfg::keybinds) {
            if (kb.sym == sym && clean_mods(kb.mods) == m) { exec_action(kb); return; }
        }
    }

    bool check_fullscreen_prop(Window w) const {
        if (net_state == None || net_fs == None) return false;
        Atom type = None; int fmt = 0; unsigned long n = 0, left = 0; unsigned char* p = nullptr;
        bool fs = false;
        if (XGetWindowProperty(dpy, w, net_state, 0, 16, False, XA_ATOM, &type, &fmt, &n, &left, &p) == Success && p) {
            const Atom* a = reinterpret_cast<const Atom*>(p);
            for (unsigned long i = 0; i < n; ++i) if (a[i] == net_fs) { fs = true; break; }
            XFree(p);
        }
        return fs;
    }

    void on_map(const XMapRequestEvent& e) {
        XWindowAttributes wa{};
        if (!XGetWindowAttributes(dpy, e.window, &wa)) return;
        if (wa.override_redirect || locate(e.window)) { XMapWindow(dpy, e.window); return; }
        attach_client(e.window);
        set_wm_state(e.window, NormalState);
        XMapWindow(dpy, e.window);
        XRaiseWindow(dpy, e.window);
        const Loc loc = locate(e.window);
        if (loc && check_fullscreen_prop(e.window)) { set_fullscreen(loc, true); return; }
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
        Client& c = clients[loc.ws][loc.idx];
        if (c.unmap_skip > 0) { --c.unmap_skip; return; }
        detach(loc);
        if (loc.ws == ws) rearrange(false); else draw_bar();
    }

    void on_cfg(const XConfigureRequestEvent& e) {
        const Loc loc = locate(e.window);
        const int bw = std::max(0, slwm_cfg::border_width);
        if (loc) {
            Client& c = clients[loc.ws][loc.idx];
            if (c.fullscreen) { send_notify(e.window, 0, 0, sw, sh, 0); XFlush(dpy); return; }
            if (!c.floating) {
                send_notify(e.window, c.r.x, c.r.y, std::max(1, c.r.w - 2 * bw), std::max(1, c.r.h - 2 * bw), bw);
                XFlush(dpy); return;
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
        wc.x = e.x; wc.y = e.y; wc.width = e.width; wc.height = e.height;
        wc.border_width = e.border_width; wc.sibling = e.above; wc.stack_mode = e.detail;
        XConfigureWindow(dpy, e.window, static_cast<unsigned int>(e.value_mask), &wc);
        XFlush(dpy);
    }

    void on_client(const XClientMessageEvent& e) {
        if (e.message_type == net_state && (e.data.l[1] == static_cast<long>(net_fs) || e.data.l[2] == static_cast<long>(net_fs))) {
            const Loc loc = locate(e.window);
            if (!loc) return;
            const long action = e.data.l[0];
            const bool cur = clients[loc.ws][loc.idx].fullscreen;
            bool on = cur;
            if (action == 0) on = false; else if (action == 1) on = true; else if (action == 2) on = !cur;
            set_fullscreen(loc, on);
            XFlush(dpy);
        }
    }

    void on_prop(const XPropertyEvent& e) {
        if (e.window == root && e.atom == XA_WM_NAME) { update_status(); draw_bar(); XFlush(dpy); return; }
        if (e.atom == XA_WM_NAME || e.atom == net_name) {
            const Loc loc = locate(e.window);
            if (loc) {
                clients[loc.ws][loc.idx].title = get_title(e.window);
                if (loc.ws == ws && loc.idx == focus[ws]) { draw_bar(); XFlush(dpy); }
            }
            return;
        }
        if (e.atom == net_state) {
            const Loc loc = locate(e.window);
            if (loc) {
                const bool fs = check_fullscreen_prop(e.window);
                if (fs != clients[loc.ws][loc.idx].fullscreen) set_fullscreen(loc, fs);
            }
        }
    }

    void on_expose(const XExposeEvent& e) {
        if (e.window == bar_win && e.count == 0) { draw_bar(); XFlush(dpy); }
    }

    void dispatch(const XEvent& e) {
        switch (e.type) {
        case KeyPress: on_key(e.xkey); break;
        case ButtonPress: on_btn(e.xbutton); break;
        case MapRequest: on_map(e.xmaprequest); break;
        case DestroyNotify: on_destroy(e.xdestroywindow); break;
        case UnmapNotify: on_unmap(e.xunmap); break;
        case ConfigureRequest: on_cfg(e.xconfigurerequest); break;
        case ClientMessage: on_client(e.xclient); break;
        case PropertyNotify: on_prop(e.xproperty); break;
        case Expose: on_expose(e.xexpose); break;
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