// Target http_upload: a POST body (multipart/form-data or urlencoded) sent to a server that
// stores uploads on disk (upload_pipeline, sanitize_upload_filename, file_info, post_iterator).
// Byte 0 picks the body encoding and route; the rest is the body. The harness writes only
// fixed, well-formed request headers (with the correct Content-Length) so the fuzzer spends its
// time in the body parsers. Uploads land in a private mkdtemp() dir under $TMPDIR that is
// emptied after every input, so each input starts from the same on-disk state.
#include "conn_driver.hpp"

#include <dirent.h>
#include <cstdlib>
#include <string>

using namespace httpserver;

static std::string g_dir;

static void clean_dir(const std::string& d) {
    DIR* dp = opendir(d.c_str());
    if (!dp) return;
    while (dirent* e = readdir(dp)) {
        std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        unlink((d + "/" + n).c_str());
    }
    closedir(dp);
}

static webserver* make(bool random_names, file_upload_target_T tgt) {
    auto* w = new webserver(create_webserver(0)
                                .start_method(http::http_utils::EXTERNAL_SELECT)
                                .listen_socket(false)
                                .file_upload_target(tgt)
                                .file_upload_dir(g_dir)
                                .generate_random_filename_on_upload(random_names)
                                .put_processed_data_to_content(true)
                                .content_size_limit(1 << 16)
                                .max_args_count(64));
    w->on_post("/up", fuzz::echo);
    w->on_put("/up", fuzz::echo);
    w->start(false);
    return w;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static webserver* servers[2];
    if (!servers[0]) {
        const char* t = getenv("TMPDIR");
        std::string tmpl = std::string(t && *t ? t : "/tmp") + "/lhs_upload_XXXXXX";
        if (!mkdtemp(tmpl.data())) abort();
        g_dir = tmpl;
        servers[0] = make(true, FILE_UPLOAD_MEMORY_AND_DISK);
        servers[1] = make(false, FILE_UPLOAD_DISK_ONLY);
    }
    if (size < 1) return -1;
    uint8_t sel = data[0];
    data++; size--;
    static const char* ctypes[] = {
        "multipart/form-data; boundary=BOUNDARY",
        "application/x-www-form-urlencoded",
        "multipart/form-data; boundary=\"a b\"",
        "multipart/mixed; boundary=BOUNDARY",
    };
    std::string req = std::string((sel & 4) ? "PUT" : "POST") + " /up HTTP/1.1\r\nHost: h\r\n";
    req += std::string("Content-Type: ") + ctypes[sel & 3] + "\r\n";
    req += "Content-Length: " + std::to_string(size) + "\r\n\r\n";
    req.append(reinterpret_cast<const char*>(data), size);
    fuzz::drive_connection(servers[(sel >> 3) & 1], reinterpret_cast<const uint8_t*>(req.data()),
                           req.size());
    clean_dir(g_dir);
    return 0;
}
