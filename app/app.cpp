// The app: a small window that puts the mod (src/, an xinput1_3.dll) in the game's folder or takes it
// out again, for Scholar of the First Sin and the original Dark Souls II, starts the game, and sets the
// stick deadzone, the fixes and the look presets. The games work the same with it closed.
//
// The two DLLs are in the folder MODS next to this exe, and not inside it: many antivirus programs take a program that
// carries others for a virus. The exe knows the checksums of its own two and installs no others.
//
// When it opens it asks GitHub for the newest release, and nothing else. If that's newer, there's a button to
// update; nothing is downloaded before it's pressed. The new exe then gets its DLLs (after_update).
//
// The settings are files in %LOCALAPPDATA%\ds2-essentials\ (src/deadzone.h, src/fixes.h, src/looks.h) that the DLL
// reads; both games share them. While a fix is in place in a running game the DLL holds a named mutex,
// which is how the window can say so.
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include "uifont.h"
#include "update.h"
#include "../src/deadzone.h"
#include "../src/fixes.h"
#include "../src/looks.h"
#include "../src/name.h"
#include "../src/versions.h"
#include "../src/ds2cp.h"

enum { ID_INSTALL = 101, ID_INSTALL2, ID_LAUNCH, ID_LAUNCH2, ID_DZ_ON, ID_DEAD_LESS, ID_DEAD_MORE, ID_ANTI_LESS, ID_ANTI_MORE,
       ID_JUMP, ID_LOGOS, ID_OFFLINE, ID_MENU, ID_CLICKS, ID_BORDERLESS, ID_LOOKS, ID_PRESET, ID_RENAME, ID_DELETE, ID_OVERWRITE, ID_IMPORT, ID_EXPORT, ID_NAME, ID_CREDITS, ID_UPDATE, ID_TIMER, ID_FAST };
enum { NEWER_FOUND = WM_APP + 1, NEWER_HERE, MODS_HERE };  // from the threads that ask GitHub; lParam: a std::string, ours to delete
enum { RES_CREDITS = 12 };

static const wchar_t* DLL = L"xinput1_3.dll";
static const wchar_t* KEPT = L"xinput1_3.dll.before-ds2-essentials";  // another mod's, put back by Remove
static const wchar_t* EXE = L"DarkSoulsII.exe";
static const wchar_t* MODS = L"DS2 Essentials mods\\";  // (build.sh makes it)
// In both of our DLLs. Also how the versions before 1.3.0 know this exe when they update to it: it has to be in here.
static const char SELF[] = APP_NAME " " APP_VERSION " " DLL_MARK;

static HWND g_wnd, g_install[2], g_launch[2], g_dz_on, g_dz_step[4], g_fix[7], g_preset, g_rename, g_delete, g_overwrite, g_import, g_export, g_name, g_credits, g_update;
static std::wstring g_data;  // the settings folder, trailing backslash

// ---- small helpers
static std::wstring widen(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    w.resize(n - 1);
    return w;
}
static std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static bool is_file(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool read_file(const std::wstring& path, std::string& out, DWORD most = 64 << 20) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD size = GetFileSize(h, nullptr), got = 0;
    if (size > most) size = most;
    out.resize(size);
    const bool ok = size == 0 || (ReadFile(h, &out[0], size, &got, nullptr) && got == size);
    CloseHandle(h);
    return ok;
}
static bool write_file(const std::wstring& path, const std::string& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = data.empty() || (WriteFile(h, data.data(), (DWORD)data.size(), &put, nullptr) && put == data.size());
    CloseHandle(h);
    return ok;
}
static bool save_setting(const wchar_t* name, const std::string& text) {
    const std::wstring path = g_data + name, fresh = path + L".new";
    return write_file(fresh, text) && MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);  // whole or not at all
}
static std::string resource(int id) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA);
    HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    return g ? std::string((const char*)LockResource(g), SizeofResource(nullptr, r)) : "";
}

// ---- the two games
enum State { MISSING, UNKNOWN_VERSION, READY, INSTALLED, OLD, IDLE };
// OLD: another build of our DLL is there. IDLE: ours is there, but the game isn't the version it's for.
struct Game {
    const wchar_t* title;
    const wchar_t* steam_folder;
    const wchar_t* steam_id;
    const ess::GameVersion* version;
    const char* dll;    // its file in MODS
    uint32_t crc;       // that file's checksum, from build.sh
    const char* key;    // in games.txt, for a folder the user pointed to
    std::wstring dir;   // where DarkSoulsII.exe is, trailing backslash; empty: not found
    State state;
    bool running;
    ULONGLONG launched;  // when Launch was pressed, until the game is there
};
static Game g_games[2] = {
    {L"DSII Scholar of the First Sin", L"Dark Souls II Scholar of the First Sin", L"335300", &ess::SCHOLAR, "scholar.dll", CRC_X64, "scholar=", L"", MISSING, false, 0},
    {L"DSII Vanilla", L"Dark Souls II", L"236430", &ess::ORIGINAL, "vanilla.dll", CRC_X86, "original=", L"", MISSING, false, 0},
};

// What the exe's header says: 64-bit or not, and its size in memory (versions.h). False: not a program.
static bool exe_header(const std::wstring& path, bool* x64, uint32_t* size) {
    std::string h;
    if (!read_file(path, h, 4096) || h.size() < 0x40 || h.compare(0, 2, "MZ")) return false;
    uint32_t pe;
    memcpy(&pe, &h[0x3C], 4);
    if (pe > h.size() || h.size() - pe < 24 + 60 || h.compare(pe, 4, std::string("PE\0\0", 4))) return false;
    uint16_t magic;
    memcpy(&magic, &h[pe + 24], 2);
    memcpy(size, &h[pe + 24 + 56], 4);  // SizeOfImage, at the same place in both kinds
    *x64 = magic == 0x20B;
    return true;
}
static bool is_game(const std::wstring& dir, const Game& g) {
    bool x64;
    uint32_t size;
    return exe_header(dir + EXE, &x64, &size) && x64 == g.version->x64;
}

static std::wstring this_exe() {
    wchar_t exe[MAX_PATH] = L"";
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return exe;
}
static std::wstring mods_folder() {
    const std::wstring exe = this_exe();
    return exe.substr(0, exe.find_last_of(L"\\/") + 1) + MODS;
}
static bool right_dll(const Game& g, const std::string& dll) { return dll.find(SELF) != std::string::npos && ess::crc32(dll) == g.crc; }
static std::string mod_file(const Game& g) {  // empty: it's not there, or not this version's
    std::string dll;
    return read_file(mods_folder() + widen(g.dll), dll) && right_dll(g, dll) ? dll : "";
}

static bool ours(const std::string& dll) { return dll.find(DLL_MARK) != std::string::npos; }

static void look_at(Game& g) {
    bool x64;
    uint32_t size;
    if (g.dir.empty() || !exe_header(g.dir + EXE, &x64, &size) || x64 != g.version->x64) {
        g.state = MISSING;
        return;
    }
    std::string there;
    const bool have = read_file(g.dir + DLL, there) && ours(there);
    if (size != g.version->image_size) g.state = have ? IDLE : UNKNOWN_VERSION;
    else g.state = !have ? READY : right_dll(g, there) ? INSTALLED : OLD;
}

// Steam's folders: its own, and the libraries listed in libraryfolders.vdf ("path"  "D:\\Games").
static std::vector<std::wstring> steam_libraries() {
    std::vector<std::wstring> out;
    wchar_t path[MAX_PATH];
    DWORD n = sizeof path;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, path, &n) == ERROR_SUCCESS) {
        std::wstring p = path;
        for (wchar_t& c : p) if (c == L'/') c = L'\\';
        out.push_back(p);
    }
    out.push_back(L"C:\\Program Files (x86)\\Steam");
    std::string vdf;
    if (!read_file(out[0] + L"\\steamapps\\libraryfolders.vdf", vdf)) return out;
    for (size_t at = 0; (at = vdf.find("\"path\"", at)) != std::string::npos;) {
        at = vdf.find('"', at + 6);
        if (at == std::string::npos) break;
        std::string p;
        for (at++; at < vdf.size() && vdf[at] != '"'; at++) {
            if (vdf[at] == '\\' && at + 1 < vdf.size()) at++;
            p += vdf[at];
        }
        out.push_back(widen(p.c_str()));
    }
    return out;
}

