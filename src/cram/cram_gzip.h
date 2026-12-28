#ifndef CRAM_GZIP_H
#define CRAM_GZIP_H

#include <stdint.h>
#include <stddef.h>

/* zlib-compatible CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320). */
uint32_t cram_crc32(uint32_t crc, const uint8_t *data, size_t len);

/* Self-contained gzip/BGZF (RFC 1952 / RFC 1951) decompressor.
 * Returns total decompressed size >= 0 when dst != NULL and cap >= total.
 * Returns -(int64_t)total when dst == NULL or cap < total.
 * Returns -1 on malformed input. */
int64_t cram_gzip_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap);

/* Self-contained gzip encoder (fixed-Huffman DEFLATE with LZ77).
 * Allocates *out (caller frees with free()). Returns 0 on success, -1 on failure. */
int cram_gzip_compress(const uint8_t *in, size_t n, int level, uint8_t **out, size_t *out_len);

#endif
