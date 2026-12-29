// A program of its own with a window in front, for looks.cpp: window.exe CLASS [typing]
#include <windows.h>
#include <string.h>
int main(int n, char** a) {
    WNDCLASSA c = {0};
    c.lpfnWndProc = DefWindowProcA, c.lpszClassName = a[1], c.hInstance = GetModuleHandleA(0);
    RegisterClassA(&c);
    HWND w = CreateWindowA(a[1], "ess-test-window", WS_POPUP | WS_VISIBLE, 0, 0, 200, 200, 0, 0, c.hInstance, 0);
    HWND e = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE, 0, 0, 90, 20, w, 0, c.hInstance, 0);
    SetForegroundWindow(w);
    SetTimer(w, 1, 50, 0);
    MSG m;
    while (GetMessageA(&m, 0, 0, 0) > 0) {
        if (m.message == WM_TIMER && GetForegroundWindow() == w) SetFocus(n > 2 ? e : w);
        DispatchMessageA(&m);
    }
    return 0;
}
