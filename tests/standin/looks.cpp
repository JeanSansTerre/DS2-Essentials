// Runs inside the stand-in game (make.py), in place of harness.dll: the look presets (src/look.cpp), called from the
// creation screen's and the camera's real code. The character on the screen is made up here; the game's own
// functions that find it, read it and put a look on it are the real ones. Writes ok or FAIL to harness.txt.
#include <windows.h>
#include <xinput.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

static FILE* g_out;
static int g_fails;
static uint8_t* B;
static void check(bool ok, const char* what) {
    fprintf(g_out, "%s %s\n", ok ? "ok  " : "FAIL", what);
    fflush(g_out);
    g_fails += !ok;
}

#ifdef _WIN64
#define METHOD
#define SELF(self) self
#define SELF_ONLY(self) self
static const uint32_t UPDATE = 0xEC0C0, UPDATE_REST = 0xEC0C8, CAMERA = 0x492880, RESOLVE = 0x14B4A0, POSE = 0x1586D0, STORED = 0x339D90,
                      MANAGER = 0x16148F0, SLOT = 0x1AAE714;
static const uint8_t UPDATE_WAS[] = {0x40, 0x53, 0x56, 0x57, 0x48}, CAMERA_WAS[] = {0x40, 0x55, 0x56, 0x57, 0x48};
static const int TOP_DATA = 0xC0, TOP_CLOSING = 0x19C, STATE = 0x3B28, SHOWN = 0x3E20, CHOICES = 0x108;
static const int CHR_PARTS = 0x118, CHR_CTRL = 0x120, CTRL_ANY = 0x68, CTRL_STATUS = 0x70, CTRL_PARTS = 0x78, CTRL_MODEL = 0x80;
static const int MODEL_STORED = 0x68, MODEL_PARTS = 0x78, MODEL_SLIDERS = 0x80, FACE_GET = 0x180, FACE_SET = 0x188;
static const int MODEL_FLAGS = 0xE88, MODEL_FACE = 0xD08, MODEL_RECORD = 0xEF0, MODEL_SOURCE = 0x28, FACE_GEN = 0x18, GEN_PARAM = 0x20;
static const int SOURCE_FIRST = 0x50, SOURCE_STATUS = 0x70, FIRST_VALUE = 8, STATUS_GENDER = 0x2C, STATUS_COLOUR = 0x20, STATUS_FLAGS = 0x4F0;
static const int GM_PLAYER = 0xD0, GM_OTHER = 0x80, GM_STATE = 0x24AC;
#else
#define METHOD __fastcall
#define SELF(self) self, void*
#define SELF_ONLY(self) self
static const uint32_t UPDATE = 0x185370, UPDATE_REST = 0x185376, CAMERA = 0x497D60, RESOLVE = 0x1DBB30, POSE = 0x1E5810, STORED = 0x366070,
                      MANAGER = 0x1150414, SLOT = 0x1454A28;
static const uint8_t UPDATE_WAS[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC}, CAMERA_WAS[] = {0x53, 0x8B, 0xDC, 0x83, 0xEC};
static const int TOP_DATA = 0x68, TOP_CLOSING = 0xDC, STATE = 0x2418, SHOWN = 0x270C, CHOICES = 0x104;
static const int CHR_PARTS = 0x8C, CHR_CTRL = 0x90, CTRL_ANY = 0x34, CTRL_STATUS = 0x38, CTRL_PARTS = 0x3C, CTRL_MODEL = 0x40;
static const int MODEL_STORED = 0x34, MODEL_PARTS = 0x3C, MODEL_SLIDERS = 0x40, FACE_GET = 0xC0, FACE_SET = 0xC4;
static const int MODEL_FLAGS = 0x8C4, MODEL_FACE = 0x7DC, MODEL_RECORD = 0x930, MODEL_SOURCE = 0x14, FACE_GEN = 0xC, GEN_PARAM = 0x1C;
static const int SOURCE_FIRST = 0x28, SOURCE_STATUS = 0x38, FIRST_VALUE = 4, STATUS_GENDER = 0x24, STATUS_COLOUR = 0x18, STATUS_FLAGS = 0x4EC;
static const int GM_PLAYER = 0x74, GM_OTHER = 0x4C, GM_STATE = 0xDEC;
#endif

