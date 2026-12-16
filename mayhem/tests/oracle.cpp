// Known-answer checks for the code the fuzz targets reach, built with normal flags by
// mayhem/build.sh and run by mayhem/test.sh. Prints one "PASS <name>" / "FAIL <name>" per check.
#include <client/client.hpp>
#include <utils/theme_file.hpp>
#include <api/jellyfin/media.hpp>
#include <api/jellyfin/system.hpp>
#include <lunasvg.h>
#include "../harnesses/http_mock.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <functional>
#include <string>
#include <unistd.h>
#include <sys/stat.h>

static int failures = 0;
static void check(const char* name, const std::function<bool()>& fn) {
    bool ok = false;
    try {
        ok = fn();
    } catch (const std::exception& e) {
        std::printf("  exception: %s\n", e.what());
    }
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) failures++;
}

static std::vector<remote::DirEntry> listWith(const std::string& url, int status, const std::string& body) {
    http_mock::body = body;
    http_mock::status = status;
    AppRemote conf;
    conf.name = "t";
    conf.url = url;
    return remote::create(conf)->list(url);
}

int main() {
    const std::string dav =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
        "<D:multistatus xmlns:D=\"DAV:\">"
        "<D:response><D:href>/dav/</D:href><D:propstat><D:prop>"
        "<D:resourcetype><D:collection/></D:resourcetype></D:prop></D:propstat></D:response>"
        "<D:response><D:href>/dav/My%20Movie.mkv</D:href><D:propstat><D:prop>"
        "<D:resourcetype/><D:getcontentlength>123456789</D:getcontentlength>"
        "<D:getlastmodified>Tue, 05 Mar 2024 10:20:30 GMT</D:getlastmodified>"
        "</D:prop></D:propstat></D:response>"
        "<D:response><D:href>http://127.0.0.1:8080/dav/Shows/</D:href><D:propstat><D:prop>"
        "<D:displayname>TV Shows</D:displayname>"
        "<D:resourcetype><D:collection/></D:resourcetype></D:prop></D:propstat></D:response>"
        "</D:multistatus>";

    check("webdav_entries", [&] {
        auto s = listWith("webdav://127.0.0.1:8080/dav/", 207, dav);
        return s.size() == 3 && s[0].type == remote::EntryType::UP;
    });
    check("webdav_file_name_size_date", [&] {
        auto s = listWith("webdav://127.0.0.1:8080/dav/", 207, dav);
        return s.size() == 3 && s[1].name == "My Movie.mkv" && s[1].type == remote::EntryType::FILE &&
               s[1].fileSize == 123456789ULL && s[1].path == "http://127.0.0.1:8080/dav/My%20Movie.mkv" &&
               s[1].modified.tm_year == 124 && s[1].modified.tm_mon == 2 && s[1].modified.tm_mday == 5;
    });
    check("webdav_displayname_dir_absolute_href", [&] {
        auto s = listWith("webdav://127.0.0.1:8080/dav/", 207, dav);
        return s.size() == 3 && s[2].name == "TV Shows" && s[2].type == remote::EntryType::DIR &&
               s[2].path == "http://127.0.0.1:8080/dav/Shows/";
    });
    check("webdav_default_namespace", [&] {
        auto s = listWith("webdav://127.0.0.1:8080/dav/", 207,
            "<multistatus xmlns=\"DAV:\"><response><href>/dav/</href><propstat><prop/></propstat></response>"
            "<response><href>/dav/a.txt</href><propstat><prop><getcontentlength>7</getcontentlength>"
            "</prop></propstat></response></multistatus>");
        return s.size() == 2 && s[1].name == "a.txt" && s[1].fileSize == 7;
    });
    check("webdav_bad_status_throws", [&] {
        try {
            listWith("webdav://127.0.0.1:8080/dav/", 404, dav);
        } catch (const remote::remote_error& e) {
            return std::string(e.what()) == "webdav propfind 404";
        }
        return false;
    });

    const std::string index =
        "<html><body><h1>Index of /files</h1><a href=\"?C=N;O=D\">Name</a>"
        "<a href=\"../\">Parent</a><a href=\"Season%201/\">Season 1/</a>"
        "<a href=\"clip%20one.mp4\">clip one.mp4</a>"
        "<a href=\"/files/abs/song.flac\">song</a></body></html>";
    check("apache_entries", [&] {
        auto s = listWith("http://127.0.0.1:8080/files/", 200, index);
        return s.size() == 4 && s[0].type == remote::EntryType::UP;
    });
    check("apache_names_types_paths", [&] {
        auto s = listWith("http://127.0.0.1:8080/files/", 200, index);
        return s.size() == 4 && s[1].name == "Season 1" && s[1].type == remote::EntryType::DIR &&
               s[1].path == "http://127.0.0.1:8080/files/Season%201/" && s[2].name == "clip one.mp4" &&
               s[2].type == remote::EntryType::FILE && s[3].name == "song.flac" &&
               s[3].path == "http://127.0.0.1:8080/files/abs/song.flac";
    });

    check("theme_parse_color", [&] {
        NVGcolor c;
        bool ok = themes::parseColor("#336699cc", c);
        bool bad = !themes::parseColor("336699", c) && !themes::parseColor("#12345", c);
        themes::parseColor("#336699cc", c);
        return ok && bad && std::fabs(c.r - 0x33 / 255.0f) < 1e-4 && std::fabs(c.b - 0x99 / 255.0f) < 1e-4 &&
               std::fabs(c.a - 0xcc / 255.0f) < 1e-4;
    });
    check("theme_load_user_file", [&] {
        char tmpl[] = "/tmp/sf-oracle-XXXXXX";
        char* d = mkdtemp(tmpl);
        if (!d) return false;
        std::string dir = d;
        mkdir((dir + "/themes").c_str(), 0700);
        std::ofstream(dir + "/themes/ocean.json")
            << R"({"name":"Ocean","base":"light","colors":{"brls/background":"#000080","bad":"red"}})";
        themes::load(dir);
        const ThemeFile* t = themes::find("ocean");
        bool ok = t && t->name == "Ocean" && t->base == brls::ThemeVariant::LIGHT && t->colors.size() == 1 &&
                  t->colors[0].first == "brls/background" && std::fabs(t->colors[0].second.b - 128 / 255.0f) < 1e-4;
        std::remove((dir + "/themes/ocean.json").c_str());
        rmdir((dir + "/themes").c_str());
        rmdir(dir.c_str());
        return ok;
    });

    check("jellyfin_item_json", [&] {
        auto j = nlohmann::json::parse(
            R"({"Id":"abc","Name":"Movie","Type":"Movie","ImageTags":{"Primary":"t1"},"IsFolder":false})");
        auto item = j.get<jellyfin::Item>();
        auto info = nlohmann::json::parse(R"({"Id":"s","ServerName":"Home","Version":"10.9.1"})")
                        .get<jellyfin::PublicSystemInfo>();
        return item.Id == "abc" && item.Name == "Movie" && item.ImageTags.at("Primary") == "t1" &&
               info.ServerName == "Home" && info.Version == "10.9.1";
    });

    check("lunasvg_render", [&] {
        auto doc = lunasvg::Document::loadFromData(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"20\" height=\"10\">"
            "<rect x=\"0\" y=\"0\" width=\"10\" height=\"10\" fill=\"#ff0000\"/></svg>");
        if (!doc || doc->width() != 20 || doc->height() != 10) return false;
        auto bmp = doc->renderToBitmap(20, 10);
        if (bmp.isNull()) return false;
        bmp.convertToRGBA();
        const uint8_t* p = bmp.data();
        const uint8_t* left = p + 5 * bmp.stride() + 2 * 4;
        const uint8_t* right = p + 5 * bmp.stride() + 15 * 4;
        return left[0] == 255 && left[1] == 0 && left[2] == 0 && left[3] == 255 && right[3] == 0;
    });

    std::printf("oracle: %d failed\n", failures);
    return failures ? 1 : 0;
}
