// The look presets, in Scholar of the First Sin (64-bit) and the original game (32-bit). On the character creation
// screen L3+X or F1 saves the look and L3+Y or F2 puts the chosen one on, gender included. F1 held for a second
// while playing saves the look of the character being played, so one from an older save can be used again. Each save
// is a preset of its own (looks.h); the app names them and chooses the one that's loaded.
//
// Both games do this the same way and keep a look in the same form, so a preset goes for both. The creation screen
// shows a double of the player, not the player. Its FeGroupCharaMakingTop (update at rva 0xec0c0 in Scholar 1.03,
// 0x185370 in the original 1.12) points to the screen's data, with the double (a handle) and the menu's state in it,
// where the ten choices are: class, gift, gender, face, hair and so on. On leaving the screen the game (0x4cc90;
// 0x1136a0) reads the double's whole look, face and body, as a record of 0xA2 bytes and gives that to the player. We
// read it the same way. To put a look back we use what the game itself copies a look onto its preview models with
// (0x4d880; 0x1142a0), then set the menu's choices to match. Class and gift are left as they are.
//
// Loading runs inside the screen's own update, on the game's thread, so only while that screen is open. The playing
// character is only ever read, in the camera's update (0x492880; 0x497d60), which the game also does each frame.
// Switched off, both of those are the game's own code again.
//
// A record has the shape a face's sliders make, not the sliders. For the app's import and export (ds2cp.h) the game's
// own functions turn one into the other, on a copy of a face's settings that nothing else sees.
#include "common.h"
#include "looks.h"
#include "name.h"
#include "MinHook.h"

