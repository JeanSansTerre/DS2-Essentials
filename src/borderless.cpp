// Borderless window: while the game is in windowed mode, its window loses its title bar and edges and fills the
// screen it's on. Nothing in the game's code changes, these are Windows' own calls on its window, and switched off
// the window is as it was.
//
// The game makes its window again when its display settings change, so this looks at it twice a second. Full screen
// is left alone: that is the game's (and Direct3D's), and the window counts again when it's back to windowed.
#include "common.h"
#include "fixes.h"
#include <shellapi.h>

namespace ess {

static const LONG EDGES = WS_CAPTION | WS_THICKFRAME;
// The thin raised or sunken edges that are left without these.
static const LONG EX_EDGES = WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE;
static const int MOST_TRIES = 6;

static HWND g_window;  // the one we changed; what it had before:
static LONG g_style, g_ex;
static RECT g_rect;

static bool framed(HWND w) { return (GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) == WS_CAPTION; }
static LONG width(const RECT& r) { return r.right - r.left; }
static LONG height(const RECT& r) { return r.bottom - r.top; }

// The biggest window of this program that isn't a message box or another window's.
static BOOL CALLBACK look_at_window(HWND w, LPARAM best) {
    DWORD pid = 0;
    wchar_t name[16];
    RECT r, b;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER)) return TRUE;
    if ((GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) || !GetWindowRect(w, &r)) return TRUE;
    if (GetClassNameW(w, name, 16) && !lstrcmpW(name, L"#32770")) return TRUE;
    HWND* out = (HWND*)best;
    if (!*out || (GetWindowRect(*out, &b) && width(r) * height(r) > width(b) * height(b))) *out = w;
    return TRUE;
}

static bool full_screen() {  // Direct3D's own, in front
    QUERY_USER_NOTIFICATION_STATE s;
    return SUCCEEDED(SHQueryUserNotificationState(&s)) && s == QUNS_RUNNING_D3D_FULL_SCREEN;
}

static void change(HWND w, LONG style, LONG ex, const RECT& r) {
    SetWindowLongW(w, GWL_EXSTYLE, ex);
    SetWindowLongW(w, GWL_STYLE, style);
    SetWindowPos(w, nullptr, r.left, r.top, width(r), height(r), SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void put_back() {
    const LONG style = GetWindowLongW(g_window, GWL_STYLE), ex = GetWindowLongW(g_window, GWL_EXSTYLE);
    change(g_window, style | (g_style & EDGES), ex | (g_ex & EX_EDGES), g_rect);
    logf("borderless window: off, the window is as it was");
}

// True while the game's window is borderless through this.
bool borderless_poll(bool on) {
    static HWND seen;      // with its edges, last time, and where
    static RECT seen_at;
    static int tries;
    static bool was;
    if (on != was) tries = 0, seen = nullptr;
    was = on;
    if (g_window && !IsWindow(g_window)) g_window = nullptr;
    if (!on && !g_window) return false;

    HWND w = g_window;
    if (!w) EnumWindows(look_at_window, (LPARAM)&w);
    // Not now: it's looked at again in half a second. A window that doesn't answer would hold us up.
    if (!w || !IsWindowVisible(w) || IsIconic(w) || IsHungAppWindow(w) || full_screen()) return false;
    RECT r;
    MONITORINFO m{};
    m.cbSize = sizeof m;
    if (!GetWindowRect(w, &r) || !GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m)) return false;
    const bool edges = framed(w), fills = EqualRect(&r, &m.rcMonitor);

    if (!on) {
        if (!edges) put_back();  // with edges, the game has made it its own again
        g_window = nullptr;
        return false;
    }
    if (!edges && !g_window) return false;  // the game has it without edges itself: full screen
    if (!edges && fills) {
        tries = 0;
        return true;
    }
    if (edges && fills) return false;  // on its way to full screen
    if (edges && (seen != w || !EqualRect(&r, &seen_at))) {  // new, or being moved: once it stays the same
        seen = w;
        seen_at = r;
        return false;
    }
    if (tries > MOST_TRIES) return false;
    if (++tries > MOST_TRIES) {
        logf("borderless window: the game keeps changing its window back, so it's left alone");
        return false;
    }
    const LONG style = GetWindowLongW(w, GWL_STYLE), ex = GetWindowLongW(w, GWL_EXSTYLE);
    if (edges) {
        g_window = w;
        g_style = style;
        g_ex = ex;
        g_rect = r;
    }
    RECT before{}, after{};
    GetClientRect(w, &before);
    change(w, style & ~EDGES, ex & ~EX_EDGES, m.rcMonitor);
    GetClientRect(w, &after);
    logf("borderless window: on, the picture went from %ldx%ld to %ldx%ld", before.right, before.bottom, after.right, after.bottom);
    return !framed(w) && GetWindowRect(w, &r) && EqualRect(&r, &m.rcMonitor);
}

}  // namespace ess
