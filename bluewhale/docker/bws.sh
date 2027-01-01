#!/usr/bin/env bash
# Baut BlueWhaleSlicer im Container. Nur Geaendertes wird neu uebersetzt:
#   ninja mit festem Bauordner + ccache + vorkompilierte Header + mold als schneller Linker.
# Aufruf:  bws.sh image | deps | configure | build [ziel ...] | test [ctest-args] | paket | run <befehl ...>
# BWS_CACHE (Bauordner), BWS_JOBS (Kerne) koennen gesetzt werden.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CACHE="${BWS_CACHE:-$HOME/.cache/bluewhale-build}"; JOBS="${BWS_JOBS:-$(nproc)}"; IMG="${BWS_IMAGE:-bluewhale-build:24.04}"
mkdir -p "$CACHE"/{deps,dl,app,ccache}
ENVS=(-e HOME=/tmp -e CCACHE_DIR=/cache/ccache -e CCACHE_MAXSIZE=8G -e CCACHE_BASEDIR=/src -e CCACHE_DEPEND=1
      -e CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime -e CMAKE_BUILD_PARALLEL_LEVEL="$JOBS")
NET=(--network host)
if [[ -n "${HTTPS_PROXY:-}" ]]; then ENVS+=(-e HTTPS_PROXY -e https_proxy="$HTTPS_PROXY" -e NO_PROXY -e no_proxy="${NO_PROXY:-}"); fi
if [[ -n "${SSL_CERT_FILE:-}" && -f "${SSL_CERT_FILE:-}" ]]; then
  ENVS+=(-v "$(readlink -f "$SSL_CERT_FILE")":/etc/ssl/certs/ca-certificates.crt:ro -e SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt -e CURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt -e GIT_SSL_CAINFO=/etc/ssl/certs/ca-certificates.crt)
fi
inc() { docker run --rm --init "${NET[@]}" "${ENVS[@]}" -v "$REPO":/src -v "$CACHE":/cache -w /src "$IMG" "$@"; }
ARGS=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
      -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=mold -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=mold)
case "${1:-}" in
  image) docker build "${NET[@]}" -t "$IMG" -f "$REPO/bluewhale/docker/Dockerfile" "$REPO" ;;
  # GIT_DIR: der Bauordner liegt ausserhalb des Repositorys, sonst suchen die Patches am falschen Ort
  deps) inc bash -c "GIT_DIR=/kein-git cmake -S deps -B /cache/deps -G Ninja -DCMAKE_BUILD_TYPE=Release -DDEP_DOWNLOAD_DIR=/cache/dl && cmake --build /cache/deps -j${BWS_DEPS_PARALLEL:-2}" ;;
  configure) inc cmake -S . -B /cache/app "${ARGS[@]}" -DCMAKE_PREFIX_PATH=/cache/deps/OrcaSlicer_dep/usr/local -DSLIC3R_STATIC=1 -DSLIC3R_GTK=3 -DSLIC3R_PCH=ON -DBUILD_TESTS=ON ;;
  build) shift; t=(); for x in "$@"; do t+=(--target "$x"); done; inc cmake --build /cache/app -j"$JOBS" "${t[@]}" -- -k "${BWS_KEEP_GOING:-1}" ;;
  test) shift; inc ctest --test-dir /cache/app/tests --output-on-failure -j"$JOBS" "$@" ;;
  # Orcas Paketskript erwartet resources/ und scripts/ neben dem Bauordner
  paket) inc bash -ec 'rm -rf /cache/resources /cache/scripts; cp -al /cache/app/bluewhale-resources /cache/resources; cp -r scripts /cache/scripts
         cmake --build /cache/app --target gettext_po_to_mo; cp -r /cache/app/bluewhale-resources/i18n /cache/resources/
         cd /cache/app; ./src/build_linux_image.sh -i; ls -lh /cache/app/*.AppImage' ;;
  run) shift; inc "$@" ;;
  *) sed -n 2,6p "$0"; exit 2 ;;
esac
