/* src/include/port/android_pgandroid.h
 *
 * Android-specific compatibility header for pgandroid (v2).
 * This is the Android equivalent of wasm_common.h from PGlite.
 *
 * Included by android.h which is included when __ANDROID_PGANDROID__ is
 * defined in the build.  Do NOT include directly; include android.h instead.
 *
 * Key responsibilities (v2 — direct call approach):
 *  - WAIT_USE_POLL (poll-based I/O waiting, no epoll between processes)
 *  - Startup option array (ANDROID_PGOPTS)
 *  - Malloc-based SysV shared memory stubs (when PG_SHMEM is defined)
 *  - locale -a interception stub (when PG_FD is defined)
 *  - Android logcat routing for PostgreSQL log output
 *  - JNI I/O buffer declarations (filled in by pgandroid_io.c)
 *
 * v2 changes from v1:
 *  - NO proc_exit -> pg_proc_exit rename.  Instead, #ifdef guards at
 *    call sites in bootstrap.c and postgres.c prevent proc_exit() from
 *    being called, allowing BootstrapModeMain and PostgresSingleUserMain
 *    to return normally.
 *  - NO pg_attribute_noreturn() suppression.  proc_exit retains its
 *    pg_noreturn attribute; we simply don't call it on Android paths.
 */

#pragma once

#include <stdio.h>   /* FILE */
#include <stdlib.h>  /* malloc, free, abort */
#include <string.h>  /* strlen, strcat */
#include <unistd.h>  /* access, F_OK */

/* -----------------------------------------------------------------------
 * Build mode: poll-based waiting (no eventfd / epoll across processes)
 * ----------------------------------------------------------------------- */
#define WAIT_USE_POLL 1

/* Linux kernel bug workaround — keep consistent with wasm_common.h */
#define HAVE_LINUX_EIDRM_BUG

/*
 * Default WAL sync method: fdatasync avoids O_DIRECT issues on ext4
 * data=journal filesystems.
 */
#define PLATFORM_DEFAULT_WAL_SYNC_METHOD  WAL_SYNC_METHOD_FDATASYNC

/* -----------------------------------------------------------------------
 * Default username for --single mode (pgandroid runs as standalone backend)
 * ----------------------------------------------------------------------- */
#if !defined(ANDROID_USERNAME)
#define ANDROID_USERNAME "postgres"
#endif

/* -----------------------------------------------------------------------
 * Default PostgreSQL startup options for embedded Android use.
 * Passed as argv[] to PostgresSingleUserMain() / BootstrapModeMain().
 *
 * Notable choices:
 *   log_checkpoints=false   — reduce logcat noise
 *   exit_on_error=true      — hard errors abort the query, not the process
 *   ignore_invalid_pages=on — tolerate minor WAL corruption on first boot
 *   fsync=on                — default on; app can override
 * ----------------------------------------------------------------------- */
#define ANDROID_PGOPTS \
    "-c", "log_checkpoints=false", \
    "-c", "search_path=pg_catalog", \
    "-c", "exit_on_error=true", \
    "-c", "ignore_invalid_pages=on", \
    "-c", "temp_buffers=8MB", \
    "-c", "work_mem=4MB", \
    "-c", "fsync=on", \
    "-c", "synchronous_commit=on", \
    "-c", "wal_buffers=4MB", \
    "-c", "min_wal_size=80MB", \
    "-c", "shared_buffers=128MB"

/* -----------------------------------------------------------------------
 * Combined link unit: encoding helpers.
 * When frontend and backend are compiled into the same shared library,
 * the encoding lookup functions conflict. Rename them to private versions.
 * ----------------------------------------------------------------------- */

/* Exported from src/common/encnames.c or backend/utils/mb/mbutils.c */
extern int         pg_char_to_encoding_private(const char *name);
extern const char *pg_encoding_to_char_private(int encoding);
extern int         pg_valid_server_encoding_id_private(int encoding);

#if defined(pg_char_to_encoding)
#undef pg_char_to_encoding
#endif
#define pg_char_to_encoding(enc)            pg_char_to_encoding_private(enc)

#if defined(pg_encoding_to_char)
#undef pg_encoding_to_char
#endif
#define pg_encoding_to_char(enc)            pg_encoding_to_char_private(enc)

#if defined(pg_valid_server_encoding_id)
#undef pg_valid_server_encoding_id
#endif
#define pg_valid_server_encoding_id(enc)    pg_valid_server_encoding_id_private(enc)

/* fe_utils/string_utils.c exports this; avoid duplicate symbol */
#include <stdbool.h>
extern bool fe_utils_quote_all_identifiers;

/* -----------------------------------------------------------------------
 * JNI I/O buffer interface.
 *
 * In pgandroid, pqcomm.c does not use real sockets. Instead:
 *  - pgandroid_io_read() is called by pq_recvbuf() to fill the receive buffer
 *  - pgandroid_io_write() is called by internal_flush_buffer() to collect output
 *
 * These are declared here so that pqcomm.c can reference them.
 * Definitions are in pgandroid_io.c (part of the pgandroid entry-point layer).
 * ----------------------------------------------------------------------- */
