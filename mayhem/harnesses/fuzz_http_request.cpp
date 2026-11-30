// Target http_request: raw HTTP/1.x request bytes on one connection to a default webserver
// (routing, path params, prefix routes, args/headers/cookies/basic-auth parsing, urlencoded and
// multipart POST in memory, error pages, response materialization).
#include "conn_driver.hpp"

using namespace httpserver;

static webserver* server() {
    static webserver* ws = [] {
        auto* w = new webserver(create_webserver(0)
                                    .start_method(http::http_utils::EXTERNAL_SELECT)
                                    .listen_socket(false)
                                    .basic_auth()
                                    .content_size_limit(1 << 16)
                                    .max_args_count(64));
        method_set ms;
        ms.set(http_method::get).set(http_method::post).set(http_method::put)
          .set(http_method::del).set(http_method::patch);
        w->route(ms, "/x", fuzz::echo);
        w->on_get("/u/{id}", fuzz::echo);
        w->on_post("/u/{id}/{sub}", fuzz::echo);
        w->on_put("/files/*", fuzz::echo);
        w->on_get("/empty", [](const http_request&) { return http_response::empty(); });
        w->on_get("/throw", [](const http_request&) -> http_response { throw std::runtime_error("x"); });
        w->start(false);  // returns false on success in EXTERNAL_SELECT mode; throws on failure
        return w;
    }();
    return ws;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    fuzz::drive_connection(server(), data, size);
    return 0;
}
