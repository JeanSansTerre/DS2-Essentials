// The parts of the app's own update that don't need Windows: which version is newer, and getting the
// app out of the release's zip. tests/update_test.cpp runs them.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

namespace ess {

struct Version {
    int n[3] = {0, 0, 0};
};
// Only "1.2.3", nothing before, between or after.
inline bool version_parse(const std::string& s, Version* out) {
    Version v;
    size_t at = 0;
    for (int i = 0; i < 3; i++) {
        size_t digits = 0;
        for (; at < s.size() && s[at] >= '0' && s[at] <= '9'; at++, digits++) v.n[i] = v.n[i] * 10 + (s[at] - '0');
        if (digits < 1 || digits > 4) return false;
        if (i < 2 && (at >= s.size() || s[at++] != '.')) return false;
    }
    if (at != s.size()) return false;
    *out = v;
    return true;
}
inline bool version_newer(const std::string& there, const std::string& here) {
    Version a, b;
    if (!version_parse(there, &a) || !version_parse(here, &b)) return false;  // a test build looks for nothing
    for (int i = 0; i < 3; i++)
        if (a.n[i] != b.n[i]) return a.n[i] > b.n[i];
    return false;
}
// GitHub sends releases/latest on to releases/tag/v1.2.3. Gives 1.2.3, or nothing.
inline std::string version_in_address(const std::string& url) {
    const std::string mark = "/releases/tag/v";
    const size_t at = url.rfind(mark);
    Version v;
    const std::string s = at == std::string::npos ? "" : url.substr(at + mark.size());
    return version_parse(s, &v) ? s : "";
}

inline uint32_t crc32(const std::string& s) {
    uint32_t c = 0xFFFFFFFF;
    for (unsigned char b : s) {
        c ^= b;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (c & 1 ? 0xEDB88320 : 0);
    }
    return ~c;
}
// A file from the zips that build.sh makes, which aren't compressed. Checked against the zip's own
// checksum. Empty: it isn't there, it's another kind of zip, or damaged. With no name, the zip's only file.
inline std::string unzip_file(const std::string& zip, const std::string& name) {
    auto u16 = [&](size_t at) { return (uint32_t)(uint8_t)zip[at] | (uint32_t)(uint8_t)zip[at + 1] << 8; };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    const size_t end = zip.rfind("PK\5\6");
    if (end == std::string::npos || zip.size() - end < 22) return "";
    const uint32_t files = u16(end + 10);
    if (name.empty() && files != 1) return "";
    size_t dir = u32(end + 16);
    for (uint32_t i = 0; i < files; i++) {
        if (dir > zip.size() || zip.size() - dir < 46 || zip.compare(dir, 4, "PK\1\2")) return "";
        const size_t length = u16(dir + 28);
        std::string its = zip.substr(dir + 46, length);
        for (char& c : its) if (c == '/') c = '\\';
        if (!name.empty() && its != name) {
            dir += 46 + length + u16(dir + 30) + u16(dir + 32);
            continue;
        }
        const uint32_t method = u16(dir + 10), crc = u32(dir + 16), packed = u32(dir + 20), size = u32(dir + 24);
        const size_t local = u32(dir + 42);
        if (method != 0 || packed != size || local > zip.size() || zip.size() - local < 30 || zip.compare(local, 4, "PK\3\4")) return "";
        const size_t data = local + 30 + u16(local + 26) + u16(local + 28);
        if (data > zip.size() || zip.size() - data < size) return "";
        const std::string out = zip.substr(data, size);
        return crc32(out) == crc ? out : "";
    }
    return "";
}
inline std::string unzip_only(const std::string& zip) { return unzip_file(zip, ""); }

}  // namespace ess
