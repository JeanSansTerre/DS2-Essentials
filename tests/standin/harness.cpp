// Runs inside the stand-in game (make.py): checks what the DLL did to the game's real code, by reading
// it, and by running the game's own jump sum and controller read. Writes ok or FAIL to harness.txt.
#include <windows.h>
#include <xinput.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static FILE* g_out;
static void check(bool ok, const char* what) { fprintf(g_out, "%s %s\n", ok ? "ok  " : "FAIL", what); fflush(g_out); }
static uint8_t* g_base;

static void setting(const char* name, const char* text) {
    char path[MAX_PATH], dir[MAX_PATH];
    GetEnvironmentVariableA("LOCALAPPDATA", dir, MAX_PATH);
    snprintf(path, sizeof path, "%s\\ds2-essentials\\%s", dir, name);
    FILE* f = fopen(path, "wb");
    if (f) fputs(text, f), fclose(f);
}
static bool held(const wchar_t* name) {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, name);
    if (h) CloseHandle(h);
    return h != nullptr;
}

extern "C" {
void* t_this; void* t_table; void* t_at; void* t_sp; float t_square; float t_got; void* t_ax; void* t_bp;
void t_run();
void t_caught();
}
// t_run goes into the middle of the game's sum with its registers set up; the game stores the speed and
// calls a function from a table, which is t_caught: it takes the stored speed and leaves.
#ifdef _WIN64
asm(R"(
.globl t_run
t_run:
    pushq %rbx
    pushq %rbp
    pushq %rsi
    pushq %rdi
    subq $0x88, %rsp
    movq %rsp, t_sp(%rip)
    movq t_this(%rip), %rdi
    movq t_table(%rip), %rax
    movss t_square(%rip), %xmm1
    xorps %xmm0, %xmm0
    jmpq *t_at(%rip)
.globl t_caught
t_caught:
    movss 0x28(%rsp), %xmm0
    movss %xmm0, t_got(%rip)
    movq %rax, t_ax(%rip)
    movq t_sp(%rip), %rsp
    addq $0x88, %rsp
    popq %rdi
    popq %rsi
    popq %rbp
    popq %rbx
    retq
)");
struct Menu { uint32_t at; uint8_t was, now; };
static const Menu MENU[] = {{0xFEE70, 0x84, 0x0C}, {0xEF612, 0x84, 0x30}, {0xF9473, 0x24, 0x47}, {0xF94C6, 0x29, 0x47}};
static const uint32_t ONLINE = 0xF9420;  // where the online answer goes, never changed
static const uint8_t ONLINE_STEP = 0x37;
static const uint32_t CLICKS[] = {0xB09BF3, 0xB09D84};
static const uint32_t JUMP = 0x381E1C, LOGOS = 0x160DE1A, OFF1 = 0xA54E07, OFF2 = 0xA54A35, SLOT = 0x1AAE714;
#else
asm(R"(
.globl _t_run
_t_run:
    pushl %ebx
    pushl %ebp
    pushl %esi
    pushl %edi
    movl %esp, _t_sp
    subl $0x100, %esp
    andl $-16, %esp
    leal 0x80(%esp), %ebp
    movl _t_this, %esi
    movl _t_table, %edx
    movl $0x1234, %eax
    movss _t_square, %xmm0
    jmpl *_t_at
.globl _t_caught
_t_caught:
    movss -0x50(%ebp), %xmm0
    movss %xmm0, _t_got
    movl %ecx, _t_ax
    movl _t_sp, %esp
    popl %edi
    popl %esi
    popl %ebp
    popl %ebx
    retl
)");
struct Menu { uint32_t at; uint8_t was, now; };
static const Menu MENU[] = {{0x194AD9, 0x84, 0x0C}, {0x187E9C, 0x84, 0x30}, {0x18FC33, 0x21, 0x38}, {0x18FC80, 0x24, 0x38}};
static const uint32_t ONLINE = 0x18FBEA;
static const uint8_t ONLINE_STEP = 0x28;
static const uint32_t CLICKS[] = {0xA11A85, 0xA11CC0};
static const uint32_t JUMP = 0x3A7364, LOGOS = 0x1146E96, OFF1 = 0x79A4E6, OFF2 = 0x799E8B, SLOT = 0x1454A28, GM = 0x1150414;
#endif

