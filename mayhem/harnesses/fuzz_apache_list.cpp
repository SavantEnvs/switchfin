// Fuzzes the Apache/nginx directory-index client (app/src/client/apache.cpp): the input
// is the HTML index page the server returns, scanned by remote::Apache::list through the
// app's own entry point remote::create() with an http:// remote.
#include <client/client.hpp>
#include "http_mock.hpp"
#include <cstdint>
#include <cstddef>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    http_mock::body.assign(reinterpret_cast<const char*>(data), size);
    http_mock::status = 200;
    AppRemote conf;
    conf.name = "fuzz";
    conf.url = "http://127.0.0.1:8080/files/";
    try {
        auto client = remote::create(conf);
        auto entries = client->list(conf.url);
        size_t total = 0;
        for (auto& e : entries) total += e.name.size() + e.path.size() + (size_t)e.type;
        (void)total;
    } catch (const std::exception&) {
    }
    return 0;
}
