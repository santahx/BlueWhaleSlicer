#!/usr/bin/env bash
# Baut BlueWhaleSlicer im Container. Nur Geaendertes wird neu uebersetzt:
#   ninja mit festem Bauordner + ccache + vorkompilierte Header + mold als schneller Linker.
# Aufruf:  bws.sh image | deps | tbb | configure | build [ziel ...] | test [ctest-args] | paket | run <befehl ...>
# BWS_CACHE (Bauordner), BWS_JOBS (Kerne) koennen gesetzt werden.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CACHE="${BWS_CACHE:-$HOME/.cache/bluewhale-build}"; JOBS="${BWS_JOBS:-$(nproc)}"; IMG="${BWS_IMAGE:-bluewhale-build:24.04}"; APP=app-clang
mkdir -p "$CACHE"/{deps,dl,app,ccache}
ENVS=(-e HOME=/tmp -e APP="$APP" -e CCACHE_DIR=/cache/ccache -e CCACHE_MAXSIZE=8G -e CCACHE_BASEDIR=/src -e CCACHE_DEPEND=1
      -e CCACHE_SLOPPINESS="pch_defines,time_macros,include_file_mtime,include_file_ctime" -e CMAKE_BUILD_PARALLEL_LEVEL="$JOBS")
NET=(--network host)
if [[ -n "${HTTPS_PROXY:-}" ]]; then ENVS+=(-e HTTPS_PROXY -e https_proxy="$HTTPS_PROXY" -e NO_PROXY -e no_proxy="${NO_PROXY:-}"); fi
if [[ -n "${SSL_CERT_FILE:-}" && -f "${SSL_CERT_FILE:-}" ]]; then
  ENVS+=(-v "$(readlink -f "$SSL_CERT_FILE")":/etc/ssl/certs/ca-certificates.crt:ro -e SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt -e CURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt -e GIT_SSL_CAINFO=/etc/ssl/certs/ca-certificates.crt)
fi
inc() { docker run --rm --init "${NET[@]}" "${ENVS[@]}" -v "$REPO":/src -v "$CACHE":/cache -w /src "$IMG" "$@"; }
# clang statt gcc: gemessen an vier typischen Dateien 18 bis 43 % schneller, auch weil die Vorlagen schon im
# vorkompilierten Header ausgewertet werden. Ohne Zeitstempel im Header trifft ccache auch nach einem Zweigwechsel.
ARGS=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 "-DCMAKE_CXX_FLAGS=-Xclang -fno-pch-timestamp"
      -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
      -DCMAKE_EXE_LINKER_FLAGS=-fuse-ld=mold -DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=mold)
case "${1:-}" in
  image) docker build "${NET[@]}" -t "$IMG" -f "$REPO/bluewhale/docker/Dockerfile" "$REPO" ;;
  # GIT_DIR: der Bauordner liegt ausserhalb des Repositorys, sonst suchen die Patches am falschen Ort
  deps) inc bash -c "GIT_DIR=/kein-git cmake -S deps -B /cache/deps -G Ninja -DCMAKE_BUILD_TYPE=Release -DDEP_DOWNLOAD_DIR=/cache/dl && cmake --build /cache/deps -j${BWS_DEPS_PARALLEL:-2}" ;;
  # TBB baut sich mit gcc-LTO; das kann nur gcc linken und es kostet bei jedem Linken Zeit. Hier einmal ohne.
  tbb) inc bash -ec 'rm -rf /tmp/t; mkdir /tmp/t; cd /tmp/t; python3 -I -m zipfile -e /cache/dl/TBB/*.zip .; cd oneTBB-*
         sed -i "s/-flto[a-z=-]*//g" cmake/compilers/GNU.cmake
         cmake -S . -B b -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DTBB_TEST=OFF -DTBB_STRICT=OFF -DTBB_DISABLE_HWLOC_AUTOMATIC_SEARCH=ON \
           -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_DEBUG_POSTFIX=_debug -DCMAKE_INSTALL_PREFIX=/cache/deps/OrcaSlicer_dep/usr/local
         cmake --build b; cmake --install b' ;;
  configure) inc cmake -S . -B /cache/$APP "${ARGS[@]}" -DCMAKE_PREFIX_PATH=/cache/deps/OrcaSlicer_dep/usr/local -DSLIC3R_STATIC=1 -DSLIC3R_GTK=3 -DSLIC3R_PCH=ON -DBUILD_TESTS=ON ;;
  build) shift; t=(); for x in "$@"; do t+=(--target "$x"); done; inc cmake --build /cache/$APP -j"$JOBS" "${t[@]}" -- -k "${BWS_KEEP_GOING:-1}" ;;
  test) shift; inc ctest --test-dir /cache/$APP/tests --output-on-failure -j"$JOBS" "$@" ;;
  # Orcas Paketskript erwartet resources/ und scripts/ neben dem Bauordner
  paket)
         # shellcheck disable=SC2016 # $APP gilt erst im Container
         inc bash -ec 'cmake --build /cache/$APP --target OrcaSlicer; rm -rf /cache/resources /cache/scripts
         cp -al /cache/$APP/bluewhale-resources /cache/resources; cp -r scripts /cache/scripts
         cd /cache/$APP; ./src/build_linux_image.sh -i; ls -lh /cache/$APP/*.AppImage' ;;
  run) shift; inc "$@" ;;
  *) sed -n 2,6p "$0"; exit 2 ;;
esac
