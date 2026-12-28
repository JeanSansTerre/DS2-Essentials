// The mod: an xinput1_3.dll that the game loads from its own folder, as it reads the controller
// through a DLL of that name. It passes the controller on and does the fixes (fixes.cpp, deadzone.cpp),
// each by a settings file that the app writes. On a game version it doesn't know it only passes the
// controller on.
#include "common.h"
#include "name.h"
#include "versions.h"
#include "MinHook.h"

namespace ess {

static bool known_game() {
    const uint8_t* base = (uint8_t*)game_base();
    const uint32_t size = ((IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew))->OptionalHeader.SizeOfImage;
#ifdef _WIN64
    const GameVersion& v = SCHOLAR;
    const char* name = "Scholar of the First Sin";
#else
    const GameVersion& v = ORIGINAL;
    const char* name = "Dark Souls II";
#endif
    if (size == v.image_size) {
        logf("the game: %s %s", name, v.version);
        return true;
    }
    logf("the game: not %s %s (size %u). It's left alone.", name, v.version, size);
    return false;
}

static DWORD WINAPI init_thread(void*) {
    for (;;) {
        Sleep(500);  // first, so the game's import and code aren't touched before it has started
        deadzone_poll();
        fixes_poll();
    }
}

}  // namespace ess

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        ess::log_init();
        ess::logf(APP_NAME " " APP_VERSION " " DLL_MARK);
        if (!ess::known_game()) return TRUE;
        ess::fixes_early();
        if (MH_Initialize() != MH_OK) ess::logf("MH_Initialize failed");
        HANDLE t = CreateThread(nullptr, 0, ess::init_thread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
