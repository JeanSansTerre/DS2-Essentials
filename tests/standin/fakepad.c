// A system xinput1_4.dll with a controller whose sticks stand still where we want them.
#include <windows.h>
#include <xinput.h>
__declspec(dllexport) DWORD WINAPI XInputGetState(DWORD user, XINPUT_STATE* st) {
    if (user) return ERROR_DEVICE_NOT_CONNECTED;
    ZeroMemory(st, sizeof *st);
    st->Gamepad.wButtons = 0x1234;
    st->Gamepad.sThumbLX = 5000;   // 15%: inside a deadzone of 25%
    st->Gamepad.sThumbRX = 12000;  // 37%: outside
    return ERROR_SUCCESS;
}
__declspec(dllexport) DWORD WINAPI XInputSetState(DWORD user, XINPUT_VIBRATION* v) { return user ? 1167 : v->wLeftMotorSpeed; }
