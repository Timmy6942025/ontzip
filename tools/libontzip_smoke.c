/* C smoke test for libontzip (linked against build/libontzip.dylib and
 * build/libontzip.a by tools/libontzip_smoke.sh).
 *
 * Usage: libontzip_smoke [small.fastq small.ontr small.vcf]
 * Fixture paths default to tests/fixtures/legacy/raw/ relative to the repo root.
 */
#include "libontzip.h"

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

_Static_assert(sizeof(ontzip_buf) == 24, "ontzip_buf must be 24 bytes");
_Static_assert(offsetof(ontzip_buf, status) == 0, "status offset");
_Static_assert(offsetof(ontzip_buf, data) == 8, "data offset");
_Static_assert(offsetof(ontzip_buf, len) == 16, "len offset");
_Static_assert(ONTZIP_ABI_VERSION == 1, "ABI version");
_Static_assert(ONTZIP_OK == 0 && ONTZIP_ERR == 1 && ONTZIP_USAGE == 2, "status codes");

static int g_failures = 0;

static void check(int cond, const char *what) {
    if (cond) {
        printf("ok   %s\n", what);
    } else {
        printf("FAIL %s (last_error='%s')\n", what, ontzip_last_error());
        g_failures++;
    }
}

static unsigned char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char *buf = (unsigned char *)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_len = (size_t)n;
    return buf;
}

static int files_equal(const char *a, const char *b) {
    size_t la = 0, lb = 0;
    unsigned char *ba = read_file(a, &la);
    unsigned char *bb = read_file(b, &lb);
    int eq = ba && bb && la == lb && (la == 0 || memcmp(ba, bb, la) == 0);
    free(ba);
    free(bb);
    return eq;
}

static int copy_file(const char *src, const char *dst) {
    size_t n = 0;
    unsigned char *buf = read_file(src, &n);
    if (!buf) return 0;
    FILE *f = fopen(dst, "wb");
    int ok = f && (n == 0 || fwrite(buf, 1, n, f) == n);
    if (f) fclose(f);
    free(buf);
    return ok;
}

static int contains(const char *haystack, const char *needle) {
    return haystack && strstr(haystack, needle) != NULL;
}

struct roundtrip_args {
    const char *fixture;
    const char *codec;
    const char *workdir;
    int id;
    int failures;
};

static void *thread_worker(void *arg) {
    struct roundtrip_args *a = (struct roundtrip_args *)arg;
    if (ontzip_thread_enter() != 0) {
        a->failures++;
        return NULL;
    }
    char out[512];
    snprintf(out, sizeof(out), "%s/thread-%d.ontz", a->workdir, a->id);
    for (int i = 0; i < 20; i++) {
        int rc = ontzip_encode_file(a->fixture, out, a->codec, 1, NULL, NULL);
        if (rc != 0) {
            fprintf(stderr, "thread %d encode failed rc=%d err=%s\n", a->id, rc, ontzip_last_error());
            a->failures++;
            break;
        }
        rc = ontzip_verify_file(out, NULL);
        if (rc != 0) {
            fprintf(stderr, "thread %d verify failed rc=%d err=%s\n", a->id, rc, ontzip_last_error());
            a->failures++;
            break;
        }
    }
    ontzip_thread_leave();
    return NULL;
}

static void *thread_error_worker(void *arg) {
    int id = *(int *)arg;
    if (ontzip_thread_enter() != 0) return (void *)1;
    const char *bad = id == 0 ? "bad-codec-a" : "bad-codec-b";
    const char *expect = id == 0 ? "unknown codec: bad-codec-a" : "unknown codec: bad-codec-b";
    for (int i = 0; i < 100; i++) {
        int rc = ontzip_encode_file("/nonexistent/fixture.fastq", "/nonexistent/out.ontz",
                                    bad, 1, NULL, NULL);
        if (rc != ONTZIP_USAGE || strcmp(ontzip_last_error(), expect) != 0) {
            fprintf(stderr, "thread %d error mismatch rc=%d err='%s'\n", id, rc, ontzip_last_error());
            ontzip_thread_leave();
            return (void *)1;
        }
    }
    ontzip_thread_leave();
    return NULL;
}

