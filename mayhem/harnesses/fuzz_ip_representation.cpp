// Target ip_representation: the public IP-literal / wildcard parser used by allow_ip/deny_ip
// (src/detail/ip_representation.cpp), plus ordering and weight.
#include <httpserver.hpp>

#include <cstdint>
#include <stdexcept>
#include <string>

using httpserver::http::ip_representation;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    std::string s(reinterpret_cast<const char*>(data), size);
    size_t cut = s.find('\n');
    std::string a = s.substr(0, cut);
    std::string b = cut == std::string::npos ? std::string("::1") : s.substr(cut + 1);
    try {
        ip_representation ia(a);
        volatile int w = ia.weight();
        (void)w;
        try {
            ip_representation ib(b);
            volatile bool lt = (ia < ib) || (ib < ia);
            (void)lt;
        } catch (const std::exception&) {
        }
    } catch (const std::exception&) {
    }
    return 0;
}
