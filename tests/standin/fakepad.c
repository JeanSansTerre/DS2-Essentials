// A system xinput1_4.dll with a controller whose sticks stand still where we want them, and whose buttons looks.cpp presses.
#include <windows.h>
#include <xinput.h>
volatile WORD g_buttons = 0x1234;
DWORD WINAPI XInputGetState(DWORD user, XINPUT_STATE* st) {
    if (user) return ERROR_DEVICE_NOT_CONNECTED;
    ZeroMemory(st, sizeof *st);
    st->Gamepad.wButtons = g_buttons;
    st->Gamepad.sThumbLX = 5000;   // 15%: inside a deadzone of 25%
    st->Gamepad.sThumbRX = 12000;  // 37%: outside
    return ERROR_SUCCESS;
}
DWORD WINAPI XInputSetState(DWORD user, XINPUT_VIBRATION* v) { return user ? 1167 : v->wLeftMotorSpeed; }
