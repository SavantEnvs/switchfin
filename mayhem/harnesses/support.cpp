// Link-time pieces the remote clients reference but the fuzzed paths never run:
// - remote::AVIO is the ffmpeg-avio backend remote::create() falls back to for unknown
//   schemes; the harnesses only use webdav:// and http:// URLs, so it is never constructed.
// - base64::encode lives in app/src/utils/misc.cpp, which needs the whole borealis UI;
//   it only runs when a user/password is configured, which the harnesses never set.
#include <client/avio.hpp>
#include <utils/misc.hpp>
#include <cstdlib>

namespace remote {
AVIO::AVIO(const std::string&) { abort(); }
std::vector<DirEntry> AVIO::list(const std::string&) { abort(); }
}  // namespace remote

namespace base64 {
std::string encode(const std::string&) { abort(); }
}  // namespace base64