static void find_games() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring here = exe;
    here = here.substr(0, here.find_last_of(L"\\/") + 1);
    std::string chosen;
    read_file(g_data + L"games.txt", chosen);
    const std::vector<std::wstring> libraries = steam_libraries();
    for (Game& g : g_games) {
        std::vector<std::wstring> places;
        const size_t at = chosen.find(g.key);  // (each line: the key, then the folder)
        if (at != std::string::npos) {
            const size_t from = at + strlen(g.key);
            places.push_back(widen(chosen.substr(from, chosen.find('\n', from) - from).c_str()));
        }
        places.push_back(here);
        for (const std::wstring& l : libraries) places.push_back(l + L"\\steamapps\\common\\" + g.steam_folder + L"\\Game\\");
        for (const std::wstring& p : places)
            if (is_game(p, g)) {
                g.dir = p;
                break;
            }
        look_at(g);
    }
}
static void save_chosen() {
    std::string s;
    for (const Game& g : g_games)
        if (!g.dir.empty()) s += g.key + to_utf8(g.dir) + "\n";
    save_setting(L"games.txt", s);
}

// Both games' exes have the same name: told apart by their folder.
static void see_running() {
    for (Game& g : g_games) g.running = false;
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e)) {
        if (lstrcmpiW(e.szExeFile, EXE)) continue;
        wchar_t path[MAX_PATH];
        DWORD n = MAX_PATH;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
        const bool known = p && QueryFullProcessImageNameW(p, 0, path, &n);
        if (p) CloseHandle(p);
        for (Game& g : g_games)
            if (!known || !lstrcmpiW(path, (g.dir + EXE).c_str())) g.running = true;  // can't tell: it may be either
    }
    CloseHandle(h);
}

// ---- in and out of the game's folder
static void look_again();
static std::wstring g_note;  // the line at the bottom
static void note(const std::wstring& s) {
    g_note = s;
    InvalidateRect(g_wnd, nullptr, FALSE);
}
static const wchar_t* NO_WRITE = L"Couldn't change the game's folder. Right-click this app, choose Run as administrator and try again.";

