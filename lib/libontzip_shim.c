/* Support shim for the libontzip C ABI (src/capi.blood).
 *
 * Holds a per-thread last-error string and malloc-backed output buffers.
 * The Blood wrappers never touch raw pointers directly: they hand slices to
 * ontzip_shim_copy() and the caller frees the result with ontzip_free().
 */
#include <stdlib.h>
#include <string.h>

#define ONTZIP_SHIM_ERR_CAP 1024

static _Thread_local char ontzip_shim_err[ONTZIP_SHIM_ERR_CAP];

void ontzip_shim_set_error(const char *msg) {
    if (!msg) {
        ontzip_shim_err[0] = '\0';
        return;
    }
    size_t n = strlen(msg);
    if (n >= ONTZIP_SHIM_ERR_CAP) {
        n = ONTZIP_SHIM_ERR_CAP - 1;
    }
    memcpy(ontzip_shim_err, msg, n);
    ontzip_shim_err[n] = '\0';
}

void ontzip_shim_clear_error(void) {
    ontzip_shim_err[0] = '\0';
}

const char *ontzip_shim_get_error(void) {
    return ontzip_shim_err;
}

void *ontzip_shim_copy(const unsigned char *data, size_t len) {
    void *p = malloc(len ? len : 1);
    if (!p) {
        return NULL;
    }
    if (len && data) {
        memcpy(p, data, len);
    }
    return p;
}

void ontzip_shim_free(void *p) {
    free(p);
}
