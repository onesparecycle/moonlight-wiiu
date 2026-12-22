// SPDX-License-Identifier: GPL-3.0-or-later
#include "storage.h"
#include <errno.h>
#include <stddef.h>
#include <sys/types.h>
#include <sys/stat.h>

enum kind { MISSING, DIRECTORY, REGULAR, INVALID };

static enum kind inspect(const char *path, off_t *size) {
    struct stat s;
    // The target SD filesystem has no symbolic links. Reject links on hosts.
#if defined(__WUT__) || defined(__WIIU__)
    int rc = stat(path, &s);
#else
    int rc = lstat(path, &s);
#endif
    if (rc) return errno == ENOENT ? MISSING : INVALID;
    if (S_ISDIR(s.st_mode)) return DIRECTORY;
    if (!S_ISREG(s.st_mode)) return INVALID;
    if (size) *size = s.st_size;
    return REGULAR;
}

static bool ensure_directory(const char *path) {
    enum kind type = inspect(path, NULL);
    return type == DIRECTORY || (type == MISSING && !mkdir(path, 0700));
}

#ifdef WARPU_LEGACY_PATH
#include <ctype.h>
#include <fcntl.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define LEGACY_CONFIG WARPU_LEGACY_PATH "/moonlight-ng.conf"
#define LEGACY_KEYS WARPU_LEGACY_PATH "/keys"
#define STAGE WARPU_PATH "/keys.import"
#define DONE WARPU_PATH "/migration-v1.done"
#define LEGACY_WAKE WARPU_LEGACY_PATH "/runtime/wake-hosts.bin"
#define WAKE WARPU_PATH "/runtime/wake-hosts.bin"

enum format { TEXT_FILE, HEX_ID, WAKE_DB };

// Only write new files. On interruption, a stale staging file is left for
// manual review. Never trust or overwrite an earlier import's partial output.
static bool copy_to_stage(const char *from, const char *to, off_t limit, enum format format) {
    off_t size;
    if (inspect(from, &size) != REGULAR || size <= 0 || size > limit) return false;
    if (format != TEXT_FILE && size != limit) return false;
    FILE *src = fopen(from, "rb");
    if (!src) return false;
    int dst = open(to, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (dst < 0) { fclose(src); return false; }
    unsigned char buf[1024];
    bool ok = true;
    for (off_t pos = 0; ok && pos < size; ) {
        size_t n = size - pos > (off_t)sizeof buf ? sizeof buf : (size_t)(size - pos);
        ok = fread(buf, 1, n, src) == n;
        if (ok && format == WAKE_DB && !pos) ok = !memcmp(buf, "WOL1", 4);
        if (ok && format == HEX_ID)
            for (size_t i = 0; i < n; i++) if (!isxdigit(buf[i])) ok = false;
        if (ok && format == TEXT_FILE) ok = !memchr(buf, 0, n);
        if (ok) ok = write(dst, buf, n) == (ssize_t)n;
        pos += n;
    }
    if (fgetc(src) != EOF || ferror(src)) ok = false;
    if (fclose(src)) ok = false;
    if (close(dst)) ok = false;
    if (!ok) remove(to);
    return ok;
}

static bool publish(const char *from, const char *tmp, const char *dest, off_t limit, enum format type) {
    if (!copy_to_stage(from, tmp, limit, type)) return false;
    if (inspect(dest, NULL) == MISSING && !rename(tmp, dest)) return true;
    remove(tmp);
    return false;
}

static bool matching_identity(void) {
    mbedtls_x509_crt cert;
    mbedtls_pk_context key;
    mbedtls_x509_crt_init(&cert);
    mbedtls_pk_init(&key);
    bool ok = !mbedtls_x509_crt_parse_file(&cert, STAGE "/client.pem") && !cert.next &&
              !mbedtls_pk_parse_keyfile(&key, STAGE "/key.pem", NULL) &&
              !mbedtls_pk_check_pair(&cert.pk, &key);
    mbedtls_pk_free(&key);
    mbedtls_x509_crt_free(&cert);
    return ok;
}

static bool import_identity(void) {
    // An existing directory is owned by WarpU, even if it is incomplete.
    // Never combine its contents with files from another installation.
    enum kind dest = inspect(WARPU_KEYS, NULL);
    if (dest != MISSING) return dest == DIRECTORY;
    enum kind old = inspect(LEGACY_KEYS, NULL);
    if (old == MISSING) return true;
    if (old != DIRECTORY) return false;
    if (inspect(LEGACY_KEYS "/client.pem", NULL) == MISSING &&
        inspect(LEGACY_KEYS "/key.pem", NULL) == MISSING &&
        inspect(LEGACY_KEYS "/uniqueid.dat", NULL) == MISSING) return true;

    // Publish the three validated credentials together or none of them.
    if (mkdir(STAGE, 0700)) return false;
    bool id = copy_to_stage(LEGACY_KEYS "/uniqueid.dat", STAGE "/uniqueid.dat", 16, HEX_ID);
    bool cert = id && copy_to_stage(LEGACY_KEYS "/client.pem", STAGE "/client.pem", 4095, TEXT_FILE);
    bool key = cert && copy_to_stage(LEGACY_KEYS "/key.pem", STAGE "/key.pem", 8192, TEXT_FILE);
    if (key && matching_identity() && inspect(WARPU_KEYS, NULL) == MISSING &&
        !rename(STAGE, WARPU_KEYS)) return true;
    if (key) remove(STAGE "/key.pem");
    if (cert) remove(STAGE "/client.pem");
    if (id) remove(STAGE "/uniqueid.dat");
    rmdir(STAGE);
    return false;
}

static bool import_config(void) {
    if (inspect(WARPU_CONFIG, NULL) != MISSING ||
        inspect(WARPU_CONFIG ".bak", NULL) != MISSING) return true;
    if (inspect(LEGACY_CONFIG, NULL) != MISSING)
        return publish(LEGACY_CONFIG, WARPU_CONFIG ".import", WARPU_CONFIG, 131072, TEXT_FILE);
    // Keep recovery semantics (including disabling autostream) for backups.
    if (inspect(LEGACY_CONFIG ".bak", NULL) == MISSING) return true;
    return publish(LEGACY_CONFIG ".bak", WARPU_CONFIG ".import", WARPU_CONFIG ".bak", 131072, TEXT_FILE);
}

static void import_wake(void) {
    if (inspect(WARPU_LEGACY_PATH "/runtime", NULL) != DIRECTORY ||
        inspect(LEGACY_WAKE, NULL) != REGULAR ||
        !ensure_directory(WARPU_PATH "/runtime") || inspect(WAKE, NULL) != MISSING) return;
    // WOL1 has 16 fixed-width records. wake.c also checks each address and MAC
    // before use. This optional cache must never prevent startup.
    publish(LEGACY_WAKE, WAKE ".import", WAKE, 4 + 16 * (256 + 6), WAKE_DB);
}
#endif

bool storage_prepare(void) {
    if (!ensure_directory(WARPU_PATH)) return false;
#ifdef WARPU_LEGACY_PATH
    if (inspect(DONE, NULL) == REGULAR) return true;
    enum kind legacy = inspect(WARPU_LEGACY_PATH, NULL);
    if (legacy == MISSING) return true;
    if (legacy != DIRECTORY || !import_identity() || !import_config()) return false;
    import_wake();
    // Existing installations can run from a read-only card. If the marker
    // cannot be saved, a later launch repeats only the missing-file checks.
    int marker = open(DONE, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (marker >= 0) close(marker);
#endif
    return true;
}