static bool get_mods(int then);
static void install(Game& g) {
    const std::string data = mod_file(g);
    if (data.empty()) {
        const wchar_t* ask = L"The folder \"DS2 Essentials mods\" isn't next to this app, or it's from another version.\n\n"
                             L"If you opened the app inside the zip, unzip everything first.\n\nDownload the mods from GitHub now?";
        if (MessageBoxW(g_wnd, ask, widen(APP_NAME).c_str(), MB_OKCANCEL | MB_ICONQUESTION) == IDOK) get_mods(&g == &g_games[1]);
        return;
    }
    const std::wstring dll = g.dir + DLL, kept = g.dir + KEPT, fresh = dll + L".new";
    std::string there;
    const bool other = is_file(dll) && !(read_file(dll, there) && ours(there));
    if (other) {
        const bool freecam = there.find("DS2 Freecam") != std::string::npos;
        const std::wstring ask = freecam
            ? L"DS2 Freecam is in this game's folder, and it already has these mods.\n\nInstalling " + widen(APP_NAME) +
                  L" turns DS2 Freecam off, until you press Remove here.\n\nInstall anyway?"
            : L"Another mod's xinput1_3.dll is in this game's folder (Durazno, maybe). Only one can work at a time.\n\n"
              L"The other one will be kept aside, and comes back when you press Remove here.\n\nInstall?";
        if (MessageBoxW(g_wnd, ask.c_str(), widen(APP_NAME).c_str(), MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    }
    if (!write_file(fresh, data)) {
        DeleteFileW(fresh.c_str());
        note(NO_WRITE);
        return;
    }
    const bool moved = !other || MoveFileExW(dll.c_str(), kept.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!moved || !MoveFileExW(fresh.c_str(), dll.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        if (other && moved) MoveFileExW(kept.c_str(), dll.c_str(), 0);  // as it was
        DeleteFileW(fresh.c_str());
        note(NO_WRITE);
        return;
    }
    note(other ? L"Installed. The xinput1_3.dll that was there is kept, and Remove puts it back."
               : L"Installed. Start the game as usual; this window can be closed.");
}

static void uninstall(Game& g) {
    const std::wstring dll = g.dir + DLL, kept = g.dir + KEPT;
    if (!DeleteFileW(dll.c_str())) {
        note(NO_WRITE);
        return;
    }
    if (!is_file(kept)) note(L"Removed. The game is as it was.");
    else if (MoveFileExW(kept.c_str(), dll.c_str(), 0)) note(L"Removed. The xinput1_3.dll that was there before is back.");
    else note(L"Removed, but the earlier xinput1_3.dll couldn't be put back. It's still in the game's folder, under a longer name.");
}

static void ask_where(Game& g) {
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = g_wnd;
    o.lpstrFilter = L"DarkSoulsII.exe\0DarkSoulsII.exe\0";
    o.lpstrFile = path;
    o.nMaxFile = MAX_PATH;
    const std::wstring title = std::wstring(L"Where is DarkSoulsII.exe of ") + g.title + L"?";
    o.lpstrTitle = title.c_str();
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&o)) return;
    std::wstring dir = path;
    dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
    if (!is_game(dir, g)) {
        note(std::wstring(L"That isn't ") + g.title + L".");
        return;
    }
    g.dir = dir;
    save_chosen();
    note(L"");
}

static bool launch(const Game& g) {  // through Steam, as from its library; without Steam's link, the exe itself
    const std::wstring link = std::wstring(L"steam://rungameid/") + g.steam_id;
    if ((INT_PTR)ShellExecuteW(g_wnd, L"open", link.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32) return true;
    return (INT_PTR)ShellExecuteW(g_wnd, L"open", (g.dir + EXE).c_str(), nullptr, g.dir.c_str(), SW_SHOWNORMAL) > 32;
}

// ---- the app's own update
#ifndef RELEASES  // another address only for trying it out
#define RELEASES L"https://github.com/JeanSansTerre/DS2-Essentials/releases/"
#endif
static std::string g_newer;  // the version that's out, if it's newer than this one
static bool g_updating;

// An empty body: it didn't work. With `sent_to`, it only asks where the address leads.
static std::string http_get(const std::wstring& url, std::string* sent_to = nullptr) {
    std::string body;
    URL_COMPONENTS u{};
    wchar_t host[256], path[2048];
    u.dwStructSize = sizeof u;
    u.lpszHostName = host, u.dwHostNameLength = 256;
    u.lpszUrlPath = path, u.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return body;
    HINTERNET s = WinHttpOpen(L"DS2 Essentials", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!s) s = WinHttpOpen(L"DS2 Essentials", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);  // before Windows 8.1
    if (s) WinHttpSetTimeouts(s, 10000, 10000, 20000, 20000);
    HINTERNET c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr;
    HINTERNET q = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (q && sent_to) WinHttpSetOption(q, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never);
    if (q && WinHttpSendRequest(q, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(q, nullptr)) {
        DWORD code = 0, n = sizeof code;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
        wchar_t to[2048];
        n = sizeof to;
        if (sent_to && WinHttpQueryHeaders(q, WINHTTP_QUERY_LOCATION, nullptr, to, &n, nullptr)) *sent_to = to_utf8(to);
        while (!sent_to && code == 200) {
            DWORD there = 0, got = 0;
            const size_t at = body.size();
            if (!WinHttpQueryDataAvailable(q, &there)) body.clear();
            if (!there || at + there > (64 << 20)) break;
            body.resize(at + there);
            if (!WinHttpReadData(q, &body[at], there, &got)) got = 0;
            body.resize(at + got);
            if (!got) break;  // cut off: the zip's checksum tells
        }
    }
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return body;
}
static void tell_window(UINT what, const std::string& s) {
    std::string* p = new std::string(s);
    if (!PostMessageW(g_wnd, what, 0, (LPARAM)p)) delete p;
}
static DWORD WINAPI look_for_newer(void*) {  // says nothing if it can't find out
    std::string to;
    http_get(RELEASES L"latest", &to);
    const std::string v = ess::version_in_address(to);
    if (ess::version_newer(v, APP_VERSION)) tell_window(NEWER_FOUND, v);
    return 0;
}
static DWORD WINAPI download_newer(void* version) {  // answers with the new app, or nothing if anything is off
    std::string* v = (std::string*)version;
    const std::wstring w = widen(v->c_str());
    std::string app = ess::unzip_only(http_get(RELEASES L"download/v" + w + L"/DS2-Essentials-" + w + L".zip"));
    if (app.compare(0, 2, "MZ") || app.find(APP_NAME " " + *v + " " DLL_MARK) == std::string::npos) app.clear();
    tell_window(NEWER_HERE, app);
    delete v;
    return 0;
}
static void in_background(LPTHREAD_START_ROUTINE what, void* with) {
    if (HANDLE t = CreateThread(nullptr, 0, what, with, 0, nullptr)) CloseHandle(t);
}
static bool game_open() {
    see_running();
    return g_games[0].running || g_games[1].running;
}
static const wchar_t* CLOSE_GAME = L"Close the game first, then press Update app.";

// The new app takes this one's place under the same name and starts; it then updates the games' folders
// (after_update). If a step fails, or the new one doesn't come up, this one goes back to its place and stays.
static const wchar_t* STARTED = L"Local\\DS2EssentialsStarted";  // set by the new one
static void become(const std::string& app) {
    const std::wstring exe = this_exe(), fresh = exe + L".new", old = exe + L".old";
    const wchar_t* failed = L"Couldn't update the app here, so nothing was changed. Move it to another folder and try again.";
    if (app.empty()) return note(L"Couldn't download the new version, so nothing was changed. Try again later.");
    if (game_open()) return note(CLOSE_GAME);
    if (!write_file(fresh, app)) {
        DeleteFileW(fresh.c_str());
        return note(failed);
    }
    // A running program can't be written over, but it can be renamed.
    if (!MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(fresh.c_str());
        return note(failed);
    }
    PROCESS_INFORMATION p{};
    STARTUPINFOW s{};
    s.cb = sizeof s;
    std::wstring line = L"\"" + exe + L"\" --updated " + std::to_wstring(GetCurrentProcessId());
    HANDLE started = CreateEventW(nullptr, TRUE, FALSE, STARTED);
    bool up = false;
    if (started && MoveFileExW(fresh.c_str(), exe.c_str(), 0) && CreateProcessW(exe.c_str(), &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) {
        const HANDLE either[2] = {started, p.hProcess};
        up = WaitForMultipleObjects(2, either, FALSE, 20000) == WAIT_OBJECT_0;
        if (up) AllowSetForegroundWindow(p.dwProcessId);
        else TerminateProcess(p.hProcess, 1), WaitForSingleObject(p.hProcess, 5000);
        CloseHandle(p.hThread);
        CloseHandle(p.hProcess);
    }
    if (started) CloseHandle(started);
    if (!up) {
        const bool back = MoveFileExW(old.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
        DeleteFileW(fresh.c_str());
        return note(back ? failed : L"Couldn't update. This app's file now ends in .old: take that off its name to get it back.");
    }
    DestroyWindow(g_wnd);
}
// Before the window. True: this is the new version, just started by the old one, which is closed by now.
static bool just_updated(const wchar_t* line) {
    const std::wstring mark = L"--updated ";
    const bool yes = !std::wstring(line).compare(0, mark.size(), mark);
    if (yes) {
        HANDLE old = OpenProcess(SYNCHRONIZE, FALSE, wcstoul(line + mark.size(), nullptr, 10));
        if (HANDLE started = OpenEventW(EVENT_MODIFY_STATE, FALSE, STARTED)) {
            SetEvent(started);
            CloseHandle(started);
        }
        if (old) {
            WaitForSingleObject(old, 15000);
            CloseHandle(old);
        }
    }
    const std::wstring old = this_exe() + L".old";
    for (int i = 0; is_file(old) && !DeleteFileW(old.c_str()) && yes && i < 20; i++) Sleep(100);
    return yes;
}
static const wchar_t* NO_MODS = L"Couldn't download the mods. Get the whole zip from GitHub, or try again later.";
static DWORD WINAPI download_mods(void*) {
    tell_window(MODS_HERE, http_get(RELEASES L"download/v" + widen(APP_VERSION) + L"/Download-DS2-Essentials-" + widen(APP_VERSION) + L".zip"));
    return 0;
}
static int g_mods_then;  // what follows once they're here: 0 or 1, install in that game; AFTER_UPDATE
enum { AFTER_UPDATE = 2 };
static bool get_mods(int then) {  // false: not a released version, so there's nothing to get
    ess::Version v;
    if (g_updating) return true;
    if (!ess::version_parse(APP_VERSION, &v)) return note(L"This is a test version. Unzip its whole zip, and open the app from there."), false;
    g_updating = true;
    g_mods_then = then;
    note(L"Downloading the mods...");
    in_background(download_mods, nullptr);
    return true;
}
static void after_update() {  // where our DLL already is
    bool all = true;
    for (const Game& g : g_games) all = all && !mod_file(g).empty();
    if (!all) {  // the old version only brought this exe
        get_mods(AFTER_UPDATE);
        return;
    }
    const bool open = game_open();
    for (Game& g : g_games) {
        if (g.state != OLD) continue;
        if (!open) install(g);
        look_at(g);
        all = all && g.state == INSTALLED;
    }
    note(L"Updated to version " + widen(APP_VERSION) + (all ? L"." : L". Close the game and press Update next to it, to finish there too."));
}
static void mods_here(const std::string& zip) {  // both or neither
    std::string dll[2];
    for (int i = 0; i < 2; i++) {
        dll[i] = ess::unzip_file(zip, to_utf8(MODS) + g_games[i].dll);
        if (!right_dll(g_games[i], dll[i])) return note(NO_MODS);
    }
    const std::wstring folder = mods_folder();
    CreateDirectoryW(folder.c_str(), nullptr);
    for (int i = 0; i < 2; i++) {
        const std::wstring path = folder + widen(g_games[i].dll), fresh = path + L".new";
        if (!write_file(fresh, dll[i]) || !MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(fresh.c_str());
            return note(L"Couldn't save the mods next to this app. Move it to another folder and try again.");
        }
    }
    look_again();
    if (g_mods_then == AFTER_UPDATE) after_update();
    else if (game_open()) note(L"Close the game first, then press Install.");
    else install(g_games[g_mods_then]);
    look_again();
}

// ---- the settings
static ess::Deadzone g_dz;
static ess::Fixes g_fixes;
static bool g_dz_working, g_jump_working, g_offline_working, g_borderless_working;  // in place in a running game now

static bool save_deadzone() {
    char text[128];
    ess::deadzone_format(g_dz, text, sizeof text);
    return save_setting(L"deadzone.txt", text);
}
static bool save_fixes() {
    char text[128];
    ess::fixes_format(g_fixes, text, sizeof text);
    return save_setting(L"fixes.txt", text);
}
static void load_settings() {
    std::string s;
    if (read_file(g_data + L"fixes.txt", s)) ess::fixes_parse(s.c_str(), &g_fixes);
    if (read_file(g_data + L"deadzone.txt", s) && ess::deadzone_parse(s.c_str(), &g_dz)) return;
    // The first time, the values of a Durazno in a game's folder are taken over, and on.
    for (const Game& g : g_games) {
        const std::wstring ini = g.dir + L"Durazno.INI";
        if (g.dir.empty() || !is_file(ini)) continue;
        const int dead = (int)GetPrivateProfileIntW(L"Controller0", L"L_Deadzone", 0, ini.c_str());  // in thousandths
        const int anti = (int)GetPrivateProfileIntW(L"Controller0", L"L_AntiDeadzone", 0, ini.c_str());
        if (anti <= 0) continue;
        g_dz.on = true;
        g_dz.dead = ess::deadzone_clamp((dead + 5) / 10);
        g_dz.anti = ess::deadzone_clamp((anti + 5) / 10);
        save_deadzone();
        return;
    }
}

// ---- the look presets: the game saves them, here they're named, chosen and deleted
static std::vector<ess::Preset> g_presets;
static int g_chosen;    // its number, 0 with none
static int g_renaming;  // the one whose name is being typed
static int g_sure, g_taking;      // the one Overwrite was pressed for once, and the one that's waiting for the game's look
static ULONGLONG g_over_until;    // how long either lasts

static const ess::Preset* chosen_preset() {
    for (const ess::Preset& p : g_presets)
        if (p.id == g_chosen) return &p;
    return nullptr;
}
static bool load_presets() {  // true: something changed
    std::vector<ess::Preset> now = ess::looks_all(g_data.c_str());
    ess::Preset c;
    const int chosen = ess::looks_chosen(g_data.c_str(), &c) ? c.id : 0;
    bool same = now.size() == g_presets.size() && chosen == g_chosen;
    for (size_t i = 0; same && i < now.size(); i++) same = now[i].id == g_presets[i].id && !strcmp(now[i].name, g_presets[i].name);
    if (same) return false;
    g_presets.swap(now);
    g_chosen = chosen;
    return true;
}
static bool recycle(const std::wstring& path) {  // to the Recycle Bin, so a slip can be undone
    std::wstring from = path + L'\0';  // (it takes a list, which ends with an empty name)
    SHFILEOPSTRUCTW op{};
    op.hwnd = g_wnd;
    op.wFunc = FO_DELETE;
    op.pFrom = from.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    return SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted && !is_file(path);
}

static bool held_by_game(const wchar_t* signal) {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, signal);
    if (!h) return GetLastError() == ERROR_ACCESS_DENIED;
    CloseHandle(h);
    return true;
}
static void show_credits() {
    const std::wstring path = g_data + L"credits.txt";
    if (!write_file(path, resource(RES_CREDITS)) ||
        ((INT_PTR)ShellExecuteW(g_wnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32 &&
         (INT_PTR)ShellExecuteW(g_wnd, L"open", L"notepad.exe", (L"\"" + path + L"\"").c_str(), nullptr, SW_SHOWNORMAL) <= 32))
        note(L"Couldn't open the credits.");
}

// ---- the window, drawn by hand
static const COLORREF BG = RGB(13, 13, 18), TEXT = RGB(236, 230, 214), DIM = RGB(170, 162, 145), ACCENT = RGB(222, 178, 92);
static const COLORREF SEL = RGB(62, 52, 35), HOT = RGB(94, 77, 47), DOWN = RGB(45, 39, 29), LINE = RGB(51, 51, 55);
static HFONT g_font, g_big;
static HBRUSH g_bg;
static int g_dpi = 96;
static HWND g_hot;  // the button under the mouse

static int px(int v) { return MulDiv(v, g_dpi, 96); }
static const int MARGIN = 20, W = 480, ROW = 31, BUTTON_H = 27, BUTTON_W = 100, GAP = 8;
static const int GAMES_TOP = 62, GAME_H = 46, GAMES_H = 2 * GAME_H;
static const int FIX_TOP = GAMES_TOP + GAMES_H + 16, HINT_TOP = FIX_TOP + 9 * ROW - 2, FIX_H = 9 * ROW + 36;
static const int PRESET_TOP = FIX_TOP + 7 * ROW, PRESET_X = MARGIN + 18, PRESET_W = W - 18, SMALL_W = (PRESET_W - 4 * GAP) / 5;
static const int STEP_W = 34, VALUE_W = 56, STEP_X = MARGIN + W - 2 * STEP_W - VALUE_W;
static const int DZ_TOP = FIX_TOP + FIX_H + 16, DZ_H = 3 * ROW + 4;
static const int NOTE_TOP = DZ_TOP + DZ_H + 13, NOTE_H = 40, HEIGHT = NOTE_TOP + NOTE_H + 6;

static void set_button(HWND b, const wchar_t* text, bool on) {
    wchar_t now[128];
    GetWindowTextW(b, now, 128);
    if (lstrcmpW(now, text)) SetWindowTextW(b, text);
    if (!!IsWindowEnabled(b) != on) EnableWindow(b, on);
}
static void refresh() {
    const bool was[2] = {g_games[0].running, g_games[1].running};
    see_running();
    for (int i = 0; i < 2; i++) {
        Game& g = g_games[i];
        if (g.running || GetTickCount64() - g.launched > 60000) g.launched = 0;
        const wchar_t* what = g.state == MISSING ? L"Find..." : g.state == INSTALLED || g.state == IDLE ? L"Remove"
                              : g.state == OLD ? L"Update" : L"Install";
        set_button(g_install[i], what, g.state == MISSING || (!g.running && g.state != UNKNOWN_VERSION));
        set_button(g_launch[i], g.running ? L"Running" : g.launched ? L"Starting..." : L"Launch", g.state != MISSING && !g.running && !g.launched);
    }
    set_button(g_dz_on, g_dz.on ? L"Turn off" : L"Turn on", true);
    for (int i = 0; i < 4; i++) {
        const int v = i < 2 ? g_dz.dead : g_dz.anti;
        set_button(g_dz_step[i], i % 2 ? L"+" : L"-", i % 2 ? v < ess::DEADZONE_MAX : v > 0);
    }
    const bool on[7] = {g_fixes.jump, g_fixes.logos, g_fixes.offline, g_fixes.menu, g_fixes.clicks, g_fixes.borderless, g_fixes.looks};
    for (int i = 0; i < 7; i++) set_button(g_fix[i], on[i] ? L"Turn off" : L"Turn on", true);
    if (!g_renaming && load_presets()) InvalidateRect(g_wnd, nullptr, FALSE);
    const ess::Preset* p = chosen_preset();
    set_button(g_preset, p ? widen(p->name).c_str() : L"No look saved yet", p != nullptr);
    set_button(g_rename, g_renaming ? L"OK" : L"Rename", p != nullptr);
    set_button(g_delete, g_renaming ? L"Cancel" : L"Delete", p != nullptr);
    set_button(g_import, L"Import", !g_renaming);
    set_button(g_export, L"Export", p != nullptr && !g_renaming);
    set_button(g_overwrite, g_sure ? L"Sure?" : g_taking ? L"..." : L"Overwrite", p != nullptr && !g_renaming && !g_taking);
    set_button(g_credits, L"Credits", true);
    set_button(g_update, g_updating ? L"Updating..." : L"Update app", !g_updating);
    if (!!(GetWindowLongW(g_update, GWL_STYLE) & WS_VISIBLE) == g_newer.empty()) ShowWindow(g_update, g_newer.empty() ? SW_HIDE : SW_SHOWNA);
    const bool dz = held_by_game(DEADZONE_SIGNAL), jump = held_by_game(JUMPFIX_SIGNAL), offline = held_by_game(OFFLINE_SIGNAL),
               borderless = held_by_game(BORDERLESS_SIGNAL);
    if (dz != g_dz_working || jump != g_jump_working || offline != g_offline_working || borderless != g_borderless_working ||
        was[0] != g_games[0].running || was[1] != g_games[1].running)
        InvalidateRect(g_wnd, nullptr, FALSE);
    g_dz_working = dz;
    g_jump_working = jump;
    g_offline_working = offline;
    g_borderless_working = borderless;
}
static void look_again() {  // at the games' folders
    for (Game& g : g_games) look_at(g);
    refresh();
    InvalidateRect(g_wnd, nullptr, FALSE);
}

static void draw_text(HDC dc, HFONT f, COLORREF c, const std::wstring& s, RECT rc, UINT how) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, s.c_str(), -1, &rc, how | DT_NOPREFIX);
}
static void draw_box(HDC dc, const RECT& rc, COLORREF fill, COLORREF edge, int round) {
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, round, round);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);
}

static std::wstring game_line(const Game& g) {
    const std::wstring v = widen(g.version->version);
    switch (g.state) {
    case MISSING: return L"Not found on this PC";
    case UNKNOWN_VERSION: return L"Only version " + v + L" is supported";
    case READY: return L"Mods not installed";
    case INSTALLED: return L"Mods installed";
    case OLD: return L"Mods installed, update needed";  // (36 letters fit beside the buttons)
    default: return L"Idle: it needs version " + v;
    }
}

static std::wstring game_title(const Game& g) {  // with its version, if that's the one it is
    return g.title + (g.state == READY || g.state == INSTALLED || g.state == OLD ? L" " + widen(g.version->version) : L"");
}

static void paint(HWND w) {
    PAINTSTRUCT ps;
    HDC screen = BeginPaint(w, &ps);
    RECT all;
    GetClientRect(w, &all);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, all.right, all.bottom);
    HGDIOBJ was_bmp = SelectObject(dc, bmp), was_font = SelectObject(dc, g_font);
    FillRect(dc, &all, g_bg);
    SetBkMode(dc, TRANSPARENT);
    const int l = px(MARGIN), r = px(MARGIN + W);
    const UINT LINE1 = DT_SINGLELINE | DT_VCENTER;

    draw_text(dc, g_big, ACCENT, widen(APP_NAME), {l, px(14), r, px(46)}, LINE1);
    SIZE name{};  // (g_big is still selected)
    GetTextExtentPoint32W(dc, widen(APP_NAME).c_str(), (int)strlen(APP_NAME), &name);
    draw_text(dc, g_font, DIM, widen(APP_VERSION), {l + name.cx + px(14), px(18), r, px(46)}, LINE1);
    HPEN line = CreatePen(PS_SOLID, 1, LINE);
    HGDIOBJ was_pen = SelectObject(dc, line);
    for (int y : {DZ_TOP - 9, FIX_TOP - 9, NOTE_TOP - 7}) MoveToEx(dc, l, px(y), nullptr), LineTo(dc, r, px(y));
    SelectObject(dc, was_pen);
    DeleteObject(line);

    auto lamp = [&](int top, int height, bool lit) {  // a dot, filled when it's on
        const int mid = px(top) + px(height) / 2;
        draw_box(dc, {l, mid - px(4), l + px(9), mid - px(4) + px(9)}, lit ? ACCENT : BG, lit ? ACCENT : DIM, px(9));
    };
    for (int i = 0; i < 2; i++) {
        const Game& g = g_games[i];
        const int top = GAMES_TOP + i * GAME_H, right = px(MARGIN + W - 2 * BUTTON_W - GAP);
        const bool in = g.state == INSTALLED;
        lamp(top, 20, in);
        draw_text(dc, g_font, in ? TEXT : DIM, game_title(g), {l + px(18), px(top), right, px(top + 20)}, LINE1);
        draw_text(dc, g_font, DIM, game_line(g), {l + px(18), px(top + 20), right, px(top + 40)}, LINE1);
    }

    const bool running = g_games[0].running || g_games[1].running;
    auto state = [&](bool lit, bool working) { return std::wstring(!lit ? L" off" : working ? L" on, working in game" : running ? L" on, not in game yet" : L" on"); };
    auto row = [&](int top, int i, bool lit, const std::wstring& text) {
        lamp(top + i * ROW, BUTTON_H, lit);
        draw_text(dc, g_font, lit ? TEXT : DIM, text, {l + px(18), px(top + i * ROW), r, px(top + i * ROW + BUTTON_H)}, LINE1);
    };
    row(DZ_TOP, 0, g_dz.on, std::wstring(L"Stick deadzone (controller only)") +
        (!g_dz.on ? L" off" : g_dz_working ? L" on, working" : running ? L" on, not used yet" : L" on"));  // (a longer one won't fit)
    const wchar_t* names[2] = {L"Deadzone", L"Anti-deadzone (linear)"};
    for (int i = 0; i < 2; i++) {
        RECT rc{l + px(18), px(DZ_TOP + (i + 1) * ROW), r, px(DZ_TOP + (i + 1) * ROW + BUTTON_H)};
        draw_text(dc, g_font, DIM, names[i], rc, LINE1);
        rc.left = px(STEP_X + STEP_W);
        rc.right = rc.left + px(VALUE_W);
        draw_text(dc, g_font, g_dz.on ? TEXT : DIM, std::to_wstring(i ? g_dz.anti : g_dz.dead) + L"%", rc, LINE1 | DT_CENTER);
    }
    row(FIX_TOP, 0, g_fixes.jump, L"Baby jump fix" + state(g_fixes.jump, g_jump_working));
    row(FIX_TOP, 1, g_fixes.logos, g_fixes.logos ? L"Startup logos skipped" : L"Startup logos shown");
    row(FIX_TOP, 2, g_fixes.offline,
        !g_fixes.offline ? L"Game goes online with Steam" : g_offline_working ? L"Game starts offline, working in game" : L"Game starts offline");
    row(FIX_TOP, 3, g_fixes.menu, g_fixes.menu ? L"Faster menu on" : L"Faster menu off");
    row(FIX_TOP, 4, g_fixes.clicks, g_fixes.clicks ? L"No double-click on" : L"No double-click off");
    row(FIX_TOP, 5, g_fixes.borderless, L"Borderless window" + state(g_fixes.borderless, g_borderless_working));
    row(FIX_TOP, 6, g_fixes.looks, g_fixes.looks ? L"Look presets on" : L"Look presets off");
    const wchar_t* hints[2] = {L"Character creation: L3+X or F1 saves, L3+Y or F2 loads", L"While playing: hold F1 to save your character's look"};
    for (int i = 0; i < 2; i++)
        draw_text(dc, g_font, DIM, g_renaming ? (i ? L"" : L"Type a name, then press Enter.") : !g_fixes.looks ? (i ? L"" : L"Their hotkeys are off too.") : hints[i],
                  {l + px(18), px(HINT_TOP + i * 18), r, px(HINT_TOP + (i + 1) * 18)}, LINE1);
    if (g_renaming)  // the frame around the field
        draw_box(dc, {px(PRESET_X), px(PRESET_TOP), px(PRESET_X + PRESET_W), px(PRESET_TOP + BUTTON_H)}, BG, ACCENT, px(8));

    draw_text(dc, g_font, TEXT,
              !g_note.empty() ? g_note : g_newer.empty() ? L"The settings are for both games, and work with this window closed."
                              : L"Version " + widen(g_newer.c_str()) + L" of this app is out. Press Update app to get it; your settings stay.",
              {l, px(NOTE_TOP), r, px(NOTE_TOP + NOTE_H)}, DT_WORDBREAK);

    BitBlt(screen, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, was_font);
    SelectObject(dc, was_bmp);
    DeleteObject(bmp);
    DeleteDC(dc);
    EndPaint(w, &ps);
}

