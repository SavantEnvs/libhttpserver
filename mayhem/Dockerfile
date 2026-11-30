# syntax=docker/dockerfile:1.7
# Commit image for libhttpserver (C++20 wrapper over GNU libmicrohttpd).
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# libhttpserver needs libmicrohttpd >= 1.0.0 (Debian's is older/shared-only). Build the pinned
# release once, static + uninstrumented, with DWARF 3, into /opt/toolchains/deps (SPEC §6.2 item 19).
USER root
ARG MHD_VER=1.0.3
ARG MHD_SHA256=7816b57aae199cf5c3645e8770e1be5f0a4dfafbcb24b3772173dc4ee634126a
RUN d=/opt/toolchains/deps/libmicrohttpd-${MHD_VER} && mkdir -p "$d/src" /tmp/dep-build \
 && curl -fsSL -o /tmp/dep.tgz https://ftp.gnu.org/gnu/libmicrohttpd/libmicrohttpd-${MHD_VER}.tar.gz \
 && echo "${MHD_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
 && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" && cd /tmp/dep-build \
 && env -u SANITIZER_FLAGS "$d/src/configure" --prefix="$d" --disable-shared --enable-static \
      --disable-doc --disable-examples --disable-curl --disable-https --disable-tools \
      CC=clang CFLAGS="-O2 -g -gdwarf-3" \
 && make -j"$(nproc)" install \
 && cd / && rm -rf /tmp/dep-build /tmp/dep.tgz "$d/share" "$d/lib"/*.la && chmod -R a+rX "$d"

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
