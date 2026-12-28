// The game versions this was made for and checked against. On any other, the DLL only passes the
// controller on and the app won't install it. Told apart by the exe's size in memory, as the Baby
// Jump mods do. Without Windows headers: the app and the DLL share it.
#pragma once
#include <stdint.h>

namespace ess {

struct GameVersion {
    bool x64;             // Scholar of the First Sin is 64-bit, the original game 32-bit
    uint32_t image_size;  // SizeOfImage in the exe's header
    const char* version;
};
static const GameVersion SCHOLAR = {true, 30892032, "1.03"};
static const GameVersion ORIGINAL = {false, 31145984, "1.12"};

}  // namespace ess