static void draw_button(const DRAWITEMSTRUCT& d) {
    const bool off = d.itemState & ODS_DISABLED, down = d.itemState & ODS_SELECTED, big = (d.CtlID >= ID_INSTALL && d.CtlID <= ID_INSTALL2) || d.CtlID == ID_UPDATE;
    const bool focus = (d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT);
    FillRect(d.hDC, &d.rcItem, g_bg);
    draw_box(d.hDC, d.rcItem, off ? BG : down ? DOWN : g_hot == d.hwndItem ? HOT : big ? SEL : BG,
             off ? LINE : big || focus || g_hot == d.hwndItem ? ACCENT : LINE, px(8));
    wchar_t text[128];
    GetWindowTextW(d.hwndItem, text, 128);
    SetBkMode(d.hDC, TRANSPARENT);
    HGDIOBJ was = SelectObject(d.hDC, g_font);
    if (d.CtlID == ID_PRESET) {  // a name on the left, and a small triangle: it opens a list
        RECT rc = d.rcItem;
        rc.left += px(12);
        rc.right -= px(28);
        draw_text(d.hDC, g_font, off ? DIM : TEXT, text, rc, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
        if (!off) {
            const int x = d.rcItem.right - px(16), y = (d.rcItem.top + d.rcItem.bottom) / 2, s = px(4);
            const POINT t[3] = {{x - s, y - s / 2}, {x + s, y - s / 2}, {x, y + s / 2 + 1}};
            HBRUSH b = CreateSolidBrush(DIM);
            HGDIOBJ ob = SelectObject(d.hDC, b), op = SelectObject(d.hDC, GetStockObject(NULL_PEN));
            Polygon(d.hDC, t, 3);
            SelectObject(d.hDC, op);
            SelectObject(d.hDC, ob);
            DeleteObject(b);
        }
    } else {
        draw_text(d.hDC, g_font, off ? DIM : big ? ACCENT : TEXT, text, d.rcItem, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    }
    SelectObject(d.hDC, was);
}

static WNDPROC g_button_proc;
static bool under_mouse(HWND w) {
    POINT p;
    return GetCursorPos(&p) && WindowFromPoint(p) == w;
}
static void set_hot(HWND b) {
    const HWND was = g_hot;
    if (was == b) return;
    g_hot = b;
    if (was) {  // both: the mouse may go straight from one to the next
        KillTimer(was, 1);
        InvalidateRect(was, nullptr, FALSE);
        UpdateWindow(was);
    }
    if (b) {
        TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, b, 0};
        TrackMouseEvent(&t);
        SetTimer(b, 1, 30, nullptr);
        InvalidateRect(b, nullptr, FALSE);
    }
}
static LRESULT CALLBACK button_proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {  // a button that knows the mouse is on it
    if (m == WM_MOUSEMOVE) {
        if (under_mouse(w)) set_hot(w);  // a fast mouse is past it by now
    } else if (m == WM_MOUSELEAVE) {
        if (g_hot == w) set_hot(nullptr);
    } else if (m == WM_TIMER && wp == 1) {  // Windows doesn't always say that the mouse has left, so we look
        if (g_hot == w && !under_mouse(w)) set_hot(nullptr);
        return 0;
    }
    return CallWindowProcW(g_button_proc, w, m, wp, lp);
}

// The list the preset's button opens, in our colours. An item's number is its preset's.
static void draw_preset_item(const DRAWITEMSTRUCT& d) {
    const bool sel = d.itemState & ODS_SELECTED;
    HBRUSH b = CreateSolidBrush(sel ? HOT : SEL);
    FillRect(d.hDC, &d.rcItem, b);
    DeleteObject(b);
    SetBkMode(d.hDC, TRANSPARENT);
    HGDIOBJ was = SelectObject(d.hDC, g_font);
    RECT rc = d.rcItem;
    const int mid = (rc.top + rc.bottom) / 2, x = rc.left + px(12);
    const bool on = (int)d.itemID == g_chosen;
    draw_box(d.hDC, {x, mid - px(4), x + px(9), mid - px(4) + px(9)}, on ? ACCENT : sel ? HOT : SEL, on ? ACCENT : DIM, px(9));
    rc.left = x + px(18);
    for (const ess::Preset& p : g_presets)
        if (p.id == (int)d.itemID) draw_text(d.hDC, g_font, on ? ACCENT : TEXT, widen(p.name), rc, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    SelectObject(d.hDC, was);
}
static void pick_preset() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    HBRUSH back = CreateSolidBrush(SEL);
    MENUINFO mi{};
    mi.cbSize = sizeof mi;
    mi.fMask = MIM_BACKGROUND | MIM_STYLE;
    mi.dwStyle = MNS_NOCHECK;
    mi.hbrBack = back;
    SetMenuInfo(menu, &mi);
    for (const ess::Preset& p : g_presets) AppendMenuW(menu, MF_OWNERDRAW, p.id, nullptr);
    RECT rc;
    GetWindowRect(g_preset, &rc);
    TPMPARAMS keep{sizeof keep, rc};  // not over the button
    const int id = (int)TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_VERTICAL, rc.left, rc.bottom, g_wnd, &keep);
    DestroyMenu(menu);
    DeleteObject(back);
    if (id && id != g_chosen) note(ess::looks_choose(g_data.c_str(), id) ? L"" : L"Couldn't choose the preset.");
    refresh();
}
static void end_rename(bool keep) {
    if (!g_renaming) return;
    if (keep) {
        wchar_t text[64];
        GetWindowTextW(g_name, text, 64);
        std::wstring s = text;
        while (!s.empty() && s.back() == L' ') s.pop_back();
        while (!s.empty() && s[0] == L' ') s.erase(0, 1);  // (nothing left: back to "Preset 3")
        note(ess::looks_rename(g_data.c_str(), g_renaming, to_utf8(s).c_str()) ? L"" : L"Couldn't rename the preset.");
    }
    g_renaming = 0;
    SetFocus(g_rename);
    ShowWindow(g_name, SW_HIDE);
    ShowWindow(g_preset, SW_SHOW);
    refresh();
    InvalidateRect(g_wnd, nullptr, FALSE);
}
static void begin_rename() {
    load_presets();
    const ess::Preset* p = chosen_preset();
    if (!p) return refresh();
    g_renaming = p->id;
    SetWindowTextW(g_name, widen(p->name).c_str());
    ShowWindow(g_preset, SW_HIDE);
    ShowWindow(g_name, SW_SHOW);
    SetFocus(g_name);
    SendMessageW(g_name, EM_SETSEL, 0, -1);
    refresh();
    InvalidateRect(g_wnd, nullptr, FALSE);
}
static void delete_preset() {
    load_presets();
    const ess::Preset* p = chosen_preset();
    wchar_t path[MAX_PATH];
    if (p && ess::looks_file(g_data.c_str(), p->id, path)) {
        const std::wstring name = widen(p->name);
        int next = 0;  // the one after it is chosen, or the one before
        for (const ess::Preset& q : g_presets)
            if (q.id < p->id || (q.id > p->id && next < p->id)) next = q.id;
        if (recycle(path)) {
            if (next) ess::looks_choose(g_data.c_str(), next);
            note(L"Deleted " + name + L". Its file is in the Recycle Bin.");
        } else {
            note(L"Couldn't delete " + name + L".");
        }
    }
    refresh();
}

