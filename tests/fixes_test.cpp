// Native checks of the settings file (src/fixes.h) and the versions of the jump fix's code: its
// jumps must land on instructions. tests/standin runs that code for real, in the game's own.
#include "fixes.h"
#include <initializer_list>
using namespace ess;
static int fails;
static void check(bool ok, const char* what) {
    if (!ok) { printf("FAIL %s\n", what); fails++; }
}
int main() {
    Fixes f, r;
    check(f.jump && f.logos && f.offline && f.menu && f.clicks && f.looks && !f.borderless, "all on without a file, but the borderless window");
    char t[128];
    f.jump = f.offline = f.menu = f.clicks = f.looks = false, f.borderless = true;
    fixes_format(f, t, sizeof t);
    check(fixes_parse(t, &r) && !r.jump && r.logos && !r.offline && !r.menu && !r.clicks && !r.looks && r.borderless, "the settings come back as saved");
    check(!fixes_parse("jumpfix=1\nskip", &r) && !r.jump, "half a file changes nothing");
    check(fixes_parse("jumpfix=0\nskiplogos=0\noffline=0\n", &r) && !r.offline && r.menu, "a file from test 1: the menu is on");
    check(fixes_parse("jumpfix=0\nskiplogos=0\noffline=0\nfastermenu=0\n", &r) && !r.menu && r.clicks, "a file from test 3: the clicks are on");
    check(fixes_parse("jumpfix=0\nskiplogos=0\noffline=0\nfastermenu=0\nnodoubleclickdelay=0\n", &r) && !r.clicks && r.looks, "a file from 1.0: the look presets are on");
    check(fixes_parse("jumpfix=1\nskiplogos=1\noffline=1\nfastermenu=1\nnodoubleclickdelay=1\nlookpresets=0\n", &r) && !r.looks && !r.borderless,
          "a file from 1.2: no borderless window");
    uint8_t c[JUMP_CODE_SIZE];
    jump_code_x64(c, 0x1122334455667788, 0x99AABBCCDDEEFF00);
    for (int at : {10, 22, 34}) check(c[at - 2] == 0x74 && c[at + c[at - 1]] == 0x58, "x64: a null goes to the pop");
    check(c[44] == 0x00 && c[51] == 0x99 && c[62] == 0x88, "x64: the addresses are in place");
    const int n = jump_code_x86(c, 0x1000, 0x500, 0x11223344, 0x55667788);
    for (int at : {18, 25, 30, 40}) check((c[at - 2] & 0xFE) == 0x74 && c[at + c[at - 1]] == 0x58, "x86: a null goes to the pop");
    check(c[10] == 0x44 && c[50] == 0x88 && c[53] == 0x55 && c[54] == 0x01, "x86: the addresses are in place");
    int32_t rel;
    memcpy(&rel, c + n - 4, 4);
    check(0x1000 + n + rel == 0x500, "x86: it goes back to the game");
    if (!fails) printf("fixes ok\n");
    return fails;
}