static uint8_t g_calc[0x40], g_player[0x800], g_other[0x800], g_anim[0x200], g_morpheme[0x4000], g_manager[0x100];
static void* g_table[16];
static void put(void* at, void* p) { memcpy(at, &p, sizeof p); }

static float jump(void* character, float speed) {
#ifdef _WIN64
    put(g_calc + 0x10, character);
    g_table[4] = (void*)t_caught;
#else
    put(g_calc + 8, character);
    g_table[4] = (void*)t_caught;
#endif
    t_this = g_calc;
    t_table = g_table;
    t_square = speed * speed;
    t_at = g_base + JUMP;
    t_got = -1;
    t_run();
    return t_got;
}
static bool near_to(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

static bool menu_is(bool on) {
    bool ok = g_base[ONLINE] == ONLINE_STEP;
    for (const Menu& m : MENU) ok = ok && g_base[m.at] == (on ? m.now : m.was);
    return ok;
}

static bool clicks_are(bool on) {
    bool ok = true;
    for (uint32_t at : CLICKS) ok = ok && !memcmp(g_base + at, on ? "\x2E\xE9" : "\x0F\x85", 2) && !g_base[at + 3];
    return ok;
}

// The game's own answer to a click with its setting off (it waits): copied to a page of its own from the
// comparison to the jump, with the way each of the two goes on replaced by a return.
static int click_now(int button) {
    static uint8_t* page = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
#ifdef _WIN64
    const int cmp = 4;
    static const uint8_t in[] = {0x57, 0x48, 0x89, 0xC8, 0x31, 0xFF}, no[] = {0x5F, 0x31, 0xC0, 0xC3}, yes[] = {0x5F, 0xB8, 1, 0, 0, 0, 0xC3};
#else
    const int cmp = 3;
    static const uint8_t in[] = {0x8B, 0x4C, 0x24, 0x04, 0x31, 0xD2}, no[] = {0x31, 0xC0, 0xC3}, yes[] = {0xB8, 1, 0, 0, 0, 0xC3};
#endif
    int32_t far_to;
    const uint8_t* from = g_base + CLICKS[button] - cmp;
    memcpy(&far_to, from + cmp + 2, 4);
    uint8_t* p = page;
    memcpy(p, in, sizeof in), p += sizeof in;
    memcpy(p, from, cmp + 6), p += cmp + 6;
    memcpy(p, no, sizeof no);
    memcpy(p + far_to, yes, sizeof yes);
    FlushInstructionCache(GetCurrentProcess(), page, 4096);
    static uint8_t settings[0x100];
    return ((int (*)(void*))page)(settings);
}

static DWORD WINAPI run(void*) {
    char kind[32] = "";
    GetEnvironmentVariableA("STANDIN", kind, sizeof kind);
    const bool plain = !strcmp(kind, "plain"), mod = !strcmp(kind, "mod"), unknown = !strcmp(kind, "unknown");
    g_out = fopen("harness.txt", "w");
    g_base = (uint8_t*)GetModuleHandleW(nullptr);
    const bool fixed = !unknown;
    check((g_base[OFF1] == 0x30) == fixed && g_base[OFF1 + 1] == 0xC0, "offline, asked at the start");
    check((g_base[OFF2] == 0x30) == fixed && g_base[OFF2 + 1] == 0xC0, "offline, asked when Steam reports in");
    check((g_base[LOGOS] == 1) == fixed, "logos");
    check(menu_is(fixed), "faster menu, and the online answer is as it was");

    check(clicks_are(fixed) && click_now(0) == fixed && click_now(1) == fixed, "clicks: both buttons count at once");

    typedef DWORD(WINAPI * Get)(DWORD, XINPUT_STATE*);
    typedef DWORD(WINAPI * Set)(DWORD, XINPUT_VIBRATION*);
    auto read = [] { XINPUT_STATE s{}; (*(Get volatile*)(g_base + SLOT))(0, &s); return s.Gamepad; };
    Sleep(1500);
    XINPUT_GAMEPAD g = read();
    if (fixed) check(g.wButtons == 0x1234 && g.sThumbLX == 0 && g.sThumbRX > 14000 && g.sThumbRX < 16500, "the deadzone, on without a settings file");
    setting("deadzone.txt", "on=0\ndeadzone=25\nantideadzone=36\n");
    Sleep(1500);
    g = read();
    check(g.wButtons == 0x1234 && g.sThumbLX == 5000 && g.sThumbRX == 12000, "the controller goes through as it is");
    XINPUT_VIBRATION v{77, 0};
    check((*(Set*)(g_base + SLOT - sizeof(void*)))(0, &v) == 77, "rumble goes through");
    setting("deadzone.txt", "on=1\ndeadzone=25\nantideadzone=36\n");
    Sleep(1500);
    g = read();
    if (fixed) check(g.wButtons == 0x1234 && g.sThumbLX == 0 && g.sThumbRX > 14000 && g.sThumbRX < 16500, "the deadzone, switched on while running");
    else check(g.sThumbLX == 5000 && g.sThumbRX == 12000, "no deadzone in an unknown version");
    Sleep(800);
    check(held(L"Local\\DS2EssentialsDeadzoneOn") == fixed, "the app can see the deadzone");
    check(held(L"Local\\DS2EssentialsOfflineOn") == fixed, "the app can see offline");
    check(held(L"Local\\DS2EssentialsJumpFixOn") == fixed, "the app can see the jump fix");
    setting("deadzone.txt", "on=0\ndeadzone=25\nantideadzone=36\n");
    Sleep(1200);
    g = read();
    check(g.sThumbLX == 5000 && g.sThumbRX == 12000, "the deadzone, switched off while running");

    if (!mod) {
        const float steady = 6.15f;
        check(near_to(jump(g_player, 5.5f), 5.5f), "jump: no animation yet, the game's own speed");
#ifdef _WIN64
        put(g_player + 0xF8, g_anim);
        check(near_to(jump(g_player, 5.5f), 5.5f), "jump: no morpheme, the game's own speed");
        put(g_anim + 0xF0, g_morpheme);
        memcpy(g_morpheme + 0x3798, &steady, 4);
        check(t_ax == g_table, "jump: the registers are as they were");
#else
        put(g_base + GM, g_manager);
        check(near_to(jump(g_player, 5.5f), 5.5f), "jump: no player, the game's own speed");
        put(g_manager + 0x74, g_player);
        check(near_to(jump(g_player, 5.5f), 5.5f), "jump: no morpheme, the game's own speed");
        put(g_player + 0x1C4, g_morpheme);
        memcpy(g_morpheme + 0xEE8, &steady, 4);
        check(near_to(jump(g_other, 5.5f), 5.5f), "jump: another character, the game's own speed");
        check(t_ax == (void*)0x1234, "jump: the registers are as they were");
#endif
        check(near_to(jump(g_player, 5.5f), fixed ? steady : 5.5f), "jump: the steady speed");
        Sleep(1200);
        setting("fixes.txt", "jumpfix=0\nskiplogos=1\noffline=1\nfastermenu=0\nnodoubleclickdelay=0\n");
        Sleep(1200);
        check(near_to(jump(g_player, 5.5f), 5.5f), "jump: switched off while running");
        check(!held(L"Local\\DS2EssentialsJumpFixOn"), "the app can see it's off");
        check(menu_is(false), "faster menu: switched off, the game's own code is back");
        check(clicks_are(false) && !click_now(0) && !click_now(1), "clicks: switched off, the game waits again");
        setting("fixes.txt", "jumpfix=1\nskiplogos=1\noffline=1\nfastermenu=1\nnodoubleclickdelay=1\n");
        Sleep(1200);
        check(near_to(jump(g_player, 5.5f), fixed ? steady : 5.5f), "jump: and on again");
        check(menu_is(fixed), "faster menu: and on again");
        check(clicks_are(fixed) && click_now(0) == fixed && click_now(1) == fixed, "clicks: and on again");
    }
    (void)plain;
    fprintf(g_out, "done\n");
    fclose(g_out);
    ExitProcess(0);
}
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) CloseHandle(CreateThread(nullptr, 0, run, nullptr, 0, nullptr));
    return TRUE;
}
