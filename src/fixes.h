// The jump fix, the logo skip, starting offline, the faster menu, the clicks, the look presets and the borderless window: their settings file and the machine code of the
// jump fix, without Windows headers, so the app, the DLL and tests/fixes_test.cpp share them.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ess {

struct Fixes {
    bool jump = true, logos = true, offline = true, menu = true, clicks = true, looks = true;  // on without a settings file: installing is enough
    bool borderless = false;  // changes what the game looks like, so only when asked for
};

// fixes.txt in the data folder. The app writes it, the DLL reads it.
inline int fixes_format(const Fixes& f, char* out, size_t n) {
    return snprintf(out, n, "jumpfix=%d\nskiplogos=%d\noffline=%d\nfastermenu=%d\nnodoubleclickdelay=%d\nlookpresets=%d\nborderless=%d\n", f.jump ? 1 : 0, f.logos ? 1 : 0, f.offline ? 1 : 0,
                    f.menu ? 1 : 0, f.clicks ? 1 : 0, f.looks ? 1 : 0, f.borderless ? 1 : 0);
}
// False: not a whole file of ours, *out is left as it was.
inline bool fixes_parse(const char* text, Fixes* out) {
    int jump, logos, offline, menu = 1, clicks = 1, looks = 1, borderless = 0;  // older files end before these
    if (sscanf(text, "jumpfix=%d skiplogos=%d offline=%d fastermenu=%d nodoubleclickdelay=%d lookpresets=%d borderless=%d", &jump, &logos, &offline, &menu, &clicks, &looks,
               &borderless) < 3) return false;
    out->jump = jump != 0;
    out->logos = logos != 0;
    out->offline = offline != 0;
    out->menu = menu != 0;
    out->clicks = clicks != 0;
    out->looks = looks != 0;
    out->borderless = borderless != 0;
    return true;
}

// Held by the DLL while the fix is in place in the game; the app shows it.
#define JUMPFIX_SIGNAL L"Local\\DS2EssentialsJumpFixOn"
#define OFFLINE_SIGNAL L"Local\\DS2EssentialsOfflineOn"
#define BORDERLESS_SIGNAL L"Local\\DS2EssentialsBorderlessOn"

// The code that runs in the middle of the game's jump sum (fixes.cpp): xmm0 becomes the character's
// steady speed, and *used becomes 1. If anything on the way is missing, neither changes.
const int JUMP_CODE_SIZE = 96;

// Scholar (64-bit). rdi is the game's PlayerGameParamCalculator, +0x10 its character. Runs in place
// of nothing: `next` is MinHook's copy of the replaced instruction.
inline int jump_code_x64(uint8_t* out, uint64_t next, uint64_t used) {
    static const uint8_t code[] = {
        0x50,                                            // push rax
        0x48, 0x8B, 0x47, 0x10,                          // mov rax,[rdi+10]
        0x48, 0x85, 0xC0, 0x74, 0x2D,                    // null: to the pop
        0x48, 0x8B, 0x80, 0xF8, 0x00, 0x00, 0x00,        // mov rax,[rax+F8]
        0x48, 0x85, 0xC0, 0x74, 0x21,
        0x48, 0x8B, 0x80, 0xF0, 0x00, 0x00, 0x00,        // mov rax,[rax+F0]  (MorphemeChrCtrl)
        0x48, 0x85, 0xC0, 0x74, 0x15,
        0xF3, 0x0F, 0x10, 0x80, 0x98, 0x37, 0x00, 0x00,  // movss xmm0,[rax+3798]
        0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,              // mov rax,used
        0xC6, 0x00, 0x01,                                // mov byte [rax],1
        0x58,                                            // pop rax
        0xFF, 0x25, 0x00, 0x00, 0x00, 0x00,              // jmp [the address that follows]
    };
    static_assert(sizeof code + 8 <= JUMP_CODE_SIZE, "");
    memcpy(out, code, sizeof code);
    memcpy(out + 44, &used, 8);
    memcpy(out + sizeof code, &next, 8);
    return (int)sizeof code + 8;
}

// The original game (32-bit). It goes in at the 8 bytes before the store, as the Baby Jump mod does,
// and does those itself; `next` is right after them. esi is the calculator, +8 its character. The
// speed is found by the way that mod found it, from GameManagerImp (`gm` holds its address) to the
// player; for any other character the game's own speed stays.
inline int jump_code_x86(uint8_t* out, uint32_t at, uint32_t next, uint32_t gm, uint32_t used) {
    static const uint8_t code[] = {
        0x8B, 0xC8,                                      // mov ecx,eax        (the game's own three)
        0x8B, 0x42, 0x10,                                // mov eax,[edx+10]
        0x0F, 0x51, 0xC0,                                // sqrtps xmm0,xmm0
        0x50,                                            // push eax
        0xA1, 0, 0, 0, 0,                                // mov eax,[gm]
        0x85, 0xC0, 0x74, 0x25,                          // null: to the pop
        0x8B, 0x40, 0x74,                                // mov eax,[eax+74]   (the player)
        0x85, 0xC0, 0x74, 0x1E,
        0x3B, 0x46, 0x08, 0x75, 0x19,                    // cmp eax,[esi+8]: another character
        0x8B, 0x80, 0xC4, 0x01, 0x00, 0x00,              // mov eax,[eax+1C4]
        0x85, 0xC0, 0x74, 0x0F,
        0xF3, 0x0F, 0x10, 0x80, 0xE8, 0x0E, 0x00, 0x00,  // movss xmm0,[eax+EE8]
        0xC6, 0x05, 0, 0, 0, 0, 0x01,                    // mov byte [used],1
        0x58,                                            // pop eax
        0xE9, 0, 0, 0, 0,                                // jmp next
    };
    static_assert(sizeof code <= JUMP_CODE_SIZE, "");
    memcpy(out, code, sizeof code);
    memcpy(out + 10, &gm, 4);
    memcpy(out + 50, &used, 4);
    const uint32_t rel = next - (at + (uint32_t)sizeof code);
    memcpy(out + sizeof code - 4, &rel, 4);
    return (int)sizeof code;
}

}  // namespace ess
