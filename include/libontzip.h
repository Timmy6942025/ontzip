/*
 * libontzip — stable C ABI for the ONTZ genomic compression engine.
 *
 * ABI version: 1 (library version 1.0.1). This header is the public contract;
 * it only uses C types and never exposes Blood-internal types. The shared
 * library (`libontzip.dylib` on macOS, `libontzip.so` on Linux) and static
 * archive (`libontzip.a`) are built by `make lib` from `lib/capi.blood` and
 * the in-process ONTZ platform API (no shelling out, no CLI argv parsing).
 *
 * Quick example:
 *
 *     #include <libontzip.h>
 *     if (ontzip_encode_file("reads.fastq", "reads.ontz", "fastq", 4, NULL, NULL) != ONTZIP_OK) {
 *         fprintf(stderr, "encode failed: %s\n", ontzip_last_error());
 *     }
 *     ontzip_buf info = ontzip_info_json("reads.ontz", NULL);
 *     if (info.status == ONTZIP_OK) fputs((char *)info.data, stdout);
 *     ontzip_free(info.data);
 *
 * ---------------------------------------------------------------------------
 * Status codes
 * ---------------------------------------------------------------------------
 * Every function returning int32_t, and the `status` field of ontzip_buf,
 * uses these values:
 *
 *     ONTZIP_OK    (0)  success
 *     ONTZIP_ERR   (1)  runtime error: I/O failure, codec error, verification
 *                       failure, corrupt/unsupported container, allocation
 *                       failure
 *     ONTZIP_USAGE (2)  caller error: NULL/empty required path, path "-"
 *                       (stdin/stdout), unknown codec, threads out of range,
 *                       incompatible ref/model/codec, or a codec that is only
 *                       available through the file API
 *
 * ---------------------------------------------------------------------------
 * Errors
 * ---------------------------------------------------------------------------
 * ontzip_last_error() returns a NUL-terminated human-readable message for the
 * most recent failed call on the calling thread. It is never NULL and is ""
 * after a successful call (every entry point clears it on entry and sets it
 * on failure). The pointer is owned by the library, thread-local, and valid
 * until the next libontzip call on the same thread; copy it if you need to
 * keep it. ontzip_clear_error() resets it to "".
 *
 * ---------------------------------------------------------------------------
 * Ownership
 * ---------------------------------------------------------------------------
 * - String arguments are borrowed for the duration of the call.
 * - Buffers returned in ontzip_buf.data (ontzip_encode_buffer,
 *   ontzip_decode_buffer, ontzip_info_json) are malloc'd by the library.
 *   Free them with ontzip_free(data); ontzip_free(NULL) is a no-op. Never
 *   free them with the C library's free() directly (on the same CRT this
 *   usually works, but ontzip_free is the contract).
 * - On failure ontzip_buf.data is NULL and len is 0.
 * - ontzip_info_json() returns NUL-terminated JSON in data; len is the JSON
 *   length in bytes excluding the terminating NUL (the allocation is len+1).
 * - encode_buffer/decode_buffer return exact raw bytes; len is the byte count.
 *
 * ---------------------------------------------------------------------------
 * Threads and reentrancy
 * ---------------------------------------------------------------------------
 * - No mutable globals in libontzip itself; each call is independent and
 *   reentrant. Concurrent calls from different threads are safe (each call
 *   sets up its own services and thread pool; last_error is thread-local).
 * - Calls on one thread are sequential; do not share an output buffer between
 *   threads without external synchronization.
 * - Threads created by the caller (e.g. pthreads) should call
 *   ontzip_thread_enter() once before the first libontzip call and
 *   ontzip_thread_leave() before exiting (the Blood embedding runtime adopts
 *   a thread-local arena on first allocation). The C smoke test exercises
 *   both patterns.
 * - No callbacks are invoked and no signals are installed by the library.
 *
 * ---------------------------------------------------------------------------
 * Codec / option strings
 * ---------------------------------------------------------------------------
 * codec: NULL, "" or "auto" selects automatic codec selection. Otherwise any
 * CLI `--codec` name is accepted: store, delta, signal, signal-fast,
 * signal-rice, signal-levels, signal-speed, signal-speed-rice, signal-edge,
 * signal-scm, signal-scm2, signal-scm3, signal-fst2, signal-sf, fastq,
 * fastq-cons, fastq-nn, bam, bam2, cram, vcf, bed, pod5, fast5, fast5-sf,
 * slow5, blow5, slow5-sf, blow5-sf. Unknown names return ONTZIP_USAGE.
 * threads: 0 selects the default (4); otherwise 1..64. Values > 64 return
 * ONTZIP_USAGE.
 * ref_path: NULL or "" means no reference; otherwise a FASTA path (FASTQ
 * reference codec, BAM/BAM2/CRAM; CRAM requires it).
 * model_path: NULL or "" means no model; required for signal-sf, fast5-sf and
 * slow5-sf, optional for fastq-nn.
 *
 * ---------------------------------------------------------------------------
 * What is NOT covered (use the CLI or the Python subprocess wrapper)
 * ---------------------------------------------------------------------------
 * - Streaming I/O: stdin/stdout ("-") is rejected with ONTZIP_USAGE; only
 *   file paths are accepted by the file API. The buffer API covers whole
 *   in-memory payloads.
 * - Random access: index build/show, get-block/get-range/get-record/get-read/
 *   get-region, .oidx sidecars, region/record APIs.
 * - ONTC corpus archives (`ontzip corpus ...`), table/Parquet (`table`),
 *   `bench*`, `recover`, `bam2sam`, `profiles`/`codecs` JSON.
 * - Deep info (`info --deep`) and post-encode verification/index flags
 *   (verify explicitly with ontzip_verify_file; build indexes via the CLI).
 * - Block size, random-access/chunk-bases and signal-sf tuning options
 *   (--block-size, --sf-lr, ...); defaults match the CLI for the given codec.
 * - Buffer encode supports generic, ONTR, FASTQ (including fastq-nn with an
 *   optional model) and BED inputs. BAM, BAM2, POD5, VCF, CRAM, FAST5, SLOW5,
 *   signal-sf and fastq-cons require ontzip_encode_file (ONTZIP_USAGE here).
 * - Buffer decode supports generic, ONTR, FASTQ, VCF, fastq-nn, FAST5 and
 *   SLOW5 containers; BAM, BAM2, POD5 and CRAM containers require
 *   ontzip_decode_file (ONTZIP_USAGE here). ref_path in
 *   ontzip_decode_buffer is only for reference-guided FASTQ containers.
 * - macOS arm64 is built and smoke-tested (dylib + static archive, C + Python
 *   ctypes). Linux host builds are selected by `tools/build_lib.sh`
 *   (`libontzip.so`, host libs) but were not cross-built or runtime-verified
 *   in Wave 10A. Windows is not built/tested.
 *
 * ---------------------------------------------------------------------------
 * Pointer contract (Blood runtime entry checks)
 * ---------------------------------------------------------------------------
 * - in_data may be NULL only when in_len == 0. Passing NULL with in_len > 0
 *   violates the ABI contract: the Blood entry wrapper traps, returns a
 *   zeroed value (status 0, data NULL, len 0 for ontzip_buf) and records the
 *   trap in ontzip_last_trap_code() on that thread. Callers that pass
 *   untrusted pointers should validate them first.
 * - NULL optional string pointers (codec, ref_path, model_path) are valid and
 *   mean "unset". NULL required paths (in_path, out_path) return ONTZIP_USAGE.
 * - Output buffers returned by the library never alias input buffers.
 */

