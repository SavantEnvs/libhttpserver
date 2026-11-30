#!/usr/bin/env bash
# mayhem/build.sh — build libhttpserver (sanitized, for the fuzz harnesses) and a subset of its own
# unit-test suite (normal flags, for mayhem/test.sh).
#
# The library is compiled straight from src/*.cpp + src/detail/*.cpp with the same defines upstream's
# configure produces for this platform (-D_REENTRANT -DHTTPSERVER_COMPILATION -DHAVE_EXPLICIT_BZERO
# -DHAVE_BAUTH -DHAVE_DAUTH; no GnuTLS, no WebSocket), against the pinned static libmicrohttpd in
# /opt/toolchains/deps. Objects go under build/mayhem-* (gitignored by upstream's `build/*`).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS
cd "$SRC"

MHD=/opt/toolchains/deps/libmicrohttpd-1.0.3
DEFS="-std=c++20 -D_REENTRANT -DHAVE_EXPLICIT_BZERO -DHAVE_BAUTH -DHAVE_DAUTH -I$SRC/src -I$MHD/include"
LIBDEFS="$DEFS -DHTTPSERVER_COMPILATION -I$SRC/src/httpserver"
LIBSRCS=$(ls src/*.cpp src/detail/*.cpp)

# build_lib <outdir> <flags...>: compile every library TU into <outdir>/lib.a (parallel, re-runnable).
build_lib() {
  local out="$1"; shift
  local flags="$*"
  mkdir -p "$out/obj"
  rm -f "$out/lib.a"
  printf '%s\n' $LIBSRCS | xargs -P "$MAYHEM_JOBS" -I{} sh -c \
    'o="$1/obj/$(echo "$2" | tr / _).o"; $CXX $3 -c "$2" -o "$o"' _ "$out" {} "$LIBDEFS $flags"
  ar rcs "$out/lib.a" "$out"/obj/*.o
}

# 1) Sanitized library for the fuzzers.
FZ=build/mayhem-fuzz
# Objects are compiled separately from the libFuzzer link, so they need SanCov explicitly
# (-fsanitize=fuzzer-no-link) or the fuzzer gets no coverage feedback.
COV_FLAGS="-fsanitize=fuzzer-no-link"
build_lib "$FZ" -O1 $COV_FLAGS $SANITIZER_FLAGS $DEBUG_FLAGS
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$FZ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FZ/standalone_main.o"

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
for h in http_request http_upload http_auth ip_representation http_utils route_pattern; do
  $CXX $DEFS -O1 $COV_FLAGS $SANITIZER_FLAGS $DEBUG_FLAGS -c "mayhem/harnesses/fuzz_$h.cpp" -o "$FZ/fuzz_$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FZ/fuzz_$h.o" "$FZ/lsan_off.o" \
       "$FZ/lib.a" "$MHD/lib/libmicrohttpd.a" -lpthread -o "/mayhem/fuzz_$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$FZ/fuzz_$h.o" "$FZ/standalone_main.o" "$FZ/lsan_off.o" \
       "$FZ/lib.a" "$MHD/lib/libmicrohttpd.a" -lpthread -o "/mayhem/fuzz_$h-standalone"
done

# 3) Upstream unit tests (test/unit, littletest), with normal flags — no sanitizers.
TS=build/mayhem-test
build_lib "$TS" -O1 $COVERAGE_FLAGS
mkdir -p "$TS/bin"
while read -r t; do
  [ -n "$t" ] || continue
  $CXX $LIBDEFS -I"$SRC/test" -O1 $COVERAGE_FLAGS "test/unit/${t}_test.cpp" "$TS/lib.a" \
       "$MHD/lib/libmicrohttpd.a" -lpthread -o "$TS/bin/$t" &
  while [ "$(jobs -r | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
done < mayhem/unit_tests.txt
wait
for t in $(cat mayhem/unit_tests.txt); do [ -x "$TS/bin/$t" ] || { echo "missing test $t" >&2; exit 1; }; done
echo "build.sh: done"
