// Fuzzes the vendored lunasvg SVG library (library/lunasvg) the way switchfin's
// SVGImage::setImageFromSVGString uses it: load the document, render it, convert to RGBA.
//
// Like the app (app/src/utils/config.cpp registers borealis' regular font with
// lunasvg_add_font_face_from_data at startup), LLVMFuzzerInitialize registers the bundled
// resources/font/switch_font.ttf once as the default ("") family, so <text> reaches glyph
// rendering. The font cache is only written there; inputs cannot add or remove faces.
#include <lunasvg.h>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>
#include <unistd.h>
#include <limits.h>

static std::vector<char>* g_font;  // kept alive for the process: lunasvg keeps a pointer to it

static bool read_file(const std::string& path, std::vector<char>& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return !out.empty();
}

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    // The binary lives at /mayhem/<target> in the image, next to the repo's resources/.
    std::vector<std::string> candidates;
    char exe[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (len > 0) {
        std::string dir(exe, static_cast<size_t>(len));
        dir = dir.substr(0, dir.rfind('/'));
        candidates.push_back(dir + "/resources/font/switch_font.ttf");
    }
    candidates.push_back("/mayhem/resources/font/switch_font.ttf");
    g_font = new std::vector<char>();
    for (const auto& p : candidates) {
        g_font->clear();
        if (read_file(p, *g_font)) {
            lunasvg_add_font_face_from_data("", false, false, g_font->data(), g_font->size(), nullptr, nullptr);
            return 0;
        }
    }
    std::fprintf(stderr, "fuzz_lunasvg: switch_font.ttf not found; fuzzing without a font\n");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    auto doc = lunasvg::Document::loadFromData(reinterpret_cast<const char*>(data), size);
    if (!doc) return 0;
    (void)doc->width();
    (void)doc->height();
    auto bitmap = doc->renderToBitmap(64, 64);
    if (!bitmap.isNull()) bitmap.convertToRGBA();
    return 0;
}