#ifndef LIBONTZIP_H
#define LIBONTZIP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ONTZIP_ABI_VERSION 1
#define ONTZIP_VERSION_STRING "1.0.1"

#define ONTZIP_OK 0
#define ONTZIP_ERR 1
#define ONTZIP_USAGE 2

/* 24 bytes: int32_t status; uint8_t *data; size_t len. */
typedef struct ontzip_buf {
    int32_t status; /* ONTZIP_OK / ONTZIP_ERR / ONTZIP_USAGE */
    uint8_t *data;  /* malloc'd by libontzip; free with ontzip_free(); NULL on error */
    size_t len;     /* byte length of data (0 on error); JSON len excludes the NUL */
} ontzip_buf;

/* ONTZ version string, e.g. "1.0.1". Static storage; do not free. */
const char *ontzip_version(void);

/* Thread-local last error message ("" when the last call succeeded). Never NULL. */
const char *ontzip_last_error(void);

/* Reset the calling thread's last error message to "". */
void ontzip_clear_error(void);

/* Free a buffer returned by libontzip. NULL is a no-op. */
void ontzip_free(void *ptr);

/*
 * Encode the file at in_path to out_path.
 * codec: NULL/""/"auto" or a CLI --codec name (see the codec list above).
 * threads: 0 = default (4), or 1..64.
 * ref_path, model_path: NULL/"" for none.
 * Output is written atomically (sibling temp file + rename on success).
 * Returns ONTZIP_OK, ONTZIP_ERR or ONTZIP_USAGE.
 */
