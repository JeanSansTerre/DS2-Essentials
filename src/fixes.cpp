// Small fixes to the game itself, in Scholar of the First Sin (64-bit) and the original game (32-bit).
// The first two are after the Baby Jump mods for both games by pseudostripy, B3LYP and r3sus (MIT,
// https://github.com/pseudostripy/bbj_mod_sotfs and https://github.com/pseudostripy/bbj_mod).
//
// The jump: the game sets how far a jump goes from the running speed at that moment. It takes that
// speed from the character's last movement, which is noisy, so now and then a sprinting jump comes out
// short. Its animation has the same speed without the noise, and that one goes in just before the
// noisy one is stored, in PlayerGameParamCalculator's sum (rva 0x381db0 in Scholar 1.03; the store is
// at 0x3a736c in the original 1.12).
//
// The logos: the game skips them itself when it comes back to the title screen, by a flag that says
// they've been shown. It's set before the game starts.
//
// Offline: the game signs in to its servers only once Steam says it's online (ISteamUser::BLoggedOn).
// Its network code asks in two places, at the start and when Steam reports a connection (rva 0xa54e03
// and 0xa54a32 in Scholar 1.03; 0x79a4e4 and 0x799e89 in the original 1.12), and notes a yes, which
// everything online goes by. Here both take the answer as no, as with Steam in offline mode. Steam
// itself isn't touched, and the game's other questions, before it loads the achievements, still get
// the true answer.
//
// The faster menu: after "Faster Menu" in SilkySouls2 by Shilkey (borgCode) (MIT,
// https://github.com/borgCode/SilkySouls2), but done another way. That one jumps from the title straight
// to the main menu, over everything between, the loading of the saved settings too. Here the title's
// steps (FeStateTitle's FeSubState... classes) all still run, and only the waiting goes:
//   - the title doesn't wait for a button (FeSubStateTitleMain; the test is at rva 0xfee70 in Scholar
//     1.03, 0x194ad9 in the original 1.12);
//   - it doesn't wait for the picture to fade in (FeOperatorTitle; 0xef612 and 0x187e9c);
//   - when the game finds it's offline (FeSubStateTitleSteamNetworkCheck; 0xf93e0 and 0x18fbc0), it goes on
//     to the main menu (FeSubStateTitleTopMenu, step 0x47 and 0x38) and not to the messages about that.
// Only the offline answers are led elsewhere. When the game is online, it signs in as always.
//
// The clicks: the game waits after each mouse click to see if a second one comes, for the actions that
// go on a double click. "Disable Double Click" in SilkySouls2 (as above) turns that off by a byte in the
// mouse's settings, which only exists later and which the game writes too. Here the code that looks at
// that byte (rva 0xb09bef and 0xb09d80 in Scholar 1.03, 0xa11a82 and 0xa11cbd in the original 1.12; one
// for each button) always goes the way it goes when it's set: the click counts at once. The game's
// own setting isn't touched, and counts again when this is off.
#include "common.h"
#include "fixes.h"
#include "MinHook.h"