// Overwrite puts the look that's in the game now in the chosen preset's place, name kept. It takes two presses.
static void overwrite() {
    load_presets();
    const ess::Preset* p = chosen_preset();
    if (!p || g_taking) return;
    if (g_sure != p->id) {
        g_sure = p->id;
        g_over_until = GetTickCount64() + 5000;
        note(L"Press Sure? to replace " + widen(p->name) + L" with the look your character has in the game now.");
    } else {
        g_sure = 0;
        if (!ess::looks_ask(g_data.c_str())) return note(L"Couldn't ask the game.");
        g_taking = p->id;
        g_over_until = GetTickCount64() + 3000;
        note(L"");
    }
    SetTimer(g_wnd, ID_FAST, 100, nullptr);
}
static void overwrite_goes_on() {  // every 100 ms
    ess::Look l;
    const bool late = GetTickCount64() > g_over_until;
    if (g_sure) {
        if (late || g_sure != g_chosen) g_sure = 0, note(L"");
    } else if (g_taking && ess::looks_answered(g_data.c_str(), &l)) {
        ess::Preset p;
        wchar_t path[MAX_PATH];
        char text[ess::LOOK_TEXT];
        const bool there = ess::looks_read(g_data.c_str(), g_taking, &p) && ess::looks_file(g_data.c_str(), g_taking, path);
        const std::wstring name = widen(p.name);
        ess::look_format(l, text, sizeof text, p.name);
        if (!there) note(L"That preset is gone.");
        else if (!memcmp(p.look.rec, l.rec, ess::LOOK_RECORD)) note(name + L" is that very look already.");
        else if (!recycle(path)) note(L"Couldn't overwrite " + name + L".");
        else if (!ess::looks_put(g_data.c_str(), path, text, true)) note(L"Couldn't write " + name + L". Its old look is in the Recycle Bin.");
        else note(L"Overwrote " + name + L". Its old look is in the Recycle Bin.");
        g_taking = 0;
    } else if (g_taking && late) {
        ess::looks_unask(g_data.c_str());
        g_taking = 0;
        note(!g_fixes.looks ? L"Nothing was overwritten: Look presets is off." : L"Nothing was overwritten: be in character creation, or playing a character, and try again.");
    }
    if (!g_sure && !g_taking) KillTimer(g_wnd, ID_FAST);
}

