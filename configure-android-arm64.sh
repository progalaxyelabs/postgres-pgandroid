#!/bin/bash
# Configure PostgreSQL for Android arm64 cross-compilation
#
# Prerequisites:
#   - Android NDK r27c at /hdd1/android-dev/sdk/ndk/27.2.12479018/
#   - OpenSSL cross-compiled for arm64 at pgandroid deps/openssl-android-arm64/
#
# Usage:
#   ./configure-android-arm64.sh
#   make -j$(nproc)

set -euo pipefail

NDK=/hdd1/android-dev/sdk/ndk/27.2.12479018
TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64
OPENSSL_DIR=/ssd2/projects/progalaxy-elabs/divisions/opensource/pgandroid/deps/openssl-android-arm64
PREFIX="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/build-android-arm64"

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
