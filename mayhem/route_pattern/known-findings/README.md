# Known finding: out-of-bounds read registering an empty route path

- **Reproducer:** `empty-route-path.bin` (`"\n\n"`: empty pattern) against the harness *before*
  it prefixed patterns with `/`; equivalently any program calling `ws.on_get("", handler)`.
- **Where:** `src/detail/http_endpoint.cpp`, `http_endpoint::normalize_url_complete()`:
  `url_complete[url_complete.size() - 1]` with `url_complete == ""` indexes `(size_t)-1`.
  UBSan: `basic_string.h: runtime error: addition of unsigned offset ... overflowed`
  (stack: `normalize_url_complete` ← `http_endpoint::http_endpoint` ← `webserver::on_methods_`
  ← `webserver::on_get`). The same constructor runs for `register_path`/`register_prefix`/
  `unregister_path`.
- **Impact:** reads one byte before the string buffer. `validate_on_methods_inputs_` documents `""`
  as a valid path for `single_resource` servers, so documented API use hits it.
- **Fix (one line):** `if (!url_complete.empty() && url_complete.back() == '/')` (and guard the
  `url_complete[0]` check the same way).
- Kept out of `testsuite/` so it is not replayed every run; the harness now registers `"/" + pattern`.
