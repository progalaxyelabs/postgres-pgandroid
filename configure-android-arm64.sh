#!/bin/bash
# Configure PostgreSQL for Android arm64 cross-compilation
#
# Prerequisites:
#   - ANDROID_NDK_HOME environment variable (or NDK r27c on PATH)
#   - OPENSSL_DIR environment variable pointing to cross-compiled OpenSSL
#     (defaults to ../libpgandroid/deps/openssl-android-arm64 relative to this script)
#
# Usage:
#   ./configure-android-arm64.sh
#   make -j$(nproc)

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to your Android NDK path (e.g. \$ANDROID_SDK/ndk/27.2.12479018)}"
NDK="$ANDROID_NDK_HOME"
TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64
: "${OPENSSL_DIR:=$SCRIPT_DIR/../libpgandroid/deps/openssl-android-arm64}"
PREFIX="$SCRIPT_DIR/build-android-arm64"

./configure \
    --host=aarch64-linux-android34 \
    --prefix="$PREFIX" \
    --without-readline \
    --without-zlib \
    --without-icu \
    --disable-nls \
    --with-openssl \
    CC="$TOOLCHAIN/bin/aarch64-linux-android34-clang" \
    AR="$TOOLCHAIN/bin/llvm-ar" \
    RANLIB="$TOOLCHAIN/bin/llvm-ranlib" \
    STRIP="$TOOLCHAIN/bin/llvm-strip" \
    CFLAGS="-D__ANDROID_PGANDROID__ -Os -fPIC" \
    CPPFLAGS="-D_GNU_SOURCE -I$OPENSSL_DIR/include" \
    LDFLAGS="-L$OPENSSL_DIR/lib" \
    OPENSSL_CFLAGS="-I$OPENSSL_DIR/include" \
    OPENSSL_LIBS="-L$OPENSSL_DIR/lib -lssl -lcrypto" \
    ac_cv_func_backtrace_symbols=no \
    ac_cv_header_execinfo_h=no
