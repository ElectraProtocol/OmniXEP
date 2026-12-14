#!/bin/bash
set -euo pipefail

fail() { printf '%s\n' "$*" >&2; exit 1; }

[[ "$(uname -s)" == Darwin ]] || fail "This script requires macOS and Xcode."
arch=${1:-}
repo_dir=$(cd "$(dirname "$0")/.." && pwd)
output_dir="$repo_dir/build/macos-$arch"

case "$arch" in
    x86_64)
        target_cpu=x86_64
        default_prefix="$output_dir/static-local-prefix"
        asm_options=()
        ;;
    arm64)
        target_cpu=aarch64
        default_prefix="$output_dir/prefix"
        # This version of CRC32C uses Linux getauxval for ARM feature detection.
        asm_options=(--disable-asm)
        ;;
    *) fail "Use build-macos-x86_64.sh or build-macos-arm64.sh from the repository root." ;;
esac

prefix=${OMNIXEP_MACOS_DEPENDS:-$default_prefix}
[[ -d "$prefix" ]] || fail "Dependency prefix does not exist: $prefix"
prefix=$(cd "$prefix" && pwd)
[[ -f "$prefix/include/db_cxx.h" && -f "$prefix/include/boost/version.hpp" &&
   -f "$prefix/lib/pkgconfig/libevent.pc" && -f "$prefix/lib/pkgconfig/libevent_pthreads.pc" ]] ||
    fail "Expected an installed Boost, Berkeley DB 4.8 and libevent prefix at $prefix."

for library in "$prefix/lib/libboost_system"*.a "$prefix/lib/libboost_filesystem"*.a \
               "$prefix/lib/libboost_thread"*.a "$prefix/lib/libdb_cxx-4.8.a" \
               "$prefix/lib/libevent.a" "$prefix/lib/libevent_pthreads.a"; do
    [[ -f "$library" ]] || fail "Required static library is missing: $library"
    [[ " $(lipo -archs "$library") " == *" $arch "* ]] ||
        fail "$library does not contain a $arch slice."
done

cd "$repo_dir"
needs_bootstrap=false
if [[ ! -x configure || ! -f src/Makefile.in ]]; then
    needs_bootstrap=true
else
    while IFS= read -r -d '' input; do
        if [[ "$input" -nt configure ]]; then
            needs_bootstrap=true
            break
        fi
    done < <(git ls-files -z -- '*configure.ac' '*Makefile.am' '*Makefile*.include' '*.m4' 'autogen.sh')
fi
if [[ "$needs_bootstrap" == true ]]; then
    ./autogen.sh
fi

sdk=$(xcrun --sdk macosx --show-sdk-path)
build_host=$(build-aux/config.guess)
target_host="$target_cpu-apple-${build_host#*-apple-}"
min_macos=${MACOSX_DEPLOYMENT_TARGET:-15.0}
jobs=${OMNIXEP_BUILD_JOBS:-$(sysctl -n hw.logicalcpu 2>/dev/null || printf '4')}
[[ "$jobs" =~ ^[1-9][0-9]*$ ]] || fail "OMNIXEP_BUILD_JOBS must be a positive integer."

build_dir="$output_dir/release-build"
mkdir -p "$build_dir"
cd "$build_dir"
CC="$(xcrun --sdk macosx -f clang) -arch $arch -mmacosx-version-min=$min_macos -isysroot $sdk" \
CXX="$(xcrun --sdk macosx -f clang++) -arch $arch -mmacosx-version-min=$min_macos -isysroot $sdk" \
CPPFLAGS="-I$prefix/include" LDFLAGS="-L$prefix/lib" \
CXXFLAGS='-O2 -Wno-enum-constexpr-conversion -Wno-deprecated-builtins' \
PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" CONFIG_SITE=/dev/null \
    "$repo_dir/configure" --build="$build_host" --host="$target_host" \
        --with-boost="$prefix" --with-boost-libdir="$prefix/lib" \
        --enable-wallet --without-gui --without-miniupnpc --disable-zmq \
        --disable-tests --disable-bench ${asm_options[@]+"${asm_options[@]}"}

make -C src -j"$jobs" omnixepd omnixep-cli
daemon="$build_dir/src/omnixepd"
[[ "$(lipo -archs "$daemon")" == "$arch" ]] || fail "Built daemon has the wrong architecture."
grep -q '^#define ENABLE_WALLET 1$' src/config/xep-config.h ||
    fail "Built daemon is missing wallet support."
linked=$(otool -L "$daemon")
if awk 'NR > 1 && $1 !~ /^\/(usr\/lib|System\/Library)\// { print; found=1 } END { exit !found }' <<< "$linked"; then
    fail "The daemon links to libraries outside macOS."
fi

temporary=$(mktemp "$output_dir/.omnixepdm.XXXXXX")
trap 'rm -f "$temporary"' EXIT
install -m 755 "$daemon" "$temporary"
mv -f "$temporary" "$output_dir/omnixepdm"
printf 'Built %s\n' "$output_dir/omnixepdm"
shasum -a 256 "$output_dir/omnixepdm"
