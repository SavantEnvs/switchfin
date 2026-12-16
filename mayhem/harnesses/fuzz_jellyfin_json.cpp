// Fuzzes the Jellyfin REST response models (app/include/api/jellyfin/*.hpp): what
// jellyfin::getJSON does with a server reply — nlohmann::json::parse then .get<T>().
// The first byte picks the response model, the rest is the JSON body.
#include <api/jellyfin/media.hpp>
#include <api/jellyfin/system.hpp>
#include <api/jellyfin/device.hpp>
#include <cstdint>
#include <cstddef>
#include <vector>

template <typename T>
static void decode(const nlohmann::json& j) {
    T v = j.get<T>();
    nlohmann::json back = v;  // round-trip like the app's cache/save paths
    (void)back.dump();
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1) return 0;
    uint8_t sel = data[0];
    try {
        auto j = nlohmann::json::parse(data + 1, data + size);
        switch (sel % 20) {
        case 0: decode<jellyfin::Item>(j); break;
        case 1: decode<jellyfin::Detail>(j); break;
        case 2: decode<jellyfin::Episode>(j); break;
        case 3: decode<jellyfin::Season>(j); break;
        case 4: decode<jellyfin::PlaybackResult>(j); break;
        case 5: decode<jellyfin::Source>(j); break;
        case 6: decode<jellyfin::Session>(j); break;
        case 7: decode<std::vector<jellyfin::Collection>>(j); break;
        case 8: decode<jellyfin::Album>(j); break;
        case 9: decode<jellyfin::Track>(j); break;
        case 10: decode<jellyfin::Channel>(j); break;
        case 11: decode<std::vector<jellyfin::Recommend>>(j); break;
        case 12: decode<jellyfin::PeopleItem>(j); break;
        case 13: decode<jellyfin::SystemInfo>(j); break;
        case 14: decode<jellyfin::PublicSystemInfo>(j); break;
        case 15: decode<jellyfin::UserInfo>(j); break;
        case 16: decode<jellyfin::AuthResult>(j); break;
        case 17: decode<jellyfin::QuickConnect>(j); break;
        case 18: decode<std::vector<jellyfin::Device>>(j); break;
        default: decode<std::vector<jellyfin::ActivityLog>>(j); break;
        }
    } catch (const nlohmann::json::exception&) {
    }
    return 0;
}