int32_t ontzip_encode_file(const char *in_path, const char *out_path,
                           const char *codec, uint32_t threads,
                           const char *ref_path, const char *model_path);

/*
 * Decode the container at in_path to out_path.
 * threads: 0 = default (4), or 1..64.
 * ref_path: NULL/"" for none (required for CRAM, used by reference-guided
 * FASTQ/BAM containers).
 * Output is written atomically.
 * Returns ONTZIP_OK, ONTZIP_ERR or ONTZIP_USAGE.
 */
int32_t ontzip_decode_file(const char *in_path, const char *out_path,
                           uint32_t threads, const char *ref_path);

/*
 * Verify every block of the container at in_path (checksums + codec decode)
 * without writing decoded output. ref_path: NULL/"" for none.
 * Returns ONTZIP_OK when every block verifies, ONTZIP_ERR when verification
 * fails or the container cannot be read/decoded, ONTZIP_USAGE for bad paths.
 * On verification failure ontzip_last_error() reports blocks failed and the
 * first error tag.
 */
int32_t ontzip_verify_file(const char *in_path, const char *ref_path);

/*
 * Encode an in-memory payload into an ONTZ container.
 * in_data/in_len: payload bytes (in_data may be NULL only when in_len == 0).
 * codec: NULL/""/"auto" or a CLI --codec name supported by the buffer API
 * (generic, ONTR, FASTQ, fastq-nn, BED). Other codecs return ONTZIP_USAGE.
 * threads: 0 = default (4), or 1..64.
 * model_path: NULL/"" or a fastq-nn model file (fastq-nn only).
 * Returns status + malloc'd container bytes (free with ontzip_free).
 */
ontzip_buf ontzip_encode_buffer(const uint8_t *in_data, size_t in_len,
                                const char *codec, uint32_t threads,
                                const char *model_path);

/*
 * Decode an in-memory ONTZ container to the original payload.
 * in_data/in_len: container bytes (in_data may be NULL only when in_len == 0).
 * threads: 0 = default (4), or 1..64.
 * ref_path: NULL/"" or a FASTA reference for reference-guided FASTQ containers.
 * BAM/BAM2/POD5/CRAM containers return ONTZIP_USAGE; use ontzip_decode_file.
 * Returns status + malloc'd raw bytes (free with ontzip_free).
 */
ontzip_buf ontzip_decode_buffer(const uint8_t *in_data, size_t in_len,
                                uint32_t threads, const char *ref_path);

/*
 * Return container metadata as JSON: the `ontzip.info.v1` document for
 * standard ONTZ containers, or the signal-sf info JSON (codec "signal-sf")
 * for signal-sf containers. ref_path: NULL/"" for none.
 * On success: status == ONTZIP_OK, data is a malloc'd NUL-terminated JSON
 * string, len is its length excluding the NUL. Free data with ontzip_free.
 * On failure: status == ONTZIP_ERR or ONTZIP_USAGE, data == NULL, len == 0.
 */
ontzip_buf ontzip_info_json(const char *in_path, const char *ref_path);

/*
 * Blood embedding runtime helpers (emitted by `blood build --emit
 * cdylib|staticlib --rt-prefix ontzip`). Foreign threads should call
 * ontzip_thread_enter() before the first libontzip call and
 * ontzip_thread_leave() before exiting. After a runtime trap,
 * ontzip_last_trap_code() is non-zero and ontzip_last_trap_msg() names the
 * trap; both are thread-local and reset on the next successful entry.
 */
int32_t ontzip_thread_enter(void);
void ontzip_thread_leave(void);
int32_t ontzip_last_trap_code(void);
const char *ontzip_last_trap_msg(void);
int32_t ontzip_cdylib_last_trap(void);

#ifdef __cplusplus
}
#endif

#endif /* LIBONTZIP_H */