namespace ess {

// The game's functions here are all methods: in 32-bit the object is in ecx. Ours that take the place of one say
// __fastcall there, with a second argument (edx) that nobody uses.
#ifdef _WIN64
#define METHOD
#define TAKES_SELF(self) self
static const size_t TOP_DATA = 0xC0, TOP_CLOSING = 0x19C, DATA_STATE = 0x3B28, DATA_DOUBLE = 0x3E20, STATE_CHOICES = 0x108;
static const size_t CHR_CTRL = 0x120, CTRL_MODEL = 0x80, MODEL_STORED = 0x68, FACE_GET = 0x180;  // in their tables of functions
static const size_t FACE_GEN = 0x18, GEN_PARAM = 0x20;
static const size_t GM_PLAYER = 0xD0, GM_STATE = 0x24AC, GM_TRANSITION = 0x24B1;
static const char* const UPDATE =
    "40 53 56 57 48 83 EC 60 0F 29 74 24 50 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 44 24 40 49 8B F9 4C 8B 89 C0 00 00 00 "
    "41 0F B6 F0 41 80 B9 D6 12 00 00 00";
// Where the game itself does each of these, so a version that keeps things elsewhere isn't touched.
static const char* const OPEN = "48 8B E9 48 8B 89 C0 00 00 00 48 81 C1 28 3B 00 00 E8";
static const char* const LEAVE =
    "48 8B CB E8 ?? ?? ?? ?? 48 8B C8 48 8B 10 FF 92 20 01 00 00 48 85 C0 74 2B 48 8B 10 48 8B C8 FF 92 80 00 00 00 "
    "48 8B C8 E8 ?? ?? ?? ?? 48 85 C0 74 12 4C 8B 00 48 8D 54 24 30 48 8B C8 41 FF 90 80 01 00 00";
static const int LEAVE_RESOLVE = 3, LEAVE_FACE = 40;
static const char* const COPY = "48 8B 8F F8 00 00 00 4C 8D 44 24 70 8D 56 02 48 81 C1 20 3E 00 00 E8";
static const int COPY_APPLY = 22;
static const char* const CHOOSE = "48 63 C2 44 89 84 81 08 01 00 00 83 FA 09 0F 87";
static const char* const CAMERA =
    "40 55 56 57 48 8D 6C 24 B9 48 81 EC D0 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 27 80 79 10 00 48 8B F2 48 8B F9 0F 84";
static const char* const STORED = "40 53 48 83 EC 20 48 8B D9 48 8B 49 28 48 8B 01 FF 50 50 48 8B 4B 28 0F B6 50 08 88 93 89 0F 00 00";
static const char* const MANAGER = "48 8B 05 ?? ?? ?? ?? 48 8B 80 D0 00 00 00";  // mov rax,[GameManagerImp]; mov rax,[rax+D0]
// A face's settings (0x4f6be0, 0x4f4a70 and 0x4f5680 in Scholar 1.03; 0x4f3ac0, 0x4f34d0 and 0x4f5c60 in the original).
static const size_t PAR_SHAPE = 0x18, PAR_READY = 0x2B, PAR_SLIDERS = 0xC4, SHAPE_GRIDS = 0x18;
static const char* const SHAPE_MAKE = "40 53 48 83 EC 20 48 8B D9 84 D2 74 0A 80 79 29 00 0F 85 ?? ?? ?? ?? 80 79 24 00 0F B6 41 2A";
static const char* const SHAPE_READ = "40 55 53 48 8B EC 4C 8B 41 18 F3 0F 10 05 ?? ?? ?? ?? F3 0F 10 15";
static const char* const SHAPE_SET =
    "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 81 EC E0 00 00 00 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 84 24 D0 00 "
    "00 00 BE 03 00 00 00 4C 8B FA 4C 8B F1";
#else
#define METHOD __thiscall
#define TAKES_SELF(self) self, void*
static const size_t TOP_DATA = 0x68, TOP_CLOSING = 0xDC, DATA_STATE = 0x2418, DATA_DOUBLE = 0x270C, STATE_CHOICES = 0x104;
static const size_t CHR_CTRL = 0x90, CTRL_MODEL = 0x40, MODEL_STORED = 0x34, FACE_GET = 0xC0;
static const size_t FACE_GEN = 0xC, GEN_PARAM = 0x1C;
static const size_t GM_PLAYER = 0x74, GM_STATE = 0xDEC, GM_TRANSITION = 0xDF1;
static const char* const UPDATE = "55 8B EC 83 EC 20 A1 ?? ?? ?? ?? 33 C5 89 45 FC 56 8B F1 8B 46 68 80 B8 62 0A 00 00 00 57 8B 7D 10";
static const char* const OPEN = "8B 4E 68 81 C1 18 24 00 00 E8";
static const char* const LEAVE =
    "8B CE E8 ?? ?? ?? ?? 8B 10 8B C8 8B 82 90 00 00 00 FF D0 85 C0 74 27 8B 10 8B C8 8B 42 40 FF D0 8B C8 E8 ?? ?? ?? ?? "
    "85 C0 74 13 8B 10 8B 92 C0 00 00 00";
static const int LEAVE_RESOLVE = 2, LEAVE_FACE = 34;
static const char* const COPY = "8B 8E 94 00 00 00 8D 95 58 FF FF FF 52 57 81 C1 0C 27 00 00 E8";
static const int COPY_APPLY = 20;
static const char* const CHOOSE = "55 8B EC 8B 55 08 8B 45 0C 89 84 91 04 01 00 00 83 FA 09 0F 87";
static const char* const CAMERA =
    "53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 81 EC F8 00 00 00 A1 ?? ?? ?? ?? 33 C5 89 45 FC "
    "56 57 8B 7B 08 8B F1 80 7E 14 00 89 7D D8 0F 84";
static const char* const STORED = "56 8B F1 8B 4E 14 8B 01 8B 50 28 FF D2 8A 40 04 8B 4E 14 88 86 C9 09 00 00";
static const char* const MANAGER = "8B 0D ?? ?? ?? ?? 8B 49 74 5F 85 C9 74 4D 8B 11 8B 82 90 00 00 00";  // mov ecx,[GameManagerImp]
static const size_t PAR_SHAPE = 0xC, PAR_READY = 0x1B, PAR_SLIDERS = 0xB4, SHAPE_GRIDS = 0x10;
static const char* const SHAPE_MAKE = "55 8B EC 80 7D 08 00 56 8B F1 74 0A 80 7E 19 00 0F 85 ?? ?? ?? ?? 80 7E 14 00 8A 46 1A";
static const char* const SHAPE_READ = "55 8B EC 83 EC 08 F3 0F 10 25 ?? ?? ?? ?? F3 0F 10 2D ?? ?? ?? ?? 8B 55 08 F2 0F 10 0D";
static const char* const SHAPE_SET =
    "55 8B EC 83 EC 6C A1 ?? ?? ?? ?? 33 C5 89 45 FC 8B 45 08 53 56 57 8B D9 89 45 94 C7 45 98 03 00 00 00 8D 75 A8";
#endif
static const int STATE_IN_WORLD = 0x1E;  // GM_STATE; GM_TRANSITION: 1 a change of it, 2 a warp, 4 back to the title

typedef void(METHOD* UpdateFn)(uint8_t* top, float dt, bool active, void* input);
typedef uint8_t*(METHOD* ResolveFn)(uint32_t* handle);
typedef bool(METHOD* RecordFn)(uint8_t* face, uint8_t* rec);
typedef bool(METHOD* ApplyFn)(uint8_t* models, int which, const uint8_t* rec);
typedef void(METHOD* ChooseFn)(uint8_t* state, int which, int value);
typedef uint8_t*(METHOD* GetFn)(uint8_t* self);
typedef void(METHOD* CameraFn)(uint8_t* self, float* dt);

typedef void(METHOD* MakeFn)(uint8_t* par, int unless_held);
typedef bool(METHOD* ShapeFn)(uint8_t* par, uint8_t* shape);

static MakeFn g_shape_make;   // the sliders into the shape
static ShapeFn g_shape_read;  // the shape into a record's bytes
static ShapeFn g_shape_set;   // a record's bytes into the shape, and its sliders

static UpdateFn o_update;
static CameraFn o_camera;
static ResolveFn g_resolve;
static GetFn g_face_of;
static ApplyFn g_apply;
static ChooseFn g_choose;
static uint8_t* g_stored;    // the character model's own function that gives the record a save holds
static uint8_t** g_manager;  // where the game keeps its GameManagerImp

static volatile DWORD g_seen;  // when the screen last updated
static volatile LONG g_open;   // it has, since we were switched on
static Look g_wait;            // just loaded, looked at again once the model has been rebuilt
static int g_wait_id;              // its preset
static int g_wait_tries;
static DWORD g_wait_at;

// The controllers' buttons as the game last read them, before anything is taken out.
struct Pad {
    WORD buttons;
    DWORD at;
    bool any;
};
static Pad g_pads[XUSER_MAX_COUNT];

static uint8_t* call_target(uint8_t* call) { return call + 5 + *(int32_t*)(call + 1); }
template <class F>
static F method(uint8_t* o, size_t slot) { return *(F*)(*(uint8_t**)o + slot); }
static uint8_t* get(uint8_t* o, size_t slot) { return method<GetFn>(o, slot)(o); }

static bool is_class(HWND w, const wchar_t* name) {
    wchar_t c[64];
    return w && GetClassNameW(w, c, 64) && !lstrcmpiW(c, name);
}
// The app's window counts as the game's, so a preset can be chosen there and loaded at once.
static bool app_in_front() { return is_class(GetForegroundWindow(), APP_CLASS); }
static bool typing_in_app() {
    GUITHREADINFO g = {};
    g.cbSize = sizeof g;
    return GetGUIThreadInfo(GetWindowThreadProcessId(GetForegroundWindow(), nullptr), &g) && is_class(g.hwndFocus, L"Edit");
}
static bool key(int k) {
    if (!(GetAsyncKeyState(k) & 0x8000)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId() || (app_in_front() && !typing_in_app());
}

// The controller while the app is in front, if the game doesn't read it then.
static WORD pad_behind_app() {
    static DWORD at;
    static WORD b;
    const DWORD now = GetTickCount();
    if (now - at < 30) return b;
    at = now;
    b = 0;
    if (!app_in_front()) return 0;
    for (DWORD u = 0; u < XUSER_MAX_COUNT; u++) {
        const Pad& p = g_pads[u];
        XINPUT_STATE st = {};
        if (p.any ? now - p.at <= 300 : u != 0) continue;  // the game reads it; or there's none
        if (xinput_read(u, &st) && (st.Gamepad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB)) b |= st.Gamepad.wButtons;
    }
    return b;
}

static uint8_t* whole_face(uint8_t* model) {
    uint8_t* face = model ? g_face_of(model) : nullptr;
    // The game's functions go through these two themselves, and not every one checks them.
    uint8_t* gen = face ? *(uint8_t**)(face + FACE_GEN) : nullptr;
    return gen && *(uint8_t**)(gen + GEN_PARAM) ? face : nullptr;
}
// The double's face, or null while its model is being loaded.
static uint8_t* face_of_double(uint8_t* data) {
    uint32_t* h = (uint32_t*)(data + DATA_DOUBLE);
    if (!(*h & 0xFFFFF80)) return nullptr;
    uint8_t* c = g_resolve(h);
    uint8_t* ctrl = c ? get(c, CHR_CTRL) : nullptr;
    return ctrl ? whole_face(get(ctrl, CTRL_MODEL)) : nullptr;
}

static bool read_record(uint8_t* face, uint8_t* rec) {
    alignas(16) uint8_t buf[LOOK_RECORD + 14] = {};
    if (!face || !method<RecordFn>(face, FACE_GET)(face, buf)) return false;
    buf[LOOK_FLAGS] &= 0x7F;
    memcpy(rec, buf, LOOK_RECORD);
    return true;
}

// A face's settings of our own, for the game's functions to work in. Made from a real one: that has the game's tables
// and memory functions in it. The numbers are in our memory, in grids as large as the game's, so it never gives any back.
struct Grid {
    uint32_t rows, columns;
    float *begin, *end, *room;
    void* memory;
};
struct Shaper {
    alignas(16) uint8_t par[0x210] = {};
    alignas(16) uint8_t shape[SHAPE_GRIDS + 4 * sizeof(Grid)] = {};
    float numbers[4][64] = {};

    bool copy(uint8_t* face) {
        uint8_t* real = *(uint8_t**)(*(uint8_t**)(face + FACE_GEN) + GEN_PARAM);
        uint8_t* from = *(uint8_t**)(real + PAR_SHAPE);
        if (!g_shape_make || !from) return false;
        memcpy(shape, from, sizeof shape);
        const uint32_t size[4] = {50, 30, 50, 0};  // a record has these three, 0: any
        for (int i = 0; i < 4; i++) {
            Grid& g = ((Grid*)(shape + SHAPE_GRIDS))[i];
            const uint32_t n = g.rows * g.columns;
            if (n > 64 || g.rows > 64 || (size[i] && n != size[i]) || g.end - g.begin != (ptrdiff_t)n) return false;
            g.begin = numbers[i];
            g.end = g.room = numbers[i] + n;
        }
        *(uint8_t**)(par + PAR_SHAPE) = shape;
        par[PAR_READY] = 1;
        return true;
    }
    // Each slider in turn moves the shape until it's at its value, which moves the ones before it a little. So it's
    // done again until nothing changes.
    bool make(const Sliders& s, uint8_t* bytes) {
        uint8_t last[LOOK_SHAPE_N] = {};
        bool any = false, zero = true;
        memcpy(par + PAR_SLIDERS, s.v, sizeof s.v);
        for (int i = 0; i < 40; i++) {
            g_shape_make(par, 0);
            if (!g_shape_read(par, bytes)) return false;
            if (!memcmp(last, bytes, sizeof last)) break;
            memcpy(last, bytes, sizeof last);
        }
        for (uint8_t b : last) any = any || b;
        for (float f : s.v) zero = zero && f == 0;
        return any || zero;  // (all zero: the game's tables aren't there yet)
    }
    bool sliders(const uint8_t* bytes, Sliders* out) {
        uint8_t in[LOOK_SHAPE_N];
        bool any = false, zero = true;
        memcpy(in, bytes, sizeof in);
        if (!g_shape_set(par, in)) return false;
        memcpy(out->v, par + PAR_SLIDERS, sizeof out->v);
        for (uint8_t b : in) any = any || b;
        for (float f : out->v) zero = zero && f == 0;
        return sliders_ok(*out) && (!zero || !any);
    }
};
// Gives a preset what it still lacks: the shape if it was imported, else the sliders. False: not now.
static bool complete(uint8_t* face, Preset* p) {
    if (!p->waiting && p->has_sliders) return true;
    Shaper s;
    Preset q = *p;
    if (!s.copy(face) || !(q.waiting ? s.make(q.sliders, q.look.rec + LOOK_SHAPE) : s.sliders(q.look.rec + LOOK_SHAPE, &q.sliders))) return false;
    q.waiting = false;
    q.has_sliders = true;
    *p = q;
    return true;
}
// Does that for all of them, one at a time, when something changed in their folder.
static void complete_all(uint8_t* face) {
    static DWORD at, wait;
    static FILETIME done;
    static int failed;  // only said once
    wchar_t path[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!face || !g_shape_make || GetTickCount() - at < wait) return;
    at = GetTickCount();
    wait = 250;
    if (!looks_path(data_dir(), L"looks", path) || !GetFileAttributesExW(path, GetFileExInfoStandard, &a) || !CompareFileTime(&a.ftLastWriteTime, &done)) return;
    for (const Preset& was : looks_all(data_dir())) {
        if (!was.waiting && was.has_sliders) continue;
        Preset p = was;
        if (complete(face, &p) && looks_write(data_dir(), p))
            return logf("look presets: number %d %s", p.id, was.waiting ? "was imported, its shape is made" : "has its sliders now, for the export");
        if (failed != p.id) logf("look presets: number %d can't be completed yet", p.id);
        failed = p.id;
        wait = 3000;  // the face may not be whole yet
    }
    if (wait == 250) done = a.ftLastWriteTime;
}

static bool apply_record(uint8_t* data, const uint8_t* rec) {
    if (!face_of_double(data)) return false;
    alignas(16) uint8_t buf[LOOK_RECORD + 14] = {};
    memcpy(buf, rec, LOOK_RECORD);
    return g_apply(data + DATA_DOUBLE, 0, buf);
}

// The game rounds a look down a little each time it's put on and read back. So what came back after loading is kept:
// saving that is no new look, but the preset it came from.
static uint8_t g_back[LOOK_RECORD];
static int g_back_id;  // 0: none
static void came_back(const uint8_t* now) {
    if (!g_wait_id || !look_same(now, g_wait.rec)) return;
    memcpy(g_back, now, LOOK_RECORD);
    g_back_id = g_wait_id;
}

// Saves it and has it be the one that's loaded next.
static void store(const Look& l) {
    Preset p;
    const Added a = looks_add(data_dir(), l, &p);
    if (a == ADD_FAILED || !looks_choose(data_dir(), p.id)) return logf("look presets: it couldn't be saved");
    logf("look presets: %s number %d", a == ADD_NEW ? "saved as" : "saved already, as", p.id);
}

static bool asked() {  // by the app, for the look there is now
    static DWORD at;
    if (GetTickCount() - at < 100) return false;
    at = GetTickCount();
    return looks_asked(data_dir());
}
static void answer(const Look& l) { logf("look presets: %s", looks_answer(data_dir(), l) ? "given to the app, to overwrite one" : "it couldn't be given to the app"); }

static bool look_now(uint8_t* data, Look* out) {
    Look& l = *out;
    if (!read_record(face_of_double(data), l.rec)) return false;
    Preset p;
    if (g_back_id && !memcmp(l.rec, g_back, LOOK_RECORD) && looks_read(data_dir(), g_back_id, &p) && look_same(p.look.rec, g_back)) l = p.look;
    else memcpy(l.choice, data + DATA_STATE + STATE_CHOICES, sizeof l.choice);
    return true;
}
static void save(uint8_t* data) {
    Look l = {};
    if (look_now(data, &l)) store(l);
    else logf("look presets: not saved, the character is still loading");
}

static void load(uint8_t* data) {
    Preset p;
    const Look& l = p.look;
    uint8_t now[LOOK_RECORD];
    if (!looks_chosen(data_dir(), &p)) return logf("look presets: none to load yet");
    if (!read_record(face_of_double(data), now)) return logf("look presets: not loaded, the character is still loading");
    if (p.waiting) {
        if (!complete(face_of_double(data), &p)) return logf("look presets: not loaded, number %d was imported and its shape can't be made", p.id);
        looks_write(data_dir(), p);
    }
    uint8_t* state = data + DATA_STATE;
    const bool other = !l.rec[LOOK_GENDER] != !now[LOOK_GENDER];
    // The menu's own way to change gender, then the look, which goes on top of the new body.
    if (other) g_choose(state, 2, l.rec[LOOK_GENDER] ? 1 : 0);
    if (!apply_record(data, l.rec)) return logf("look presets: not loaded, the character is still loading");
    memcpy(state + STATE_CHOICES + 8, l.choice + 2, sizeof l.choice - 8);  // what the menu shows as chosen
    g_wait = l;
    g_wait_id = p.id;
    g_wait_tries = other ? 6 : 1;
    g_wait_at = GetTickCount();
    if (read_record(face_of_double(data), now)) came_back(now);
    logf("look presets: loaded number %d%s", p.id, other ? ", the other gender" : "");
}

// A little later: is it still that look? Another gender's head is loaded from the disk and may come in as the game
// makes it, so then the look goes on again.
static void look_again(uint8_t* data) {
    if (!g_wait_tries || GetTickCount() - g_wait_at < 400) return;
    g_wait_at = GetTickCount();
    g_wait_tries--;
    uint8_t now[LOOK_RECORD];
    if (!read_record(face_of_double(data), now)) return;
    came_back(now);
    if (look_same(now, g_wait.rec) || !g_wait_tries) return;
    logf("look presets: not on yet, once more");
    apply_record(data, g_wait.rec);
}

static void buttons(uint8_t* data) {
    static bool was_save, was_load;
    const WORD behind = pad_behind_app();
    bool s = key(VK_F1) || (behind & XINPUT_GAMEPAD_X), l = key(VK_F2) || (behind & XINPUT_GAMEPAD_Y);
    for (const Pad& p : g_pads) {
        if (!p.any || GetTickCount() - p.at > 300 || !(p.buttons & XINPUT_GAMEPAD_LEFT_THUMB)) continue;
        s = s || (p.buttons & XINPUT_GAMEPAD_X);
        l = l || (p.buttons & XINPUT_GAMEPAD_Y);
    }
    const bool do_save = s && !was_save, do_load = l && !was_load;
    was_save = s;
    was_load = l;
    if (do_save) save(data);
    else if (do_load) load(data);
}

static bool screen_open() { return g_open && GetTickCount() - g_seen < 300; }

static void __fastcall hk_update(TAKES_SELF(uint8_t* top), float dt, bool active, void* input) {
    uint8_t* data = *(uint8_t**)(top + TOP_DATA);
    if (data && !top[TOP_CLOSING]) {
        if (!g_open || GetTickCount() - g_seen > 1000) {
            g_wait_tries = 0;
            logf("look presets: the creation screen is open");
        }
        g_seen = GetTickCount();
        g_open = 1;
        buttons(data);
        look_again(data);
        Look l = {};
        if (asked() && look_now(data, &l)) answer(l);
        complete_all(face_of_double(data));
    }
    o_update(top, dt, active, input);
}

static uint8_t* model_playing(uint8_t* gm) {
    uint8_t* chr = *(uint8_t**)(gm + GM_PLAYER);
    uint8_t* ctrl = chr ? get(chr, CHR_CTRL) : nullptr;
    uint8_t* model = ctrl ? get(ctrl, CTRL_MODEL) : nullptr;
    // Only a model that keeps its record the way a player's does.
    return model && method<uint8_t*>(model, MODEL_STORED) == g_stored ? model : nullptr;
}
static bool look_playing(uint8_t* gm, Look* out) {
    uint8_t* model = model_playing(gm);
    return model && look_from_record(get(model, MODEL_STORED), out);
}

static void __fastcall hk_camera(TAKES_SELF(uint8_t* self), float* dt) {
    o_camera(self, dt);
    static bool was, held;
    static DWORD since;
    const bool down = key(VK_F1);
    if (down && !was) {
        held = true;
        since = GetTickCount();
    }
    was = down;
    uint8_t* gm = *g_manager;
    const bool playing = !screen_open() && gm && *(int*)(gm + GM_STATE) == STATE_IN_WORLD && !(gm[GM_TRANSITION] & 7);
    Look l = {};
    if (playing && asked() && look_playing(gm, &l)) answer(l);
    if (playing) complete_all(whole_face(model_playing(gm)));
    if (!down || !playing) held = false;
    if (!held || GetTickCount() - since < 1000) return;
    held = false;
    if (look_playing(gm, &l)) store(l);
    else logf("look presets: this character's look couldn't be read");
}

static uint8_t *g_update, *g_camera;  // null: not found, or not to be had

static void find_places() {
    uint8_t *update = find_pattern(UPDATE), *open = find_pattern(OPEN), *leave = find_pattern(LEAVE), *copy = find_pattern(COPY),
            *choose = find_pattern(CHOOSE);
    if (!update || !open || !leave || !copy || !choose) {
        logf("look presets: the creation screen wasn't found (%d %d %d %d %d)", !!update, !!open, !!leave, !!copy, !!choose);
        return;
    }
    g_resolve = (ResolveFn)call_target(leave + LEAVE_RESOLVE);
    g_face_of = (GetFn)call_target(leave + LEAVE_FACE);
    g_apply = (ApplyFn)call_target(copy + COPY_APPLY);
    g_choose = (ChooseFn)choose;
    uint8_t *make = find_pattern(SHAPE_MAKE), *read = find_pattern(SHAPE_READ), *set = find_pattern(SHAPE_SET);
    if (make && read && set) {
        g_shape_make = (MakeFn)make;
        g_shape_read = (ShapeFn)read;
        g_shape_set = (ShapeFn)set;
    } else {
        logf("look presets: no import or export (%d %d %d)", !!make, !!read, !!set);
    }
    if (MH_CreateHook(update, (void*)hk_update, (void**)&o_update) != MH_OK) {
        logf("look presets: hook FAILED");
        return;
    }
    g_update = update;
    uint8_t *camera = find_pattern(CAMERA), *manager = find_pattern(MANAGER);
    g_stored = find_pattern(STORED);
    if (!camera || !manager || !g_stored || MH_CreateHook(camera, (void*)hk_camera, (void**)&o_camera) != MH_OK) {
        logf("look presets: no saving while playing (%d %d %d)", !!camera, !!manager, !!g_stored);
        return;
    }
    int32_t to;
#ifdef _WIN64
    memcpy(&to, manager + 3, 4);
    g_manager = (uint8_t**)(manager + 7 + to);
#else
    memcpy(&to, manager + 2, 4);
    g_manager = (uint8_t**)to;
#endif
    g_camera = camera;
}

void look_poll(bool want) {
    static bool looked, on;
    if (want == on) return;
    if (want && !looked) {
        looked = true;
        find_places();
        if (g_update) xinput_game_hook();
    }
    on = want;
    if (!g_update) return;
    if (!want) InterlockedExchange(&g_open, 0);
    bool ok = true;
    for (uint8_t* p : {g_update, g_camera})
        if (p) ok = (want ? MH_EnableHook(p) : MH_DisableHook(p)) == MH_OK && ok;
    if (!want) InterlockedExchange(&g_open, 0);  // (it may have run in between)
    logf("look presets: %s%s", want ? "on" : "off", ok ? "" : ", but not all of it could be set");
}

// On the creation screen, X and Y with L3 held are ours, until they're let go.
void look_pad(DWORD user, XINPUT_GAMEPAD* g) {
    if (user >= XUSER_MAX_COUNT) return;
    Pad& p = g_pads[user];
    p.buttons = g->wButtons;
    p.at = GetTickCount();
    p.any = true;
    static WORD hidden_by[XUSER_MAX_COUNT];  // per pad: an idle second one mustn't clear it
    WORD& b = g->wButtons;
    WORD h = hidden_by[user] & b;
    if (screen_open() && (b & XINPUT_GAMEPAD_LEFT_THUMB)) h |= b & (XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y);
    hidden_by[user] = h;
    b &= ~h;
}

}  // namespace ess