namespace ess {

struct MenuByte {
    const char* pattern;
    int offset;
    uint8_t was, now;
    uint8_t* at;
};

#ifdef _WIN64
// test al,al is at the given place in each.
static const char* OFFLINE_START = "4C 8B 00 48 8B C8 41 FF 50 08 84 C0 74 2F 48 8D 9F 60 01 00 00";
static const int OFFLINE_START_TEST = 10;
static const char* OFFLINE_REPORT = "48 8B 10 48 8B C8 FF 52 08 84 C0 74 36 C6 83 99 01 00 00 01";
static const int OFFLINE_REPORT_TEST = 9;
static const char* LOGOS = "33 C0 38 05 ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 01 0F 95 C0 89 41 10";
static MenuByte g_menu[] = {
    // test al,al; je (no button yet) -> or al,C0: always pressed
    {"84 C0 0F 84 ?? ?? ?? ?? 48 8D 4B 18 E8 ?? ?? ?? ?? 48 8B CF E8", 0, 0x84, 0x0C, nullptr},
    // test al,al; jne (still fading) -> xor al,al: never
    {"E8 ?? ?? ?? ?? 84 C0 75 EA 48 8B 4F 38 33 D2 48 8B 01 FF 10 C7 47 30 04 00 00 00", 5, 0x84, 0x30, nullptr},
    // the step after answer 2 (Steam is offline) and after answer 3
    {"C7 40 08 24 00 00 00 C6 40 0C 01 C7 40 10 FF FF FF FF 48 89 28 C7 40 20 02 00 00 00", 3, 0x24, 0x47, nullptr},
    {"C7 40 08 29 00 00 00 C6 40 0C 01 C7 40 10 FF FF FF FF 48 89 28 C7 40 20 03 00 00 00", 3, 0x29, 0x47, nullptr},
};
#else
static const char* OFFLINE_START = "8B 10 8B C8 8B 42 04 FF D0 84 C0 74 3F 8B 97 E8 00 00 00 8B 42 08";
static const int OFFLINE_START_TEST = 9;
static const char* OFFLINE_REPORT = "8B 10 8B C8 8B 42 04 FF D0 84 C0 74 36 6A 05 8D 8D ?? ?? ?? ?? C6 87 09 01 00 00 01";
static const int OFFLINE_REPORT_TEST = 9;
// ...and then mov ecx,[GameManagerImp], which the jump fix needs.
static const char* LOGOS = "33 C0 38 05 ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 01 0F 95 C0 89 41 0C 8B 0D ?? ?? ?? ?? 8B 51 60";
static MenuByte g_menu[] = {  // the same four
    {"84 C0 74 7D 8D 4E 10 E8 ?? ?? ?? ?? 8B CF E8 ?? ?? ?? ?? E8", 0, 0x84, 0x0C, nullptr},
    {"E8 ?? ?? ?? ?? 84 C0 0F 85 5D 01 00 00 8B 4E 1C 8B 11 8B 02 6A 00 FF D0 89 7E 18", 5, 0x84, 0x30, nullptr},
    {"C7 40 04 21 00 00 00 88 58 08 C7 40 0C FF FF FF FF C7 00 ?? ?? ?? ?? 89 48 10 C7 40 14 02 00 00 00 8B 8E AC 00 00 00", 3, 0x21, 0x38, nullptr},
    {"C7 40 04 24 00 00 00 88 58 08 C7 40 0C FF FF FF FF C7 00 ?? ?? ?? ?? 89 78 10 C7 40 14 03 00 00 00", 3, 0x24, 0x38, nullptr},
};
#endif

// The two buttons: cmp [the setting],0; jne (set: no waiting); movzx (the clicks so far); test 1 and 2.
#ifdef _WIN64
static const char* const CLICKS[2] = {"40 38 78 6D ?? ?? ?? 00 00 00 0F B6 93 68 02 00 00 F6 C2 01", "40 38 78 6D ?? ?? ?? 00 00 00 0F B6 93 68 02 00 00 F6 C2 02"};
static const int CLICKS_JNE = 4;
#else
static const char* const CLICKS[2] = {"38 51 39 ?? ?? ?? 00 00 00 8A 8E 68 02 00 00 F6 C1 01", "38 51 39 ?? ?? ?? 00 00 00 8A 8E 68 02 00 00 F6 C1 02"};
static const int CLICKS_JNE = 3;
#endif

static Fixes g_fixes;

static void read_fixes() {
    char text[128];
    if (read_data_file(L"fixes.txt", text, sizeof text)) fixes_parse(text, &g_fixes);
}

static uint8_t* g_offline[2];  // where the game looks at Steam's answer, once changed

// Before the game's own code runs: it asks early on.
static void start_offline() {
    uint8_t* started = find_pattern(OFFLINE_START);
    uint8_t* reported = find_pattern(OFFLINE_REPORT);
    if (!started || !reported) {
        logf("offline: NOT SET, the place wasn't found");
        return;
    }
    uint8_t* tests[2] = {started + OFFLINE_START_TEST, reported + OFFLINE_REPORT_TEST};
    // Maybe in one page of memory: both unlocked, both changed, both locked again.
    DWORD old[2];
    if (!VirtualProtect(tests[0], 2, PAGE_EXECUTE_READWRITE, &old[0])) {
        logf("offline: NOT SET, the game's code is locked");
        return;
    }
    const bool both = VirtualProtect(tests[1], 2, PAGE_EXECUTE_READWRITE, &old[1]);
    if (both) {
        for (int i = 0; i < 2; i++) {
            tests[i][0] = 0x30;  // test al,al -> xor al,al: never online
            FlushInstructionCache(GetCurrentProcess(), tests[i], 2);
            g_offline[i] = tests[i];
        }
        VirtualProtect(tests[1], 2, old[1], &old[1]);
    }
    VirtualProtect(tests[0], 2, old[0], &old[0]);
    logf(both ? "offline: the game takes Steam as offline" : "offline: NOT SET, the game's code is locked");
}

static uint8_t* logos_place() {
    static uint8_t* p = find_pattern(LOGOS);
    return p;
}

static void skip_logos() {
    uint8_t* p = logos_place();
    if (!p) {
        logf("logos: not found");
        return;
    }
    int32_t to;
    memcpy(&to, p + 4, 4);
#ifdef _WIN64
    p[8 + to] = 1;
#else
    *(uint8_t*)to = 1;
#endif
    logf("logos: skipped");
}

static bool find_menu() {
    for (MenuByte& m : g_menu) {
        uint8_t* p = find_pattern(m.pattern);
        if (!p) return false;
        m.at = p + m.offset;
    }
    return true;
}

// One byte in each place, so it can change while the game runs. It counts from the next title screen.
static void faster_menu() {
    static int found = -1;  // not looked for yet
    static bool on;
    if (g_fixes.menu == on || !found) return;
    if (found < 0) {
        found = find_menu();
        if (!found) {
            logf("faster menu: not found");
            return;
        }
    }
    bool ok = true;
    for (MenuByte& m : g_menu) {
        DWORD old;
        if (!VirtualProtect(m.at, 1, PAGE_EXECUTE_READWRITE, &old)) {
            ok = false;
            continue;
        }
        *m.at = g_fixes.menu ? m.now : m.was;
        VirtualProtect(m.at, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), m.at, 1);
    }
    on = g_fixes.menu;
    logf("faster menu: %s%s", on ? "on" : "off", ok ? "" : ", but not all of it could be set");
}

