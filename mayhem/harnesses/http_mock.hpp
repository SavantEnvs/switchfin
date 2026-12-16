// Network mock for the switchfin remote clients: replaces the libcurl transport
// (app/src/api/http.cpp) so a fuzz input becomes the server's response body.
// Only the transport is mocked; the parsers in app/src/client/*.cpp run as is.
#pragma once
#include <string>

namespace http_mock {
// Body and status the next HTTP request returns. Reset by the harness per input.
extern std::string body;
extern int status;
}  // namespace http_mock
