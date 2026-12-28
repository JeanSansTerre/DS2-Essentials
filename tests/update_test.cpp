// Native checks of the app's own update (app/update.h). With a zip and a version: that it comes out as the app.
#include "../app/update.h"
#include "../src/name.h"
using namespace ess;
static int fails;
static void check(bool ok, const char* what) {
    if (!ok) { printf("FAIL %s\n", what); fails++; }
}
static void le(std::string& s, uint32_t v, int n) { while (n--) s += (char)(v & 255), v >>= 8; }
static std::string zip(const std::string& data, uint32_t crc, int method = 0) {
    std::string z = "PK\3\4";
    le(z, 10, 2), le(z, 0, 2), le(z, method, 2), le(z, 0, 4), le(z, crc, 4), le(z, data.size(), 4), le(z, data.size(), 4), le(z, 5, 2), le(z, 0, 2);
    z += "a.exe" + data;
    const uint32_t dir = z.size();
    z += "PK\1\2";
    le(z, 10, 2), le(z, 10, 2), le(z, 0, 2), le(z, method, 2), le(z, 0, 4), le(z, crc, 4), le(z, data.size(), 4), le(z, data.size(), 4);
    le(z, 5, 2), le(z, 0, 4), le(z, 0, 4), le(z, 0, 4), le(z, 0, 4);
    z += "a.exe";
    const uint32_t n = z.size() - dir;
    z += "PK\5\6";
    le(z, 0, 4), le(z, 1, 2), le(z, 1, 2), le(z, n, 4), le(z, dir, 4), le(z, 0, 2);
    return z;
}
int main(int argc, char** argv) {
    check(version_newer("1.0.1", "1.0.0") && version_newer("1.0.10", "1.0.9") && version_newer("2.0.0", "1.9.9"), "newer");
    check(!version_newer("1.0.0", "1.0.0") && !version_newer("1.0.9", "1.0.10") && !version_newer("1.9.9", "2.0.0"), "not newer");
    check(!version_newer("1.0.1", "dev") && !version_newer("1.0.1", "test 6") && !version_newer("1.0", "0.9.0"), "only whole versions count");
    check(version_in_address("https://github.com/a/b/releases/tag/v1.0.1") == "1.0.1", "the version in GitHub's answer");
    for (const char* u : {"", "https://github.com/a/b/releases", "https://x/releases/tag/v1.0.1/../../e", "https://x/releases/tag/v1.0.1?x", "https://x/releases/tag/1.0.1",
                          "https://x/releases/tag/v1..1", "https://x/releases/tag/v99999.0.1"})
        check(version_in_address(u).empty(), u);
    check(crc32("123456789") == 0xCBF43926, "crc32");
    const std::string data(1000, 'x'), good = zip(data, crc32(data));
    check(unzip_only(good) == data, "a zip comes out");
    check(unzip_only(zip(data, 1)).empty(), "a wrong checksum doesn't");
    check(unzip_only(zip(data, crc32(data), 8)).empty(), "a compressed one doesn't");
    for (size_t n = 0; n < good.size(); n++) check(unzip_only(good.substr(0, n)).empty(), "one that's cut off doesn't");
    for (size_t n = 0; n < good.size(); n++) {  // a broken byte: the right file or nothing, and no crash
        for (int bit : {1, 0x80, 0xFF}) {
            std::string b = good;
            b[n] ^= bit;
            const std::string got = unzip_only(b);
            check(got.empty() || got == data, "one with a broken byte");
        }
    }
    if (argc > 2) {
        std::string z;
        FILE* f = fopen(argv[1], "rb");
        char buf[65536];
        for (size_t n; f && (n = fread(buf, 1, sizeof buf, f)) > 0;) z.append(buf, n);
        const std::string app = unzip_only(z);
        check(app.compare(0, 2, "MZ") == 0 && app.find(std::string(APP_NAME " ") + argv[2] + " " DLL_MARK) != std::string::npos, "the built zip holds the app");
    }
    if (!fails) printf("update ok\n");
    return fails;
}
