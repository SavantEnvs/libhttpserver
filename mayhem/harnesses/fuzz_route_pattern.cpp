// Target route_pattern: route-pattern registration ({param}, {param|regex}, prefixes, wildcards;
// detail/http_endpoint.cpp, route_table, segment_trie) followed by a lookup of a request path.
// Input: "<pattern>\n<prefix pattern>\n<request bytes>". A fresh, non-listening server is built
// for every input so no route survives into the next one.
//
// The exact-route pattern is registered as "/" + <pattern>, the way applications write routes.
// Registering the EMPTY path ("") is a known upstream bug (out-of-bounds read in
// http_endpoint::normalize_url_complete, see mayhem/route_pattern/known-findings/): it is reached by
// a 2-byte input and halts every run on its first mutations, so the fuzzer would never get past it.
#include "conn_driver.hpp"

#include <stdexcept>
#include <string>

using namespace httpserver;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    std::string s(reinterpret_cast<const char*>(data), size);
    size_t a = s.find('\n');
    if (a == std::string::npos) return -1;
    size_t b = s.find('\n', a + 1);
    if (b == std::string::npos) return -1;
    std::string pat = "/" + s.substr(0, a), pre = s.substr(a + 1, b - a - 1), req = s.substr(b + 1);

    webserver ws(create_webserver(0)
                     .start_method(http::http_utils::EXTERNAL_SELECT)
                     .listen_socket(false)
                     .regex_checking());
    try { ws.on_get(pat, fuzz::echo); } catch (const std::exception&) {}
    try {
        method_set ms;
        ms.set(http_method::post).set(http_method::get);
        ws.route(ms, pre + "/*", fuzz::echo);
    } catch (const std::exception&) {}
    try { ws.on_put("/fixed/{a}/{b|[0-9]+}", fuzz::echo); } catch (const std::exception&) {}
    ws.start(false);
    fuzz::drive_connection(&ws, reinterpret_cast<const uint8_t*>(req.data()), req.size());
    try { ws.unregister_path(pat); } catch (const std::exception&) {}
    ws.stop_and_wait();
    return 0;
}
