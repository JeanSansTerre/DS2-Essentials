// Windows checks of src/borderless.cpp on a window of its own, run by hand under wine or on Windows, on a 16:9 screen:
//   zig c++ -std=c++17 -target x86_64-windows-gnu -DUNICODE -Isrc tests/borderless_test.cpp src/borderless.cpp -luser32 -lshell32 -lole32 -luuid -lgdi32 -o t.exe
#include "common.h"
#include <stdarg.h>
#include <stdio.h>
namespace ess {
void logf(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    printf("    log: "), vprintf(fmt, a), printf("\n");
    va_end(a);
}
}
static int fails;
static void check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static volatile bool g_fight;
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_APP) {  // the game makes its window again: lp: its style, 0 to keep it
        if (lp) SetWindowLongW(w, GWL_STYLE, (LONG)lp);
        SetWindowPos(w, nullptr, 50, 60, 492, 308, SWP_NOZORDER | SWP_FRAMECHANGED);
        return 0;
    }
    if (m == WM_SIZE && g_fight) PostMessageW(w, WM_APP, 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    return DefWindowProcW(w, m, wp, lp);
}
static HWND g_w;
static DWORD WINAPI game(void*) {  // on a thread of its own, as in the game
    WNDCLASSW c{};
    c.lpfnWndProc = proc, c.lpszClassName = L"game";
    RegisterClassW(&c);
    g_w = CreateWindowExW(WS_EX_CLIENTEDGE, L"game", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 80, 652, 398, nullptr, nullptr, nullptr, nullptr);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
static RECT at() { RECT r; GetWindowRect(g_w, &r); return r; }
static bool is_at(int x, int y, int w, int h) { RECT r = at(); return r.left == x && r.top == y && r.right - r.left == w && r.bottom - r.top == h; }
static bool filled() {
    RECT c;
    GetClientRect(g_w, &c);
    const int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    return is_at(0, 0, w, h) && c.right == w && c.bottom == h;  // the picture too: no edge left
}
static bool poll(bool on, int times) {
    bool r = false;
    while (times--) r = ess::borderless_poll(on), Sleep(60);
    return r;
}
// A picture of this size, in a window with edges, then borderless: its inside, and what's around it.
static void shape(int w, int h, bool edged, int bars_x, int bars_y, const char* what) {
    if (edged) poll(false, 2);
    static int fw, fh;  // the edges, as they are
    RECT c;
    if (edged) {
        GetClientRect(g_w, &c);
        fw = at().right - at().left - c.right, fh = at().bottom - at().top - c.bottom;
    }
    SetWindowPos(g_w, nullptr, 20, 20, w + fw, h + fh, SWP_NOZORDER);
    const bool on = poll(true, 3);
    POINT p{0, 0};
    GetClientRect(g_w, &c);
    ClientToScreen(g_w, &p);
    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    Sleep(200);
    HDC dc = GetWindowDC(g_w);
    const bool black = (!bars_x && !bars_y) || GetPixel(dc, 2, 2) == 0;
    ReleaseDC(g_w, dc);
    if (p.x != bars_x || p.y != bars_y) printf("    inside at %ld,%ld %ldx%ld\n", p.x, p.y, c.right, c.bottom);
    check(on && black && is_at(0, 0, sw, sh) && p.x == bars_x && p.y == bars_y && c.right == sw - 2 * bars_x && c.bottom == sh - 2 * bars_y, what);
}
static void shapes() {
    const WNDPROC game_proc = (WNDPROC)GetWindowLongPtrW(g_w, GWLP_WNDPROC);
    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    poll(false, 1);
    shape(1280, 720, true, 0, 0, "a smaller picture of the same shape fills it");
    check((WNDPROC)GetWindowLongPtrW(g_w, GWLP_WNDPROC) == game_proc, "the game's own window procedure isn't touched then");
    shape(800, 600, true, (sw - sh * 4 / 3) / 2, 0, "4:3: bars left and right");
    shape(1024, 440, false, 0, (sh - MulDiv(sw, 440, 1024)) / 2, "the game changes only its size, to a wide one: bars above and below");
    shape(640, 480, false, (sw - sh * 4 / 3) / 2, 0, "and back to 4:3");
    shape(1280, 720, true, 0, 0, "and to the screen's shape: no bars");
    shape(800, 600, true, (sw - sh * 4 / 3) / 2, 0, "4:3 again");
    poll(false, 1);
    RECT c;
    GetClientRect(g_w, &c);
    check(c.right == 800 && c.bottom == 600 && (WNDPROC)GetWindowLongPtrW(g_w, GWLP_WNDPROC) == game_proc, "off: the picture's own size, and nothing of ours is left");
    poll(true, 3);
}
int main() {
    CreateThread(nullptr, 0, game, nullptr, 0, nullptr);
    for (int i = 0; i < 100 && !g_w; i++) Sleep(50);
    Sleep(500);
    const LONG style = GetWindowLongW(g_w, GWL_STYLE), ex = GetWindowLongW(g_w, GWL_EXSTYLE);
    check(!poll(false, 3) && is_at(100, 80, 652, 398), "off: untouched");
    check(!poll(true, 1) && is_at(100, 80, 652, 398), "on: not before the window stays the same");
    check(poll(true, 2) && filled(), "on: it fills the screen, no edges");
    check(!poll(false, 1) && is_at(100, 80, 652, 398) && GetWindowLongW(g_w, GWL_STYLE) == style && GetWindowLongW(g_w, GWL_EXSTYLE) == ex, "off again: as it was");
    poll(true, 3);
    SendMessageW(g_w, WM_APP, 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    check(poll(true, 3) && filled(), "the game made its window again: filled again");
    poll(false, 1);
    check(is_at(50, 60, 492, 308), "and off: where the game had it last");
    poll(true, 3);
    SendMessageW(g_w, WM_APP, 0, 0);
    check(poll(true, 3) && filled(), "the game only changed its size: filled again");
    ShowWindow(g_w, SW_MINIMIZE);
    check(!poll(true, 3) && IsIconic(g_w), "minimized: left alone");
    ShowWindow(g_w, SW_RESTORE);
    check(poll(true, 2) && filled(), "and back");
    shapes();
    SendMessageW(g_w, WM_APP, 0, WS_POPUP | WS_VISIBLE);
    poll(false, 1);
    SetWindowLongW(g_w, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(g_w, nullptr, 0, 0, 700, 500, SWP_NOZORDER | SWP_FRAMECHANGED);
    check(!poll(true, 4) && is_at(0, 0, 700, 500), "a window the game has without edges: left alone");
    SendMessageW(g_w, WM_APP, 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
    g_fight = true;
    poll(true, 30);
    check(is_at(50, 60, 492, 308), "a game that keeps changing it back: given up");
    printf(fails ? "%d FAILED\n" : "borderless ok\n", fails);
    return fails;
}
