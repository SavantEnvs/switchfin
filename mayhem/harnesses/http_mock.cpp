// Mock HTTP transport: implements the HTTP class declared in app/include/api/http.hpp
// without sockets. Every request answers with http_mock::body / http_mock::status.
#include "http_mock.hpp"
#include <api/http.hpp>
#include <ostream>

namespace http_mock {
std::string body;
int status = 200;
}  // namespace http_mock

const std::string HTTP::USER_AGENT = "switchfin-fuzz";

HTTP::HTTP() {}
HTTP::~HTTP() {}

void HTTP::set_user_agent(const std::string&) {}
void HTTP::set_basic_auth(const std::string&, const std::string&) {}
void HTTP::add_header(const std::string&) {}
void HTTP::set_option(const Header&) {}
void HTTP::set_option(const Timeout&) {}

void HTTP::_get(const std::string&, std::ostream* out) {
    this->lastCode = http_mock::status;
    out->write(http_mock::body.data(), (std::streamsize)http_mock::body.size());
}

int HTTP::propfind(const std::string&, std::ostream* out) {
    this->lastCode = http_mock::status;
    out->write(http_mock::body.data(), (std::streamsize)http_mock::body.size());
    return http_mock::status;
}
