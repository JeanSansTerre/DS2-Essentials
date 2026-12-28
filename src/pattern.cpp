#include "common.h"
#include <stdlib.h>

namespace ess {

uint8_t* find_pattern(const char* pat) {
    uint8_t bytes[128];
    bool wild[128];
    int n = 0;
    for (const char* p = pat; *p && n < 128;) {
        if (*p == ' ') { p++; continue; }
        wild[n] = p[0] == '?';
        const char h[3] = {p[0], p[1], 0};
        bytes[n] = wild[n] ? 0 : (uint8_t)strtoul(h, nullptr, 16);
        n++;
        p += 2;
    }
    uint8_t* base = (uint8_t*)game_base();
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t* s = base + sec->VirtualAddress;
        const size_t size = sec->Misc.VirtualSize;
        for (size_t k = 0; k + n <= size; k++) {
            int j = 0;
            while (j < n && (wild[j] || s[k + j] == bytes[j])) j++;
            if (j == n) return s + k;
        }
        return nullptr;
    }
    return nullptr;
}

}  // namespace ess