// Import and Export: the Shopping Mod's .ds2cp files.
static const wchar_t* CP_FILTER = L"Look presets (*.ds2cp)\0*.ds2cp\0";
static void import_presets() {
    std::vector<wchar_t> names(32768);
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = g_wnd;
    o.lpstrFilter = CP_FILTER;
    o.lpstrFile = names.data();
    o.nMaxFile = (DWORD)names.size();
    o.lpstrTitle = L"Import look presets";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_EXPLORER | OFN_ALLOWMULTISELECT;
    if (!GetOpenFileNameW(&o)) return;
    std::vector<std::wstring> files;  // one path, or a folder and the names in it
    for (const wchar_t* p = names.data(); *p; p += lstrlenW(p) + 1) files.push_back(p);
    if (files.size() > 1) {
        std::wstring folder = files[0];
        if (folder.back() != L'\\') folder += L'\\';
        files.erase(files.begin());
        for (std::wstring& f : files) f = folder + f;
    }
    int done = 0;
    std::wstring last, bad;
    for (const std::wstring& f : files) {
        ess::Look l;
        ess::Sliders s;
        ess::Preset p;
        std::string text, name;
        const std::wstring file = f.substr(f.find_last_of(L'\\') + 1);
        if (!read_file(f, text) || text.size() > 100000 || !ess::cp_read(text, &l, &s, &name)) {
            bad = L"Couldn't import " + file + L": it isn't a look preset of the Shopping Mod.";
            continue;
        }
        if (name.empty()) name = ess::cp_cut(to_utf8(file.substr(0, file.find_last_of(L'.'))), 40);
        if (ess::looks_add(g_data.c_str(), l, &p, &s, name.c_str()) == ess::ADD_FAILED || !ess::looks_choose(g_data.c_str(), p.id)) {
            bad = L"Couldn't save " + file + L" as a preset.";
            continue;
        }
        done++;
        last = widen(p.name);
    }
    if (!bad.empty()) note(bad);
    else if (done) note(L"Imported " + (done > 1 ? std::to_wstring(done) + L" presets" : last) + L". Load " + (done > 1 ? L"the chosen one" : L"it") + L" in character creation with L3+Y or F2.");
}
static void export_preset() {
    load_presets();
    const ess::Preset* c = chosen_preset();
    if (!c) return;
    const ess::Preset p = *c;
    const std::wstring name = widen(p.name);
    if (!p.has_sliders)  // only the game can work them out, and it does that by itself
        return note(L"The game has to prepare it first: open character creation or play a character, then press Export again.");
    wchar_t path[MAX_PATH] = L"";
    for (size_t i = 0, n = 0; i < name.size() && n < 60; i++)
        if (name[i] >= 32 && !wcschr(L"<>:\"/\\|?*", name[i])) path[n++] = name[i];
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = g_wnd;
    o.lpstrFilter = CP_FILTER;
    o.lpstrFile = path;
    o.nMaxFile = MAX_PATH;
    o.lpstrDefExt = L"ds2cp";
    o.lpstrTitle = L"Export a look preset";
    o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetSaveFileNameW(&o)) return;
    const std::wstring file = path;
    note(write_file(file, ess::cp_write(p.look, p.sliders, p.name)) ? L"Exported " + name + L" to " + file.substr(file.find_last_of(L'\\') + 1) + L"."
                                                                    : L"Couldn't write " + file + L".");
}

