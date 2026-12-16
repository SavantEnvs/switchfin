// Fuzzes the WebDAV client (app/src/client/webdav.cpp): the input is the body of the
// server's PROPFIND 207 Multi-Status reply, parsed by remote::Webdav::list through the
// app's own entry point remote::create() with a webdav:// remote.
#include <client/client.hpp>
#include "http_mock.hpp"
#include <cstdint>
#include <cstddef>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    http_mock::body.assign(reinterpret_cast<const char*>(data), size);
    http_mock::status = 207;
    AppRemote conf;
    conf.name = "fuzz";
    conf.url = "webdav://127.0.0.1:8080/dav/";
    try {
        auto client = remote::create(conf);
        auto entries = client->list(conf.url);
        size_t total = 0;
        for (auto& e : entries) total += e.name.size() + e.path.size() + (size_t)e.type;
        (void)total;
    } catch (const std::exception&) {
        // remote_error, std::stoull's invalid_argument/out_of_range: the app catches these too.
    }
    return 0;
}
