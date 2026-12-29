#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <zlib.h>

/* Inflate a gzip/zlib stream (including concatenated BGZF members).
 * Returns total decompressed size >= 0 when dst != NULL and cap >= total.
 * Returns -(int64_t)total when dst == NULL or cap < total (caller retries with a larger buffer).
 * Returns -1 on malformed input. */
int64_t ontzip_gz_decompress(const uint8_t *src, size_t n, uint8_t *dst, size_t cap) {
    if (!src || n == 0) return -1;
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, 15 + 32) != Z_OK) return -1;
    zs.next_in = (Bytef *)src;
    zs.avail_in = (uInt)n;
    uint8_t scratch[65536];
    size_t total = 0;
    int ret = Z_OK;
    for (;;) {
        int use_dst = (dst != NULL && total < cap);
        size_t room;
        if (use_dst) {
            room = cap - total;
            if (room > (1u << 30)) room = (1u << 30);
            zs.next_out = dst + total;
            zs.avail_out = (uInt)room;
        } else {
            room = sizeof(scratch);
            zs.next_out = scratch;
            zs.avail_out = (uInt)room;
        }
        ret = inflate(&zs, Z_NO_FLUSH);
        size_t produced = room - (size_t)zs.avail_out;
        total += produced;
        if (ret == Z_STREAM_END) {
            if (zs.avail_in > 0) {
                if (inflateReset2(&zs, 15 + 32) != Z_OK) { inflateEnd(&zs); return -1; }
                ret = Z_OK;
                continue;
            }
            break;
        }
        if (ret == Z_BUF_ERROR) {
            if (zs.avail_in == 0) { inflateEnd(&zs); return -1; }
            ret = Z_OK;
            continue;
        }
        if (ret != Z_OK) { inflateEnd(&zs); return -1; }
    }
    inflateEnd(&zs);
    if (ret != Z_STREAM_END) return -1;
    if (dst == NULL || total > cap) return -(int64_t)total;
    return (int64_t)total;
}