static void pressed(int id) {
    if (g_sure && id != ID_OVERWRITE) g_sure = 0, note(L"");
    if (id == ID_INSTALL || id == ID_INSTALL2) {
        Game& g = g_games[id - ID_INSTALL];
        look_at(g);  // it may have changed since it was drawn
        see_running();
        if (g.state == MISSING) ask_where(g);
        else if (g.running) note(L"Close the game first.");
        else if (g.state == INSTALLED || g.state == IDLE) uninstall(g);
        else if (g.state != UNKNOWN_VERSION) install(g);
        look_again();
    } else if (id == ID_LAUNCH || id == ID_LAUNCH2) {
        Game& g = g_games[id - ID_LAUNCH];
        if (launch(g)) g.launched = GetTickCount64(), note(L"");
        else note(L"Couldn't start the game. Start it from Steam.");
    } else if (id >= ID_DZ_ON && id <= ID_ANTI_MORE) {
        if (id == ID_DZ_ON) {
            g_dz.on = !g_dz.on;
        } else {
            int& v = id <= ID_DEAD_MORE ? g_dz.dead : g_dz.anti;
            v = ess::deadzone_clamp(v + (id == ID_DEAD_MORE || id == ID_ANTI_MORE ? 1 : -1));
        }
        note(save_deadzone() ? L"" : L"Couldn't save the deadzone.");
    } else if (id == ID_PRESET) {
        pick_preset();
    } else if (id == ID_RENAME) {
        if (g_renaming) end_rename(true);
        else begin_rename();
    } else if (id == ID_DELETE) {
        if (g_renaming) end_rename(false);
        else delete_preset();
    } else if (id == ID_OVERWRITE) {
        overwrite();
    } else if (id == ID_IMPORT) {
        import_presets();
    } else if (id == ID_EXPORT) {
        export_preset();
    } else if (id == IDOK || id == IDCANCEL) {  // Enter and Escape
        end_rename(id == IDOK);
    } else if (id >= ID_JUMP && id <= ID_LOOKS) {
        bool* const all[7] = {&g_fixes.jump, &g_fixes.logos, &g_fixes.offline, &g_fixes.menu, &g_fixes.clicks, &g_fixes.borderless, &g_fixes.looks};
        bool& on = *all[id - ID_JUMP];
        on = !on;
        note(!save_fixes() ? L"Couldn't save the setting."
             : id == ID_CLICKS ? (on ? L"Mouse clicks count at once. Actions on a double click no longer work: put them on another key in the game." : L"")
             : id == ID_BORDERLESS ? (on ? L"With the game set to windowed in its own options, it fills the screen, at any resolution." : L"")
             : id == ID_JUMP || id == ID_LOOKS || !(g_games[0].running || g_games[1].running) ? L""
             : id == ID_MENU ? L"That counts from the next title screen." : L"That counts from the next time the game starts.");
    } else if (id == ID_CREDITS) {
        show_credits();
    } else if (id == ID_UPDATE && !g_updating && !g_newer.empty()) {
        if (game_open()) {
            note(CLOSE_GAME);
        } else {
            g_updating = true;
            note(L"Downloading version " + widen(g_newer.c_str()) + L"...");
            in_background(download_newer, new std::string(g_newer));
        }
    }
    refresh();
}

