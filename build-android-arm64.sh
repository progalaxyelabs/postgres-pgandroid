#!/bin/bash
# Build PostgreSQL 17 for Android arm64 (aarch64)
#
# Prerequisites:
#   - ANDROID_NDK_HOME environment variable (or NDK r27c on PATH)
#   - OPENSSL_DIR environment variable pointing to cross-compiled OpenSSL
#     (defaults to ../libpgandroid/deps/openssl-android-arm64 relative to this script)
#
# Usage:
#   ./build-android-arm64.sh                    # configure + build binary (default)
#   ./build-android-arm64.sh --format=lib       # configure + build libpgandroid.so
#   ./build-android-arm64.sh --format=lib --make  # build .so only (skip configure)
#   ./build-android-arm64.sh --clean            # clean + configure + build

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to your Android NDK path (e.g. \$ANDROID_SDK/ndk/27.2.12479018)}"
NDK="$ANDROID_NDK_HOME"
TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64
CC=$TOOLCHAIN/bin/aarch64-linux-android34-clang
: "${OPENSSL_DIR:=$(pwd)/../libpgandroid/deps/openssl-android-arm64}"

CLEAN=false
SKIP_CONFIGURE=false
FORMAT=binary

for arg in "$@"; do
    case "$arg" in
        --clean)       CLEAN=true ;;
        --make)        SKIP_CONFIGURE=true ;;
        --format=lib)  FORMAT=lib ;;
        --format=binary) FORMAT=binary ;;
        *)             echo "Unknown option: $arg"
                       echo "Usage: $0 [--clean] [--make] [--format=binary|lib]"
                       exit 1 ;;
    esac
done

if $CLEAN; then
    echo "==> Cleaning previous build..."
    make clean 2>/dev/null || true
    rm -f libpgandroid.so
fi

if ! $SKIP_CONFIGURE; then
    echo "==> Configuring for Android arm64..."
    ./configure-android-arm64.sh
fi

echo "==> Compiling with $(nproc) cores..."
make -j"$(nproc)"

if [ "$FORMAT" = "lib" ]; then
    echo ""
    echo "==> Linking libpgandroid.so..."

    # Collect .o files from the same SUBDIRS that src/backend/Makefile uses.
    # Only read top-level subdirectory manifests (they already include children).
    SUBDIRS="access archive backup bootstrap catalog parser commands executor
             foreign lib libpq
             main nodes optimizer partitioning port postmaster
             regex replication rewrite
             statistics storage tcop tsearch utils jit"

    BACKEND_OBJS=""
    for dir in $SUBDIRS; do
        manifest="src/backend/$dir/objfiles.txt"
        if [ -f "$manifest" ]; then
            BACKEND_OBJS="$BACKEND_OBJS $(cat "$manifest")"
        fi
    done

    # Timezone .o files (referenced from backend Makefile as a SUBDIR)
    TZ_OBJS=$(cat src/timezone/objfiles.txt 2>/dev/null || true)

    # Static libraries
    ARCHIVES="src/common/libpgcommon_srv.a src/port/libpgport_srv.a"

    $CC -shared \
        -D__ANDROID_PGANDROID__ -Os -fPIC \
        $BACKEND_OBJS \
        $TZ_OBJS \
        -Wl,--whole-archive $ARCHIVES -Wl,--no-whole-archive \
        -L$OPENSSL_DIR/lib -lssl -lcrypto -lm \
        -o libpgandroid.so

    echo ""
    echo "==> Build complete."
    file libpgandroid.so
    ls -lh libpgandroid.so
else
    echo ""
    echo "==> Build complete."
    file src/backend/postgres
    ls -lh src/backend/postgres
fi
