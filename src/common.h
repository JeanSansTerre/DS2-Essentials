// Shared declarations of the DLL.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#include <stdint.h>

namespace ess {

// log.cpp: log.txt in the data folder, %LOCALAPPDATA%\ds2-essentials\.
void log_init();
void logf(const char* fmt, ...);
const wchar_t* data_dir();  // that folder, with its trailing backslash; empty if there's none
bool read_data_file(const wchar_t* name, char* text, size_t n);  // a small text file in there, as the app writes them
bool signal_app(HANDLE* held, const wchar_t* name, bool on);     // holds or drops a mutex the app looks for; true: newly held

// xinput_proxy.cpp
void xinput_game_hook();  // the game's own controller read goes through the presets' shortcuts and the deadzone

// deadzone.cpp
void deadzone_poll();  // init_thread, twice a second
void deadzone_apply(XINPUT_GAMEPAD* g);  // to what the game is about to read

// fixes.cpp
void fixes_early();  // DllMain, before the game runs: the logos, starting offline and the menu
void fixes_poll();   // init_thread, twice a second: the jump, the menu, the look presets and the window

// look.cpp
void look_poll(bool on);  // init_thread, twice a second: the look presets, switched on or off
bool xinput_read(DWORD user, XINPUT_STATE* st);  // as the game reads it, for when it doesn't
void look_pad(DWORD user, XINPUT_GAMEPAD* g);  // what the game is about to read: our shortcuts are taken out

// borderless.cpp
bool borderless_poll(bool on);  // init_thread, twice a second; true: the game's window is borderless now

// pattern.cpp: hex bytes, ?? for any, in the exe's first code section
uint8_t* find_pattern(const char* pat);

inline uintptr_t game_base() { return (uintptr_t)GetModuleHandleW(nullptr); }

}  // namespace ess
