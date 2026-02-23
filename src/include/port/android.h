/* src/include/port/android.h
 *
 * Android port header for pgandroid — single-process embedded PostgreSQL.
 * Mirrors the structure of emscripten.h and wasi.h.
 *
 * Included automatically when building with __ANDROID_PGANDROID__ defined
 * (set in the Android NDK build script).
 */

#ifndef I_ANDROID_PGANDROID
#define I_ANDROID_PGANDROID

/*
 * Include the Android-specific common header (analog of wasm_common.h).
 */
#include "port/android_pgandroid.h"

/*
 * Mark that we have detected a boot-completion boundary.
 * The bootstrap sequence logs "build indices" when catalog init finishes.
 */
#define BOOT_END_MARK "build indices"

/* Maximum size of the file descriptor read buffer used in fd.c */
#define FD_BUFFER_MAX 16384

#endif /* I_ANDROID_PGANDROID */
