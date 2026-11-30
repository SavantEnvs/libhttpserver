// Target http_utils: the public URL/string helpers applied to request paths and upload names:
// standardize_url, tokenize_url, sanitize_upload_filename, http_unescape, reason_phrase (all installed public headers).
#include <httpserver.hpp>
#define _HTTPSERVER_HPP_INSIDE_
#include <httpserver/http_utils_helpers.hpp>
#undef _HTTPSERVER_HPP_INSIDE_

#include <cstdint>
#include <stdexcept>
#include <string>

using namespace httpserver;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    std::string s(reinterpret_cast<const char*>(data), size);
    try { (void)http::http_utils::standardize_url(s); } catch (const std::exception&) {}
    try { (void)http::http_utils::tokenize_url(s); } catch (const std::exception&) {}
    try { (void)http::http_utils::sanitize_upload_filename(s); } catch (const std::exception&) {}
    try { std::string t = s; (void)http::http_unescape(&t); } catch (const std::exception&) {}
    (void)http::http_utils::reason_phrase(size ? data[0] * 3u : 0u);
    return 0;
}
