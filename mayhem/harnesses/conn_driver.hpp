// Shared driver: feed one fuzz input as the raw bytes of a single client connection to a real
// httpserver::webserver running in EXTERNAL_SELECT mode with no listen socket. The connection is a
// socketpair handed to the server with webserver::add_connection(); the server is pumped with
// webserver::run(). Single-threaded, no network, no timers.
#pragma once
#include <httpserver.hpp>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>

namespace fuzz {

inline void drive_connection(httpserver::webserver* ws, const uint8_t* data, size_t size) {
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) return;
    fcntl(sv[0], F_SETFL, fcntl(sv[0], F_GETFL) | O_NONBLOCK);
    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(40000);
    peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!ws->add_connection(sv[1], reinterpret_cast<sockaddr*>(&peer), sizeof(peer))) {
        close(sv[0]);
        return;  // MHD closes sv[1] on failure
    }
    size_t off = 0;
    bool shut = false;
    char buf[16384];
    for (int i = 0; i < 256; i++) {
        if (off < size) {
            ssize_t n = send(sv[0], data + off, size - off, MSG_NOSIGNAL);
            if (n > 0) off += static_cast<size_t>(n);
            else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) off = size;
        }
        if (off >= size && !shut) {
            shutdown(sv[0], SHUT_WR);
            shut = true;
        }
        ws->run();
        bool eof = false;
        for (;;) {
            ssize_t r = recv(sv[0], buf, sizeof(buf), 0);
            if (r > 0) continue;
            if (r == 0) eof = true;
            break;
        }
        if (eof) break;
    }
    close(sv[0]);
    for (int i = 0; i < 4; i++) ws->run();
}

// Handler shared by the HTTP targets: touches every request accessor an application would.
inline httpserver::http_response echo(const httpserver::http_request& req) {
    std::ostringstream os;
    os << req;
    os << req.get_path() << '|' << req.get_method() << '|' << req.get_version() << '|';
    os << req.get_querystring() << '|' << req.get_content().size() << '|';
    os << req.get_header("Host") << req.get_header("Content-Type") << req.get_cookie("sid");
    os << req.get_arg_flat("a") << req.get_arg("b").get_flat_value();
    for (const auto& c : req.get_cookies_parsed()) os << c.name() << '=' << c.value();
    for (const auto& p : req.get_path_pieces()) os << '/' << p;
    os << req.get_path_piece(1) << req.get_user() << req.get_pass();
    os << req.get_requestor() << req.get_requestor_port();
    for (const auto& [field, files] : req.get_files()) {
        os << field;
        for (const auto& [name, fi] : files)
            os << name << fi.get_file_size() << fi.get_content_type() << fi.get_transfer_encoding();
    }
    return httpserver::http_response::string(os.str()).with_header("X-Echo", "1");
}

}  // namespace fuzz