extern int   pgandroid_io_read(char *dest, int maxlen);
extern void  pgandroid_io_write(const char *data, int len);
extern void  pgandroid_io_put_input(const char *data, int len);
extern char *pgandroid_io_get_output(int *out_len);
extern void  pgandroid_io_reset(void);
extern void  pgandroid_io_init(void);
extern void  pgandroid_io_close(void);
extern void  pgandroid_io_wait_result(void);

/* -----------------------------------------------------------------------
 * Android logcat integration.
 * Route PostgreSQL elog/ereport output to the Android system log.
 * The actual __android_log_print call is in pgandroid_main.c to avoid
 * pulling <android/log.h> into every PostgreSQL translation unit.
 * ----------------------------------------------------------------------- */
extern void pgandroid_log(int elevel, const char *message);

/* -----------------------------------------------------------------------
 * OpenPipeStream interception (when building fd.c: PG_FD defined).
 *
 * initdb calls popen("locale -a") to discover available locales.
 * On Android there is no locale binary. We intercept OpenPipeStream
 * and return a fake locale file containing "C", "C.UTF-8", and "POSIX".
 *
 * This section is compiled only when fd.c defines PG_FD before including
 * this header, so it does not pollute other translation units.
 * ----------------------------------------------------------------------- */
#if defined(PG_FD)

FILE *android_OpenPipeStream(const char *command, const char *mode);

FILE *
android_OpenPipeStream(const char *command, const char *mode)
{
    FILE       *result = NULL;
    const char *datadir = getenv("PGDATA");
    const char *suffix  = "/android_locale";
    char       *localefile;

    if (!datadir)
        datadir = "/data/data/com.example.pgandroid/files/pgdata";

    localefile = malloc(strlen(datadir) + strlen(suffix) + 1);
    if (!localefile)
        return NULL;

    strcpy(localefile, datadir);
    strcat(localefile, suffix);

    if (access(localefile, F_OK) != 0)
    {
        /* Create the fake locale list on first call */
        FILE *fakeloc = fopen(localefile, "w");
        if (fakeloc)
        {
            const char *encoding = getenv("PGCLIENTENCODING");
            if (!encoding)
                encoding = "UTF-8";
            fprintf(fakeloc, "C\nC.%s\nPOSIX\n%s\n", encoding, encoding);
            fclose(fakeloc);
        }
    }

    result = fopen(localefile, "r");
    free(localefile);
    return result;
}

#else  /* !PG_FD — used from other translation units */

extern FILE *android_OpenPipeStream(const char *command, const char *mode);

/* Override OpenPipeStream in all non-fd.c TUs (object-like macro so it
 * works for both declarations and call sites) */
#define OpenPipeStream  android_OpenPipeStream

#endif /* PG_FD */


/* -----------------------------------------------------------------------
 * Malloc-based SysV shared memory stubs (when building sysv_shmem.c).
 *
 * Compiled only when sysv_shmem.c defines PG_SHMEM before inclusion.
 * In single-process embedded mode, shared memory can be a plain heap
 * allocation — there are no other processes to attach to the segment.
 * ----------------------------------------------------------------------- */
#if defined(PG_SHMEM)

#include <sys/shm.h>
#include <sys/stat.h>

static volatile void  *FAKE_SHM = NULL;
static volatile key_t  FAKE_KEY = 0;

/*
 * shmget: allocate the fake shared memory block on first call.
 * Returns fake key 666 on success, -1 on failure.
 */
int
shmget(key_t key, size_t size, int shmflg)
{
    if (!FAKE_KEY)
    {
        FAKE_SHM = malloc(size);
        if (!FAKE_SHM)
            return -1;
        FAKE_KEY = 666;
        return (int) FAKE_KEY;
    }
    /* Already allocated; return existing key */
    return (int) FAKE_KEY;
}

/*
 * shmat: return pointer to the fake shared memory block.
 */
void *
shmat(int shmid, const void *shmaddr, int shmflg)
{
    if (shmid == 666)
        return (void *) FAKE_SHM;
    abort(); /* Should never happen in single-process mode */
    return NULL;
}

/* shmdt: no-op — memory is managed by malloc/free lifecycle */
int
shmdt(const void *shmaddr)
{
    return 0;
}

/* shmctl: no-op for IPC_RMID and IPC_STAT in single-process mode */
int
shmctl(int shmid, int cmd, struct shmid_ds *buf)
{
    return 0;
}

#endif /* PG_SHMEM */


/* -----------------------------------------------------------------------
 * Attribute macros.
 * PGANDROID_EXPORT marks JNI-exported functions (visible outside the .so).
 * ----------------------------------------------------------------------- */
#ifndef PGANDROID_EXPORT
#  define PGANDROID_EXPORT __attribute__((visibility("default")))
#endif
