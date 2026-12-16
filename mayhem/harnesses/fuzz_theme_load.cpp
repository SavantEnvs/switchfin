// Fuzzes the user theme loader (app/src/utils/theme_file.cpp): the input is a theme JSON
// file dropped into <config dir>/themes/, read by themes::load() like the app does at start.
// The scratch config dir is created once under $TMPDIR; the theme file is rewritten for
// every input and themes::load() clears its previous result, so no state carries over.
#include <utils/theme_file.hpp>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <sys/stat.h>

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    const char* tmp = getenv("TMPDIR");
    std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/switchfin-theme-XXXXXX";
    char* d = mkdtemp(&tmpl[0]);
    if (!d) abort();
    g_dir = d;
    if (mkdir((g_dir + "/themes").c_str(), 0700) != 0) abort();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty()) LLVMFuzzerInitialize(nullptr, nullptr);
    std::string path = g_dir + "/themes/fuzz.json";
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) abort();
    if (size) fwrite(data, 1, size, f);
    fclose(f);
    themes::load(g_dir);
    for (auto& t : themes::all()) {
        float sum = 0;
        for (auto& c : t.colors) sum += c.second.r + c.second.g + c.second.b + c.second.a;
        (void)sum;
        (void)themes::find(t.id);
    }
    return 0;
}