static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_COMMAND: pressed(LOWORD(wp)); break;
    case WM_DRAWITEM:
        if (((const DRAWITEMSTRUCT*)lp)->CtlType == ODT_MENU) draw_preset_item(*(const DRAWITEMSTRUCT*)lp);
        else draw_button(*(const DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_MEASUREITEM: {
        auto* i = (MEASUREITEMSTRUCT*)lp;
        i->itemWidth = px(PRESET_W) - GetSystemMetrics(SM_CXMENUCHECK) - 2 * GetSystemMetrics(SM_CXFIXEDFRAME);  // (Windows adds the first)
        i->itemHeight = px(28);
        return TRUE;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, TEXT);
        SetBkColor((HDC)wp, BG);
        return (LRESULT)g_bg;
    case WM_TIMER:
        if (wp == ID_FAST) overwrite_goes_on();
        refresh();
        break;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && g_credits) look_again();
        return DefWindowProcW(w, m, wp, lp);
    case NEWER_FOUND:
    case NEWER_HERE:
    case MODS_HERE: {
        std::string* s = (std::string*)lp;
        if (m == NEWER_FOUND) g_newer = *s;
        else if (g_updating = false; m == NEWER_HERE) become(*s);
        else mods_here(*s);
        delete s;
        if (IsWindow(w)) refresh(), InvalidateRect(w, nullptr, FALSE);
        break;
    }
    case WM_MOUSEMOVE: set_hot(nullptr); break;  // it's between the buttons
    case WM_ERASEBKGND: return 1;  // paint() covers everything
    case WM_PAINT: paint(w); break;
    case WM_DESTROY: PostQuitMessage(0); break;
    default: return DefWindowProcW(w, m, wp, lp);
    }
    return 0;
}

static void dark_title_bar() {  // Windows 10 2004 and later; from Windows 11 on also in our own colours
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    auto set = (HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD))(void*)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (!set) return;
    BOOL dark = TRUE;
    set(g_wnd, 20, &dark, sizeof dark);  // DWMWA_USE_IMMERSIVE_DARK_MODE
    set(g_wnd, 35, &BG, sizeof BG);      // DWMWA_CAPTION_COLOR
    set(g_wnd, 36, &DIM, sizeof DIM);    // DWMWA_TEXT_COLOR
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR line, int show) {
    SetProcessDPIAware();  // sharp text on a scaled screen
    const bool updated = just_updated(line);
    if (HWND open = FindWindowW(APP_CLASS, nullptr)) {  // already open: that one
        ShowWindow(open, SW_RESTORE);
        SetForegroundWindow(open);
        return 0;
    }
    wchar_t local[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
    if (!n || n >= MAX_PATH - 32) n = GetTempPathW(MAX_PATH, local);  // as the DLL does (src/log.cpp)
    if (n && (local[n - 1] == L'\\' || local[n - 1] == L'/')) local[n - 1] = 0;
    g_data = std::wstring(local) + L"\\" APP_FOLDER L"\\";
    CreateDirectoryW(g_data.c_str(), nullptr);
    find_games();
    load_settings();
    ess::looks_bring(g_data.c_str(), (std::wstring(local) + L"\\ds2-freecam\\").c_str());

    HDC dc = GetDC(nullptr);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
    DWORD fonts = 0;
    const wchar_t* face = AddFontMemResourceEx((void*)UI_FONT, sizeof UI_FONT, nullptr, &fonts) && fonts ? L"DS2 Freecam UI" : L"Consolas";
    auto font = [&](int size) {
        return CreateFontW(-px(size), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, face);
    };
    g_font = font(15);
    g_big = font(24);
    g_bg = CreateSolidBrush(BG);

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = g_bg;
    wc.lpszClassName = APP_CLASS;
    auto icon = [&](int w, int h) {  // app.ico; the exact size, so Windows doesn't shrink a bigger one
        return (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(w), GetSystemMetrics(h), 0);
    };
    wc.hIcon = icon(SM_CXICON, SM_CYICON);
    wc.hIconSm = icon(SM_CXSMICON, SM_CYSMICON);
    RegisterClassExW(&wc);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT rc{0, 0, px(2 * MARGIN + W), px(HEIGHT)}, area{};
    AdjustWindowRect(&rc, style, FALSE);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    const int ww = rc.right - rc.left, wh = rc.bottom - rc.top;
    const int x = area.left + (area.right - area.left - ww) / 2, y = area.top + (area.bottom - area.top - wh) / 2;
    g_wnd = CreateWindowW(APP_CLASS, widen(APP_NAME " " APP_VERSION).c_str(), style, x < area.left ? area.left : x, y < area.top ? area.top : y,
                          ww, wh, nullptr, nullptr, inst, nullptr);
    dark_title_bar();
    auto button = [&](int bx, int by, int bw, int id) {
        HWND h = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, px(bx), px(by), px(bw), px(BUTTON_H),
                               g_wnd, (HMENU)(INT_PTR)id, inst, nullptr);
        g_button_proc = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)button_proc);
        return h;
    };
    const int right = MARGIN + W;
    for (int i = 0; i < 2; i++) {
        g_install[i] = button(right - 2 * BUTTON_W - GAP, GAMES_TOP + i * GAME_H + 5, BUTTON_W, ID_INSTALL + i);
        g_launch[i] = button(right - BUTTON_W, GAMES_TOP + i * GAME_H + 5, BUTTON_W, ID_LAUNCH + i);
    }
    for (int i = 0; i < 7; i++) g_fix[i] = button(right - BUTTON_W, FIX_TOP + i * ROW, BUTTON_W, ID_JUMP + i);
    g_preset = button(PRESET_X, PRESET_TOP, PRESET_W, ID_PRESET);
    g_name = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL, px(PRESET_X + 10), px(PRESET_TOP + 5), px(PRESET_W - 20),
                           px(18), g_wnd, (HMENU)(INT_PTR)ID_NAME, inst, nullptr);
    SendMessageW(g_name, WM_SETFONT, (WPARAM)g_font, FALSE);
    SendMessageW(g_name, EM_SETLIMITTEXT, 40, 0);
    HWND* const small[5] = {&g_overwrite, &g_rename, &g_delete, &g_import, &g_export};
    const int small_id[5] = {ID_OVERWRITE, ID_RENAME, ID_DELETE, ID_IMPORT, ID_EXPORT};
    for (int i = 0; i < 5; i++)
        *small[i] = button(i == 4 ? right - SMALL_W : PRESET_X + i * (SMALL_W + GAP), PRESET_TOP + ROW, SMALL_W, small_id[i]);
    g_dz_on = button(right - BUTTON_W, DZ_TOP, BUTTON_W, ID_DZ_ON);
    for (int i = 0; i < 4; i++) g_dz_step[i] = button(i % 2 ? right - STEP_W : STEP_X, DZ_TOP + (1 + i / 2) * ROW, STEP_W, ID_DEAD_LESS + i);
    g_credits = button(right - BUTTON_W, 15, BUTTON_W, ID_CREDITS);
    g_update = button(right - 2 * BUTTON_W - GAP, 15, BUTTON_W, ID_UPDATE);
    ShowWindow(g_update, SW_HIDE);
    look_again();
    if (updated) after_update(), look_again();
    if (g_games[0].state == MISSING && g_games[1].state == MISSING) note(L"No Dark Souls II found. Press Find... and choose the game's DarkSoulsII.exe.");
    SetTimer(g_wnd, ID_TIMER, 2000, nullptr);
    ShowWindow(g_wnd, show);
    in_background(look_for_newer, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(g_wnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}
