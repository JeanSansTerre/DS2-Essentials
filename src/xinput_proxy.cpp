// The xinput1_3.dll proxy, after DS2 Photo Mode by reeleese (Apache-2.0). DarkSoulsII.exe imports
// XInputGetState (ordinal 2) and XInputSetState (ordinal 3) from xinput1_3.dll, so a DLL of that name
// in the game folder loads with the game (under Proton, add the launch option
// WINEDLLOVERRIDES="xinput1_3=n,b" %command%). Every call goes on to the system's XInput.
//
// Steam's overlay replaces the start of every XInputGetState, ours included, and answers itself. So
// for the deadzone and the look presets the game's own import is pointed at game_read, which works on whatever comes back.
#include "common.h"

namespace ess {

static HMODULE g_real;

static bool load_real() {
    if (g_real) return true;
    // xinput1_4 first: same API, and no clash with this DLL's own name.
    static const wchar_t* names[] = {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"};
    for (auto* name : names) {
        wchar_t path[MAX_PATH];
        const UINT n = GetSystemDirectoryW(path, MAX_PATH);
        if (!n || n > MAX_PATH - 32) return false;
        path[n] = L'\\';
        lstrcpyW(path + n + 1, name);
        HMODULE h = LoadLibraryW(path);
        if (h && GetProcAddress(h, "XInputGetState")) {
            g_real = h;
            logf("xinput: using the system's %ls", name);
            return true;
        }
    }
    logf("xinput: the system has none");
    return false;
}
// The system's function of that name (or ordinal), null if it has none.
template <class F>
static F real(const char* name) {
    return load_real() ? (F)(void*)GetProcAddress(g_real, name) : nullptr;
}

typedef DWORD(WINAPI* GetStateFn)(DWORD, XINPUT_STATE*);
static GetStateFn g_game_read;
static DWORD WINAPI game_read(DWORD user, XINPUT_STATE* st) {
    const DWORD r = g_game_read(user, st);
    if (r == ERROR_SUCCESS && st) {
        look_pad(user, &st->Gamepad);
        deadzone_apply(&st->Gamepad);
    }
    return r;
}

bool xinput_read(DWORD user, XINPUT_STATE* st) { return g_game_read && g_game_read(user, st) == ERROR_SUCCESS; }

void xinput_game_hook() {
    static bool tried;  // init_thread only
    if (tried) return;
    tried = true;
    uint8_t* b = (uint8_t*)game_base();
    auto* nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress) {
        for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(b + dir.VirtualAddress); d->Name; d++) {
            if (lstrcmpiA((const char*)(b + d->Name), "xinput1_3.dll") || !d->OriginalFirstThunk) continue;
            auto* name = (IMAGE_THUNK_DATA*)(b + d->OriginalFirstThunk);
            auto* slot = (IMAGE_THUNK_DATA*)(b + d->FirstThunk);
            for (; name->u1.AddressOfData; name++, slot++) {
                if (!IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal) || IMAGE_ORDINAL(name->u1.Ordinal) != 2) continue;
                DWORD old;
                if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) break;
                g_game_read = (GetStateFn)slot->u1.Function;
                InterlockedExchangePointer((void* volatile*)&slot->u1.Function, (void*)game_read);
                VirtualProtect(slot, sizeof *slot, old, &old);
                logf("xinput: the game's own read hooked");
                return;
            }
        }
    }
    logf("xinput: the game's own read not found");
}

}  // namespace ess

using ess::real;

extern "C" {

DWORD WINAPI PM_XInputGetState(DWORD user, XINPUT_STATE* st) {
    static auto f = real<ess::GetStateFn>("XInputGetState");
    return f ? f(user, st) : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI PM_XInputGetStateEx(DWORD user, XINPUT_STATE* st) {
    static auto f = real<ess::GetStateFn>((const char*)100);
    return f ? f(user, st) : PM_XInputGetState(user, st);
}

DWORD WINAPI PM_XInputSetState(DWORD user, XINPUT_VIBRATION* v) {
    static auto f = real<DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*)>("XInputSetState");
    return f ? f(user, v) : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI PM_XInputGetCapabilities(DWORD user, DWORD flags, XINPUT_CAPABILITIES* c) {
    static auto f = real<DWORD(WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*)>("XInputGetCapabilities");
    return f ? f(user, flags, c) : ERROR_DEVICE_NOT_CONNECTED;
}

void WINAPI PM_XInputEnable(BOOL on) {
    static auto f = real<void(WINAPI*)(BOOL)>("XInputEnable");
    if (f) f(on);
}

DWORD WINAPI PM_XInputGetDSoundAudioDeviceGuids(DWORD user, GUID* render, GUID* capture) {
    static auto f = real<DWORD(WINAPI*)(DWORD, GUID*, GUID*)>("XInputGetDSoundAudioDeviceGuids");
    return f ? f(user, render, capture) : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI PM_XInputGetBatteryInformation(DWORD user, BYTE type, XINPUT_BATTERY_INFORMATION* b) {
    static auto f = real<DWORD(WINAPI*)(DWORD, BYTE, XINPUT_BATTERY_INFORMATION*)>("XInputGetBatteryInformation");
    return f ? f(user, type, b) : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI PM_XInputGetKeystroke(DWORD user, DWORD reserved, PXINPUT_KEYSTROKE k) {
    static auto f = real<DWORD(WINAPI*)(DWORD, DWORD, PXINPUT_KEYSTROKE)>("XInputGetKeystroke");
    return f ? f(user, reserved, k) : ERROR_DEVICE_NOT_CONNECTED;
}

}  // extern "C"