int main(int argc, char **argv) {
    const char *fastq = argc > 1 ? argv[1] : "tests/fixtures/legacy/raw/small.fastq";
    const char *ontr = argc > 2 ? argv[2] : "tests/fixtures/legacy/raw/small.ontr";
    const char *vcf = argc > 3 ? argv[3] : "tests/fixtures/legacy/raw/small.vcf";

    char workdir[] = "/tmp/ontzip-lib-smoke.XXXXXX";
    if (!mkdtemp(workdir)) {
        perror("mkdtemp");
        return 1;
    }
    printf("libontzip version: %s\n", ontzip_version());
    check(strcmp(ontzip_version(), ONTZIP_VERSION_STRING) == 0, "version string matches header");
    check(ontzip_last_error() != NULL && ontzip_last_error()[0] == '\0', "initial last_error is empty");

    struct {
        const char *name;
        const char *path;
        const char *codec;
        int buffer_ok;
    } fixtures[3] = {
        {"fastq", fastq, "fastq", 1},
        {"ontr", ontr, "signal", 1},
        {"vcf", vcf, "vcf", 0},
    };

    for (int fi = 0; fi < 3; fi++) {
        char label[128];
        char enc[512], dec[512], corrupt[512];
        snprintf(enc, sizeof(enc), "%s/%s.ontz", workdir, fixtures[fi].name);
        snprintf(dec, sizeof(dec), "%s/%s.dec", workdir, fixtures[fi].name);
        snprintf(corrupt, sizeof(corrupt), "%s/%s.corrupt.ontz", workdir, fixtures[fi].name);

        snprintf(label, sizeof(label), "%s: encode_file(%s)", fixtures[fi].name, fixtures[fi].codec);
        int rc = ontzip_encode_file(fixtures[fi].path, enc, fixtures[fi].codec, 2, NULL, NULL);
        check(rc == ONTZIP_OK, label);
        check(ontzip_last_error()[0] == '\0', "  last_error cleared on success");

        snprintf(label, sizeof(label), "%s: verify_file ok", fixtures[fi].name);
        rc = ontzip_verify_file(enc, NULL);
        check(rc == ONTZIP_OK, label);

        snprintf(label, sizeof(label), "%s: info_json", fixtures[fi].name);
        ontzip_buf info = ontzip_info_json(enc, NULL);
        check(info.status == ONTZIP_OK && info.data != NULL && info.len > 0 &&
                  strlen((char *)info.data) == info.len &&
                  contains((char *)info.data, "\"schema\":\"ontzip.info.v1\"") &&
                  contains((char *)info.data, "\"blocks\""),
              label);
        ontzip_free(info.data);

        snprintf(label, sizeof(label), "%s: decode_file byte-exact", fixtures[fi].name);
        rc = ontzip_decode_file(enc, dec, 2, NULL);
        check(rc == ONTZIP_OK && files_equal(fixtures[fi].path, dec), label);

        snprintf(label, sizeof(label), "%s: verify_file corrupt fails", fixtures[fi].name);
        int copied = copy_file(enc, corrupt);
        if (copied) {
            FILE *f = fopen(corrupt, "r+b");
            if (f) {
                size_t sz = 0;
                unsigned char *all = read_file(enc, &sz);
                if (all && sz > 80) {
                    long off = (long)(sz / 2);
                    unsigned char b = all[sz / 2] ^ 0x5a;
                    fseek(f, off, SEEK_SET);
                    fwrite(&b, 1, 1, f);
                }
                free(all);
                fclose(f);
            }
        }
        rc = ontzip_verify_file(corrupt, NULL);
        check(copied && rc == ONTZIP_ERR && ontzip_last_error()[0] != '\0', label);

        if (fixtures[fi].buffer_ok) {
            size_t raw_len = 0;
            unsigned char *raw = read_file(fixtures[fi].path, &raw_len);
            snprintf(label, sizeof(label), "%s: encode_buffer", fixtures[fi].name);
            ontzip_buf eb = ontzip_encode_buffer(raw, raw_len, fixtures[fi].codec, 2, NULL);
            check(raw != NULL && eb.status == ONTZIP_OK && eb.data != NULL && eb.len > 0, label);

            snprintf(label, sizeof(label), "%s: decode_buffer byte-exact", fixtures[fi].name);
            ontzip_buf db = ontzip_decode_buffer(eb.data, eb.len, 2, NULL);
            check(db.status == ONTZIP_OK && db.len == raw_len && db.data != NULL &&
                      memcmp(raw, db.data, raw_len) == 0,
                  label);
            ontzip_free(eb.data);
            ontzip_free(db.data);
            free(raw);
        } else {
            size_t raw_len = 0;
            unsigned char *raw = read_file(fixtures[fi].path, &raw_len);
            snprintf(label, sizeof(label), "%s: encode_buffer requires file API", fixtures[fi].name);
            ontzip_buf eb = ontzip_encode_buffer(raw, raw_len, "vcf", 2, NULL);
            check(eb.status == ONTZIP_USAGE && eb.data == NULL && eb.len == 0 &&
                      contains(ontzip_last_error(), "ontzip_encode_file"),
                  label);
            free(raw);
        }
    }

    /* Generic in-memory payload round trip (buffer API, auto codec). */
    {
        const char *payload = "hello ONTZ\n";
        size_t n = strlen(payload);
        ontzip_buf eb = ontzip_encode_buffer((const uint8_t *)payload, n, "auto", 1, NULL);
        check(eb.status == ONTZIP_OK && eb.data != NULL && eb.len > 0, "generic: encode_buffer(auto)");
        ontzip_buf db = ontzip_decode_buffer(eb.data, eb.len, 1, NULL);
        check(db.status == ONTZIP_OK && db.len == n && db.data != NULL &&
                  memcmp(db.data, payload, n) == 0,
              "generic: decode_buffer byte-exact");
        ontzip_free(eb.data);
        ontzip_free(db.data);
    }

    /* Defaults: NULL codec = auto, threads 0 = default (4). */
    {
        char enc[512], dec[512];
        snprintf(enc, sizeof(enc), "%s/auto.ontz", workdir);
        snprintf(dec, sizeof(dec), "%s/auto.dec", workdir);
        int rc = ontzip_encode_file(fastq, enc, NULL, 0, NULL, NULL);
        check(rc == ONTZIP_OK, "fastq: encode_file(NULL codec, threads=0)");
        rc = ontzip_decode_file(enc, dec, 0, NULL);
        check(rc == ONTZIP_OK && files_equal(fastq, dec),
              "fastq: decode_file(threads=0) byte-exact");
    }

    /* Error paths. */
    {
        char enc[512];
        snprintf(enc, sizeof(enc), "%s/err.ontz", workdir);
        int rc = ontzip_encode_file(fastq, enc, "definitely-not-a-codec", 2, NULL, NULL);
        check(rc == ONTZIP_USAGE && contains(ontzip_last_error(), "unknown codec"),
              "error: unknown codec -> usage + last_error");
        rc = ontzip_encode_file(fastq, enc, "fastq", 999, NULL, NULL);
        check(rc == ONTZIP_USAGE && contains(ontzip_last_error(), "threads"),
              "error: threads out of range -> usage + last_error");
        rc = ontzip_encode_file(NULL, enc, "fastq", 2, NULL, NULL);
        check(rc == ONTZIP_USAGE && contains(ontzip_last_error(), "NULL"),
              "error: NULL in_path -> usage + last_error");
        rc = ontzip_decode_file("/tmp/ontzip-lib-smoke-missing.ontz", enc, 2, NULL);
        check(rc == ONTZIP_ERR && contains(ontzip_last_error(), "I/O error"),
              "error: missing container -> err + last_error");
        rc = ontzip_verify_file("/tmp/ontzip-lib-smoke-missing.ontz", NULL);
        check(rc == ONTZIP_ERR && ontzip_last_error()[0] != '\0',
              "error: verify missing file -> err + last_error");
        ontzip_buf info = ontzip_info_json("/tmp/ontzip-lib-smoke-missing.ontz", NULL);
        check(info.status == ONTZIP_ERR && info.data == NULL && info.len == 0 &&
                  ontzip_last_error()[0] != '\0',
              "error: info missing file -> err + last_error");
        unsigned char garbage[32];
        memset(garbage, 0xAB, sizeof(garbage));
        ontzip_buf db = ontzip_decode_buffer(garbage, sizeof(garbage), 2, NULL);
        check(db.status == ONTZIP_ERR && db.data == NULL && db.len == 0 &&
                  ontzip_last_error()[0] != '\0',
              "error: decode_buffer garbage -> err + last_error");
        size_t raw_len = 0;
        unsigned char *raw = read_file(fastq, &raw_len);
        ontzip_buf eb = ontzip_encode_buffer(raw, raw_len, "bam", 2, NULL);
        check(eb.status == ONTZIP_USAGE && contains(ontzip_last_error(), "ontzip_encode_file"),
              "error: encode_buffer bam -> usage + last_error");
        free(raw);
        ontzip_clear_error();
        check(ontzip_last_error()[0] == '\0', "clear_error empties last_error");
        ontzip_free(NULL);
        check(1, "ontzip_free(NULL) is a no-op");
    }

    /* Concurrent threads: independent calls + thread-local last_error. */
    {
        pthread_t th[4];
        struct roundtrip_args rt[2];
        for (int i = 0; i < 2; i++) {
            rt[i].fixture = fastq;
            rt[i].codec = "fastq";
            rt[i].workdir = workdir;
            rt[i].id = i;
            rt[i].failures = 0;
        }
        for (int i = 0; i < 2; i++) pthread_create(&th[i], NULL, thread_worker, &rt[i]);
        int ids[2] = {0, 1};
        for (int i = 0; i < 2; i++) pthread_create(&th[2 + i], NULL, thread_error_worker, &ids[i]);
        int bad = 0;
        for (int i = 0; i < 2; i++) {
            void *r = NULL;
            pthread_join(th[i], &r);
            bad += rt[i].failures;
            if (r) bad++;
        }
        for (int i = 2; i < 4; i++) {
            void *r = NULL;
            pthread_join(th[i], &r);
            if (r) bad++;
        }
        check(bad == 0, "pthreads: concurrent encode/verify + thread-local last_error");
    }

    /* Clean up scratch files. */
    const char *names[] = {"fastq.ontz", "fastq.dec", "fastq.corrupt.ontz",
                           "ontr.ontz", "ontr.dec", "ontr.corrupt.ontz",
                           "vcf.ontz", "vcf.dec", "vcf.corrupt.ontz",
                           "auto.ontz", "auto.dec",
                           "thread-0.ontz", "thread-1.ontz"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        char p[512];
        snprintf(p, sizeof(p), "%s/%s", workdir, names[i]);
        unlink(p);
    }
    rmdir(workdir);

    if (g_failures == 0) {
        printf("PASS libontzip smoke\n");
        return 0;
    }
    printf("FAILED: %d check(s)\n", g_failures);
    return 1;
}
