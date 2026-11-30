// Target http_auth: raw request bytes against a server configured with basic + digest auth, an
// auth_handler with auth_skip_paths, regex routes, IP access control, custom error handlers,
// a throwing handler and file/deferred responses.
#include "conn_driver.hpp"

#include <optional>

using namespace httpserver;

static webserver* server() {
    static webserver* ws = [] {
        auto* w = new webserver(
            create_webserver(0)
                .start_method(http::http_utils::EXTERNAL_SELECT)
                .listen_socket(false)
                .basic_auth()
                .digest_auth()
                .digest_auth_random("0123456789abcdef0123456789abcdef")
                .nonce_nc_size(64)
                .regex_checking()
                .ip_access_control()
                .default_policy(http::http_utils::ACCEPT)
                .auth_skip_paths({"/pub/*", "/health"})
                .auth_handler([](const http_request& r) -> std::optional<http_response> {
                    if (r.get_user() == "admin" && r.get_pass() == "secret") return std::nullopt;
                    if (!r.get_digested_user().empty()) return std::nullopt;
                    return http_response::unauthorized("Basic", "realm");
                })
                .not_found_handler([](const http_request& r) {
                    return http_response::string(std::string("nf:") + std::string(r.get_path()))
                        .with_status(404);
                })
                .method_not_allowed_handler([](const http_request&) {
                    return http_response::string("mna").with_status(405);
                }));
        w->deny_ip("10.*.*.*");
        w->allow_ip("127.0.0.1");
        w->on_get("/r/{id|[0-9]+}", fuzz::echo);
        w->on_get("/r/{name|[a-z]+}/{rest}", fuzz::echo);
        w->route(http_method::post, "/pub/form", fuzz::echo);
        w->on_get("/health", [](const http_request&) { return http_response::string("ok"); });
        w->on_get("/digest", [](const http_request& r) {
            if (r.get_digested_user().empty()) {
                digest_challenge c;
                c.realm = "test@example.com";
                return http_response::unauthorized(c);
            }
            auto res = r.check_digest_auth("test@example.com", "pass", 300, 64,
                                           http::http_utils::digest_algorithm::MD5);
            return http_response::string(std::to_string(static_cast<int>(res)));
        });
        w->on_get("/file", [](const http_request&) { return http_response::file("/nonexistent"); });
        w->on_get("/throw", [](const http_request&) -> http_response { throw std::logic_error("t"); });
        w->start(false);
        return w;
    }();
    return ws;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    fuzz::drive_connection(server(), data, size);
    return 0;
}
