#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

int ontzip_fmt_g(double v, char *out, int cap) {
    return snprintf(out, (size_t)cap, "%g", v);
}

int ontzip_fmt_g_f32(uint32_t bits, char *out, int cap) {
    float f;
    memcpy(&f, &bits, 4);
    return snprintf(out, (size_t)cap, "%g", (double)f);
}

int ontzip_rename(const char *from, const char *to) {
    if (rename(from, to) == 0) return 0;
    return errno;
}

int ontzip_unlink(const char *path) {
    if (unlink(path) == 0) return 0;
    return errno;
}