// jne -> jmp with a prefix that means nothing there. It's one instruction of the same length either way,
// so it can change while the game runs.
static void fast_clicks() {
    static int found = -1;  // not looked for yet
    static uint8_t* at[2];
    static bool on;
    static const uint8_t JNE[2] = {0x0F, 0x85}, JMP[2] = {0x2E, 0xE9};
    if (g_fixes.clicks == on || !found) return;
    if (found < 0) {
        found = 1;
        for (int i = 0; i < 2; i++) {
            uint8_t* p = find_pattern(CLICKS[i]);
            if (!p || memcmp(p + CLICKS_JNE, JNE, 2)) found = 0;
            else at[i] = p + CLICKS_JNE;
        }
        if (!found) {
            logf("no double-click: not found");
            return;
        }
    }
    bool ok = true;
    for (uint8_t* p : at) {
        DWORD old;
        if (!VirtualProtect(p, 2, PAGE_EXECUTE_READWRITE, &old)) {
            ok = false;
            continue;
        }
        uint16_t both;
        memcpy(&both, g_fixes.clicks ? JMP : JNE, 2);
        *(volatile uint16_t*)p = both;  // in one go
        VirtualProtect(p, 2, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 2);
    }
    on = g_fixes.clicks;
    logf("no double-click: %s%s", on ? "on" : "off", ok ? "" : ", but not all of it could be set");
}

void fixes_early() {
    read_fixes();
    if (g_fixes.logos) skip_logos();
    if (g_fixes.offline) start_offline();
    faster_menu();
    fast_clicks();
}

