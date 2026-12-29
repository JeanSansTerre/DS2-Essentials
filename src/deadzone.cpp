// The stick deadzone in the game (deadzone.h has the sums). It goes by its settings file, which the
// app writes, so it changes at once, with the game running.
#include "common.h"
#include "deadzone.h"

namespace ess {

// All of it in one value, so the game's thread never sees half a change: on, dead, anti.
static volatile LONG g_setting;
static volatile LONG g_applied;  // the game has read a stick through it since it was turned on

void deadzone_poll() {
    Deadzone d;
    char text[128];
    static bool known;
    bool ok = read_data_file(L"deadzone.txt", text, sizeof text);
    // No file: it was never touched, so it's on. Any other trouble reading it isn't that.
    if (ok) ok = deadzone_parse(text, &d);
    else ok = !known && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND);
    if (ok) {
        known = true;
        const LONG now = d.on ? 1 << 16 | d.dead << 8 | d.anti : 0;
        if (now != g_setting) {
            if (!now) InterlockedExchange(&g_applied, 0);
            InterlockedExchange(&g_setting, now);
            if (now) logf("deadzone: on, %d%%, anti-deadzone %d%%", d.dead, d.anti);
            else logf("deadzone: off");
        }
    }
    if (g_setting) xinput_game_hook();

    static HANDLE signal;
    if (signal_app(&signal, DEADZONE_SIGNAL, g_setting && g_applied)) logf("deadzone: the game's sticks go through it");
}

static void stick(SHORT& sx, SHORT& sy, int dead, int anti) {
    auto clamp16 = [](float v) { return (SHORT)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); };
    float x = sx, y = sy;
    deadzone_in(x, y, dead);
    deadzone_out(x, y, anti);
    sx = clamp16(x);
    sy = clamp16(y);
}

void deadzone_apply(XINPUT_GAMEPAD* g) {
    const LONG s = g_setting;
    if (!s) return;
    stick(g->sThumbLX, g->sThumbLY, s >> 8 & 0xFF, s & 0xFF);
    stick(g->sThumbRX, g->sThumbRY, s >> 8 & 0xFF, s & 0xFF);
    if (!g_applied) InterlockedExchange(&g_applied, 1);
}

}  // namespace ess