static void put(void* at, const void* p) { memcpy(at, &p, sizeof p); }
static void poke(uint32_t rva, const void* c, size_t n) {
    DWORD old;
    VirtualProtect(B + rva, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(B + rva, c, n);
    FlushInstructionCache(GetCurrentProcess(), B + rva, n);
}
static void jump_to(uint32_t rva, const void* to) {
#ifdef _WIN64
    uint8_t c[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(c + 2, &to, 8);
#else
    uint8_t c[7] = {0xB8, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(c + 1, &to, 4);
#endif
    poke(rva, c, sizeof c);
}

static uint8_t top[0x400], data[0x5000], chr[0x40], ctrl[0x40], model[0x1100], face[0x40], gen[0x40], par[0x100], status[0x40], flags[0x600],
    source[0x40], look[0xA2], cam[0x600], gm[0x3000], other[0x400];
static void *f_chr[0x60], *f_ctrl[0x60], *f_model[0x60], *f_face[0x70], *f_source[0x40];
static bool rounds;  // the look comes back a little smaller, as in the game
static bool late;  // the model doesn't take the look yet
static int applied, originals;
static uint8_t* METHOD r_chr(SELF_ONLY(void*)) { return chr; }
static uint8_t* METHOD r_ctrl(SELF_ONLY(void*)) { return ctrl; }
static uint8_t* METHOD r_model(SELF_ONLY(void*)) { return model; }
static uint8_t* METHOD r_status(SELF_ONLY(void*)) { return status; }
static uint8_t* METHOD r_self(SELF_ONLY(uint8_t* s)) { return s; }
static uint8_t* METHOD r_null(SELF_ONLY(void*)) { return nullptr; }
static bool METHOD r_get(SELF(uint8_t*), uint8_t* rec) {
    memcpy(rec, look, 0xA2);
    rec[0x92] = status[STATUS_GENDER];
    rec[0x95] |= 0x80;
    return true;
}
static bool METHOD r_set(SELF(uint8_t*), const uint8_t* rec) {
    applied++;
    if (!late) memcpy(look, rec, 0xA2);
    if (!late && rounds) for (int i = 0x10; i < 0x30; i++) look[i] -= look[i] > 0;
    return true;
}
static void METHOD nothing(SELF_ONLY(void*)) {}
static void original() { originals++; }

static volatile WORD* g_buttons;
typedef DWORD(WINAPI* Get)(DWORD, XINPUT_STATE*);
static WORD game_reads() {
    XINPUT_STATE s{};
    (*(Get volatile*)(B + SLOT))(0, &s);
    return s.Gamepad.wButtons;
}
static void update() {
    ((void(METHOD*)(SELF(uint8_t*), float, bool, void*))(B + UPDATE))(top,
#ifndef _WIN64
        nullptr,
#endif
        0.016f, true, nullptr);
}
static void frame() { game_reads(), update(); }
static void camera() {
    float dt[3] = {};
    game_reads();
    ((void(METHOD*)(SELF(uint8_t*), float*))(B + CAMERA))(cam,
#ifndef _WIN64
        nullptr,
#endif
        dt);
}
static void press(WORD b) { *g_buttons = b, frame(), frame(), *g_buttons = 0, frame(); }
static void pump() {
    MSG q;
    while (PeekMessageA(&q, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&q);
}
static void key(bool down, BYTE k = VK_F1) { keybd_event(k, 0, down ? 0 : KEYEVENTF_KEYUP, 0), pump(); }
static void play(int ms) {
    const ULONGLONG t = GetTickCount64();
    do pump(), camera(), Sleep(10);
    while (GetTickCount64() - t < (ULONGLONG)ms);
}

static char g_dir[MAX_PATH];  // the settings folder
static char* file(const char* name) {
    static char p[4][MAX_PATH];
    static int k;
    k = (k + 1) % 4;
    snprintf(p[k], MAX_PATH, "%s\\%s", g_dir, name);
    return p[k];
}
static bool has(const char* name) { return GetFileAttributesA(file(name)) != INVALID_FILE_ATTRIBUTES; }
static void write(const char* name, const char* text) {
    FILE* f = fopen(file(name), "wb");
    if (f) fputs(text, f), fclose(f);
}
static void all_files(char* out) {  // every preset and the choice, in one text of 8000
    memset(out, 0, 8000);
    for (const char* n : {"looks\\chosen.txt", "looks\\1.txt", "looks\\2.txt", "looks\\3.txt", "looks\\4.txt", "looks\\5.txt"})
        if (FILE* f = fopen(file(n), "rb")) fread(out + strlen(out), 1, 1000, f), fclose(f);
}
static bool changed() {  // since the last time it was asked
    static char was[8000], now[8000];
    all_files(now);
    const bool other = strcmp(was, now) != 0;
    memcpy(was, now, sizeof was);
    return other;
}

static void another_look() {
    memset(look, 9, 0xA2);
    look[0x95] = 9;
}

static DWORD WINAPI run(void*) {
    g_out = fopen("harness.txt", "w");
    B = (uint8_t*)GetModuleHandleW(nullptr);
    char local[MAX_PATH];
    GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH);
    snprintf(g_dir, sizeof g_dir, "%s\\ds2-essentials", local);
    for (int i = 0; i < 20 && B[CAMERA] != 0xE9; i++) Sleep(500);
    check(B[UPDATE] == 0xE9 && B[CAMERA] == 0xE9, "in place");
    g_buttons = (volatile WORD*)GetProcAddress(LoadLibraryA("xinput1_4.dll"), "g_buttons");
    *g_buttons = 0;

    // The rest of the screen's own update isn't part of this: it's counted and goes back.
    uint8_t* page = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    void* counted = (void*)original;
#ifdef _WIN64
    uint8_t c[] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xD0, 0x48, 0x83, 0xC4, 0x60, 0x5F, 0x5E, 0x5B, 0xC3};
    memcpy(c + 2, &counted, 8);
#else
    uint8_t c[] = {0xB8, 0, 0, 0, 0, 0xFF, 0xD0, 0x8B, 0xE5, 0x5D, 0xC2, 0x0C, 0x00};
    memcpy(c + 1, &counted, 4);
#endif
    memcpy(page, c, sizeof c);
    jump_to(UPDATE_REST, page);
    jump_to(RESOLVE, (void*)r_chr);
    jump_to(POSE, (void*)nothing);

    put(top + TOP_DATA, data);
    put(data + STATE, data);
    const uint32_t handle = 0x12345;
    memcpy(data + SHOWN, &handle, 4);
    for (auto& t : {f_chr, f_ctrl, f_model}) for (int i = 0; i < 0x60; i++) t[i] = (void*)r_self;
    for (void*& f : f_face) f = (void*)r_self;
    for (void*& f : f_source) f = (void*)r_self;
    put(chr, f_chr), put(ctrl, f_ctrl), put(model, f_model), put(face, f_face), put(source, f_source), put(status, flags);
    auto slot = [](void** t, int at, void* f) { t[at / sizeof(void*)] = f; };
    slot(f_chr, CHR_PARTS, (void*)r_ctrl), slot(f_chr, CHR_CTRL, (void*)r_ctrl);
    slot(f_ctrl, CTRL_STATUS, (void*)r_status), slot(f_ctrl, CTRL_PARTS, (void*)r_model), slot(f_ctrl, CTRL_MODEL, (void*)r_model);
    slot(f_model, MODEL_SLIDERS, (void*)r_null);
    slot(f_face, FACE_GET, (void*)r_get), slot(f_face, FACE_SET, (void*)r_set);
    slot(f_source, SOURCE_STATUS, (void*)r_status);
    put(model + MODEL_FACE, face), put(model + MODEL_SOURCE, source), put(face + FACE_GEN, gen), put(gen + GEN_PARAM, par);
    auto loaded = [](bool yes) { model[MODEL_FLAGS] = yes ? 8 : 0; };
    loaded(true);
    int32_t* choice = (int32_t*)(data + STATE + CHOICES);
    uint8_t mine[0xA2];
    for (int i = 0; i < 0xA2; i++) look[i] = (uint8_t)(i * 3 + 5);
    look[0x92] = 0, look[0x95] &= 0x7F;
    memcpy(mine, look, 0xA2);
    for (int i = 0; i < 10; i++) choice[i] = 100 + i;
    choice[2] = 0;
    const WORD L3 = XINPUT_GAMEPAD_LEFT_THUMB, X = XINPUT_GAMEPAD_X, Y = XINPUT_GAMEPAD_Y;

    put(B + MANAGER, gm), put(gm + GM_OTHER, other);  // (the change of gender looks in there)

    // saving and loading
    frame();
    check(originals == 1, "the screen's own update still runs");
    press(L3 | Y);
    check(!applied, "nothing saved yet: nothing is loaded");
    press(X), press(L3);
    check(!has("looks\\1.txt"), "X alone or L3 alone saves nothing");
    loaded(false), press(L3 | X), loaded(true);
    check(!has("looks\\1.txt"), "the model is still loading: nothing is saved");
    press(L3 | X);
    check(has("looks\\1.txt"), "L3+X saves");
    another_look();
    for (int i = 0; i < 10; i++) choice[i] = 500 + i;
    loaded(false), press(L3 | Y), loaded(true);
    check(!applied, "the model is still loading: nothing is loaded");
    press(L3 | Y);
    check(!memcmp(look, mine, 0xA2) && applied == 1, "L3+Y puts the same look back, once, by the game's own copying");
    bool all = choice[0] == 500 && choice[1] == 501 && choice[2] == 0;
    for (int i = 3; i < 10; i++) all = all && choice[i] == 100 + i;
    check(all, "the menu's choices match it, class and gift stay");
    memcpy(look, mine, 0xA2);
    press(L3 | X);
    check(!has("looks\\2.txt"), "the same look again isn't a second preset");

    // the other gender
    auto other_gender = [&] { another_look(), status[STATUS_GENDER] = 1, choice[2] = 1, applied = 0, flags[STATUS_FLAGS] = 0; };
    Sleep(600), frame();
    other_gender();
    late = true;
    press(L3 | Y);
    check(status[STATUS_GENDER] == 0 && (flags[STATUS_FLAGS] & 1) && choice[2] == 0, "another gender: the game's own change of it ran");
    late = false;
    Sleep(500), frame();
    check(!memcmp(look, mine, 0xA2) && applied == 2, "the look goes on again once the model takes it");
    for (int i = 0; i < 7; i++) Sleep(420), frame();
    check(applied == 2, "and then it's left alone");

    // what the game reads from the controller
    frame();
    *g_buttons = L3 | X;
    check(game_reads() == 0, "on the screen the game doesn't see L3+X");
    *g_buttons = X;
    check(game_reads() == 0, "nor X until it's let go");
    *g_buttons = 0, game_reads(), *g_buttons = X;
    check(game_reads() == X, "X alone goes through");
    *g_buttons = 0, game_reads(), Sleep(400), *g_buttons = L3 | X;
    check(game_reads() == (L3 | X), "away from the screen L3+X is the game's");
    *g_buttons = 0, game_reads();

    // a playing character
    HWND w = CreateWindowA("STATIC", "x", WS_POPUP | WS_VISIBLE, 0, 0, 200, 200, 0, 0, 0, 0);
    SetForegroundWindow(w);
    put(gm + GM_PLAYER, chr);
    slot(f_model, MODEL_STORED, B + STORED);
    uint8_t* rec = model + MODEL_RECORD;
    for (int i = 0; i < 0xA2; i++) rec[i] = (uint8_t)(i * 5 + 1);
    rec[0x95] = 0xA3, rec[0x94] = 0x16, rec[0x96] = 1, rec[0x98] = 2, status[STATUS_COLOUR] = 2, status[STATUS_GENDER] = 1;
    slot(f_source, SOURCE_FIRST, (void*)r_self), source[FIRST_VALUE] = 7;
    // (the game's own function also refreshes three of the bytes)
    applied = 0;
    play(400);
    changed();
    key(true), play(1300), key(false), play(50);
    check(!changed(), "not in the world: holding F1 saves nothing");
    const int in_world = 0x1E;
    memcpy(gm + GM_STATE, &in_world, 4);
    key(true), play(500), key(false), play(700);
    check(!changed(), "a short F1 saves nothing");
    gm[GM_STATE + 5] = 2, key(true), play(1300), key(false), play(50), gm[GM_STATE + 5] = 0;
    check(!changed(), "nor during a warp");
    slot(f_model, MODEL_STORED, (void*)r_self), key(true), play(1300), key(false), play(50), slot(f_model, MODEL_STORED, B + STORED);
    check(!changed(), "a model of another kind: nothing is saved");
    key(true), play(1300);
    static char files[8000];
    all_files(files);
    const char* choices = strstr(files, "choices=1 0 3 1 3 ");
    check(changed() && files[0] == '2' && has("looks\\2.txt") && choices, "F1 held saves the character's look as a second preset, now the chosen one");
    fprintf(g_out, "     %.40s\n", choices ? choices : files);
    rec[3]++, play(1500), key(false), play(50);
    check(!changed(), "once per press");
    key(true, VK_F2), play(500), key(false, VK_F2), *g_buttons = L3 | Y, play(200), *g_buttons = 0, play(50);
    check(!applied, "loading does nothing while playing");
    status[STATUS_GENDER] = 0;
    another_look(), frame(), key(true, VK_F2), frame(), key(false, VK_F2), frame();
    check(applied == 1 && look[0x92] == 1 && look[6] == 31, "that look loads on the creation screen, by F2");

    // another program in front: the app, with and without its name box, and one that's nothing to us
    status[STATUS_GENDER] = 0;
    auto in_front = [&](const char* args) {
        static PROCESS_INFORMATION p;
        if (p.hProcess) TerminateProcess(p.hProcess, 0), WaitForSingleObject(p.hProcess, 5000), p.hProcess = nullptr;
        if (!args) return SetForegroundWindow(w), play(300);
        char line[200];
        snprintf(line, sizeof line, "window.exe %s", args);
        STARTUPINFOA si = {sizeof si};
        CreateProcessA(nullptr, line, nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &si, &p);
        for (int i = 0; i < 50; i++) {
            DWORD pid = 0;
            if (HWND h = FindWindowA(nullptr, "ess-test-window")) SetForegroundWindow(h);
            play(100), GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            if (pid == p.dwProcessId) return play(500);
        }
        check(false, "(the other window came in front)");
    };
    auto f2_loads = [&] {
        another_look(), applied = 0;
        frame(), key(true, VK_F2), frame(), frame(), key(false, VK_F2), frame();
        return applied > 0;
    };
    in_front("DS2EssentialsApp");
    check(f2_loads(), "with the app in front F2 loads");
    another_look(), changed(), key(true), frame(), key(false), frame();
    check(changed(), "and F1 saves");
    remove(file("looks\\3.txt")), write("looks\\chosen.txt", "2\n"), changed();
    // the game no longer reads the controller, as it might when it's behind
    auto unread = [&](WORD b) {
        *g_buttons = 0, Sleep(1200), update();  // (opened anew: nothing left from the last load)
        another_look(), applied = 0; Sleep(40), update(), *g_buttons = b, Sleep(40), update(), update(), *g_buttons = 0, Sleep(40), update();
        return applied;
    };
    const int loads = unread(L3 | Y);
    if (loads != 1) {
        char c[64] = "";
        GetClassNameA(GetForegroundWindow(), c, 64), fprintf(g_out, "     %d, in front: %s\n", loads, c);
    }
    check(loads == 1, "and L3+Y loads, once, also if the game doesn't read the controller");
    applied = 0, another_look(), press(L3 | Y);
    check(applied == 1, "and once if it does");
    in_front("DS2EssentialsApp typing");
    changed();
    check(!f2_loads(), "typing a name in the app: F2 does nothing");
    key(true), play(1300), key(false), play(50);
    check(!changed(), "nor F1");
    in_front("SomethingElse");
    check(!f2_loads() && !unread(L3 | Y), "with another program in front nothing loads");
    key(true), play(1300), key(false), play(50);
    check(!changed(), "nor is anything saved");
    in_front(nullptr);
    check(f2_loads(), "back in the game F2 loads");

    // the app asks for the look there is now, to overwrite one
    auto asks = [&](bool playing) {
        remove(file("looks\\taken.txt")), write("looks\\take.txt", ""), Sleep(120);
        if (playing) play(300);
        else frame(), Sleep(120), frame();
        const bool answered = has("looks\\taken.txt");
        return answered && !has("looks\\take.txt");
    };
    changed(), another_look(), frame();
    check(asks(false) && !changed(), "the app gets the look on the creation screen, and no preset is added");
    loaded(false);
    check(!asks(false), "not while the model is loading");
    loaded(true), Sleep(120), frame();
    check(has("looks\\taken.txt"), "but once it has");
    Sleep(400);
    check(asks(true) && !changed(), "and a playing character's");
    memset(gm + GM_STATE, 0, 4);
    check(!asks(true), "but none from the menus");
    memcpy(gm + GM_STATE, &in_world, 4), Sleep(5200), play(300);
    check(!has("looks\\taken.txt"), "and an old question gets no answer");
    remove(file("looks\\take.txt"));

    // presets
    status[STATUS_GENDER] = 0, applied = 0, write("looks\\chosen.txt", "1\n");
    another_look(), frame(), press(L3 | Y);
    check(applied == 1 && !memcmp(look, mine, 0xA2), "the first is chosen in the app: that one loads");
    write("looks\\chosen.txt", "77"), another_look(), press(L3 | Y);
    check(!memcmp(look, mine, 0xA2), "the chosen one is gone: the first loads");
    changed(), look[3] = 77, top[TOP_CLOSING] = 1, press(L3 | X), top[TOP_CLOSING] = 0;
    check(!changed(), "the screen is closing: nothing happens");

    rounds = true, press(L3 | Y), press(L3 | X), press(L3 | Y), press(L3 | X), rounds = false;
    changed(), press(L3 | Y);
    int files_there = 0;
    for (int i = 1; i < 6; i++) files_there += has(i == 1 ? "looks\\1.txt" : i == 2 ? "looks\\2.txt" : i == 3 ? "looks\\3.txt" : i == 4 ? "looks\\4.txt" : "looks\\5.txt");
    check(files_there == 2 && !memcmp(look, mine, 0xA2), "saving what was just loaded adds nothing and changes nothing");

    // the switch
    write("fixes.txt", "jumpfix=1\nskiplogos=1\noffline=1\nfastermenu=1\nnodoubleclickdelay=1\nlookpresets=0\n");
    frame(), Sleep(1500);
    check(!memcmp(B + UPDATE, UPDATE_WAS, 5) && !memcmp(B + CAMERA, CAMERA_WAS, 5), "switched off: the game's own code is back");
    const int before = originals;
    applied = 0, look[3] = 78, press(L3 | X), press(L3 | Y), key(true), play(1300), key(false), play(50);
    check(!changed() && !applied && originals == before + 6, "and no shortcut does anything");
    *g_buttons = L3 | X;
    check(game_reads() == (L3 | X), "and the game gets every button");
    *g_buttons = 0, game_reads();
    write("fixes.txt", "jumpfix=1\nskiplogos=1\noffline=1\nfastermenu=1\nnodoubleclickdelay=1\nlookpresets=1\n");
    Sleep(1500);
    press(L3 | X);
    check(changed(), "and on again");

    fprintf(g_out, "done, %d failed\n", g_fails);
    fclose(g_out);
    ExitProcess(0);
}
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) CloseHandle(CreateThread(nullptr, 0, run, nullptr, 0, nullptr));
    return TRUE;
}