// 0: not there; 1: there, the game's own code; 2: a Baby Jump mod is in it already.
static int find_jump(uint8_t** place) {
#ifdef _WIN64
    // addss, shufps, sqrtps, movaps [rsp+20],xmm0 (the store), call [rax+20], movss xmm6,[rsp+20]
    uint8_t* p = find_pattern("F3 0F 58 C8 0F C6 C9 00 0F 51 C1 0F 29 44 24 20 FF 50 20 F3 0F 10 74 24 20");
    if (p) {
        *place = p + 11;  // the store is 5 bytes, just what MinHook replaces
        return 1;
    }
    return find_pattern("49 BA ?? ?? ?? ?? ?? ?? ?? ?? 41 FF E2 90 90 90 FF 50 20 F3 0F 10 74 24 20") ? 2 : 0;
#else
    // mov ecx,eax; mov eax,[edx+10]; sqrtps xmm0,xmm0; movaps [ebp-50],xmm0 (the store); call eax
    uint8_t* p = find_pattern("8B C8 8B 42 10 0F 51 C0 0F 29 45 B0 FF D0 F3 0F 10 5D B0");
    if (p) {
        *place = p;  // the first two instructions are 5 bytes
        return logos_place() ? 1 : 0;
    }
    return find_pattern("E9 ?? ?? ?? ?? 90 90 90 0F 29 45 B0 FF D0 F3 0F 10 5D B0") ? 2 : 0;
#endif
}

static volatile uint8_t g_jump_used;  // set by the hook's code when it gives a jump the steady speed

static bool hook_jump(uint8_t* place) {
    uint8_t* code = (uint8_t*)VirtualAlloc(nullptr, JUMP_CODE_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    void* next = nullptr;
    // MinHook wants a hook that can run already, and only then says where to go next.
    if (!code || MH_CreateHook(place, code, &next) != MH_OK) return false;
#ifdef _WIN64
    jump_code_x64(code, (uint64_t)next, (uint64_t)&g_jump_used);
#else
    uint32_t gm;
    memcpy(&gm, logos_place() + 23, 4);
    jump_code_x86(code, (uint32_t)code, (uint32_t)place + 8, gm, (uint32_t)&g_jump_used);
#endif
    DWORD old;
    return VirtualProtect(code, JUMP_CODE_SIZE, PAGE_EXECUTE_READ, &old) && FlushInstructionCache(GetCurrentProcess(), code, JUMP_CODE_SIZE);
}

void fixes_poll() {
    static int found = -1;  // not looked for yet
    static uint8_t* place;
    static bool on, told;
    static HANDLE jump_signal, offline_signal, borderless_signal;
    read_fixes();
    faster_menu();
    fast_clicks();
    look_poll(g_fixes.looks);
    signal_app(&borderless_signal, BORDERLESS_SIGNAL, borderless_poll(g_fixes.borderless));
    static bool offline_checked;
    if (g_offline[0] && !offline_checked) {  // did the change outlast the game's own start?
        offline_checked = true;
        if (g_offline[0][0] != 0x30 || g_offline[1][0] != 0x30) {
            logf("offline: NOT SET, the game's code was put back");
            g_offline[0] = nullptr;
        }
    }
    signal_app(&offline_signal, OFFLINE_SIGNAL, g_offline[0] != nullptr);
    if (g_fixes.jump && found < 0) {
        found = find_jump(&place);
        if (found == 1 && !hook_jump(place)) found = 0, logf("baby jump fix: hook FAILED");
        else if (found == 2) logf("baby jump fix: the Baby Jump mod is doing it");
        else if (!found) logf("baby jump fix: not found");
    }
    if (found == 1 && g_fixes.jump != on) {
        const MH_STATUS st = g_fixes.jump ? MH_EnableHook(place) : MH_DisableHook(place);
        if (st == MH_OK) {
            on = g_fixes.jump;
            logf("baby jump fix: %s", on ? "on" : "off");
        } else {
            found = 0;
            logf("baby jump fix: couldn't be switched (%d)", (int)st);
        }
    }
    if (!told && g_jump_used) {
        told = true;
        logf("baby jump fix: a jump went through it");
    }
    signal_app(&jump_signal, JUMPFIX_SIGNAL, on || (found == 2 && g_fixes.jump));
}

}  // namespace ess
