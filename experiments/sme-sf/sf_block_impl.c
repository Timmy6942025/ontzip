/* SFB1 block codec for F5Z3/B5Z3 signal blocks (ONTR <-> SFB1).
 * Included at the end of sf_api_impl.c so it can reuse the static model,
 * config-selection, and per-read encode/decode helpers. */

int64_t sfb_model_pack(const uint8_t *raw, size_t raw_len, uint8_t *out, size_t out_cap) {
    if (!raw || raw_len == 0 || !out) return -1;
    uint8_t *packed = NULL;
    size_t packed_len = 0;
    if (model_pack(raw, raw_len, &packed, &packed_len) != 0) return -1;
    int64_t res = -1;
    if (packed_len <= out_cap) {
        memcpy(out, packed, packed_len);
        res = (int64_t)packed_len;
    }
    free(packed);
    return res;
}

int64_t sfb_model_load_raw(const uint8_t *raw, size_t raw_len) {
    if (!raw || raw_len == 0) return 0;
    Model *m = calloc(1, sizeof(Model));
    if (!m) return 0;
    if (model_load_mem(m, raw, raw_len) != 0) {
        model_free(m);
        free(m);
        return 0;
    }
    if (m->nrid == 0) {
        model_free(m);
        free(m);
        return 0;
    }
    return (int64_t)(intptr_t)m;
}

int64_t sfb_model_load_packed(const uint8_t *packed, size_t packed_len) {
    if (!packed || packed_len < 9) return 0;
    uint8_t *raw = NULL;
    size_t raw_len = 0;
    if (model_unpack(packed, packed_len, &raw, &raw_len) != 0) return 0;
    int64_t h = sfb_model_load_raw(raw, raw_len);
    free(raw);
    return h;
}

int64_t sfb_model_load_file(const char *path) {
    if (!path) return 0;
    Model *m = calloc(1, sizeof(Model));
    if (!m) return 0;
    if (model_load(m, path) != 0) {
        free(m);
        return 0;
    }
    if (m->nrid == 0) {
        model_free(m);
        free(m);
        return 0;
    }
    return (int64_t)(intptr_t)m;
}

void sfb_model_free(int64_t h) {
    Model *m = (Model *)(intptr_t)h;
    if (!m) return;
    model_free(m);
    free(m);
}

typedef struct {
    const Corpus *c;
    const Model *m;
    const ReadSigma *rs;
    const uint8_t *cfgs;
    ReadOut *outs;
    uint32_t rid_base;
    int next;
    pthread_mutex_t mu;
} SfbEncCtx;

static void *sfb_enc_worker(void *arg) {
    SfbEncCtx *ec = (SfbEncCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&ec->mu);
        int r = ec->next;
        if (r < (int)ec->c->n_reads) ec->next++;
        pthread_mutex_unlock(&ec->mu);
        if (r >= (int)ec->c->n_reads) break;
        uint32_t rid = (uint32_t)(((uint64_t)ec->rid_base + (uint64_t)r) % ec->m->nrid);
        encode_read(ec->c, ec->m, &ec->rs[r], ec->cfgs[r], (uint64_t)r, rid, &ec->outs[r]);
    }
    return NULL;
}

int64_t sfb_encode_block(int64_t h, const uint8_t *ontr, size_t ontr_len, uint32_t rid_base,
                         int threads, int lr_x100000, int decay_x100000, int bias_mode,
                         uint8_t *out, size_t out_cap) {
    Model *m = (Model *)(intptr_t)h;
    if (!m || !ontr || !out || ontr_len < 16) return -1;
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    if (memcmp(ontr, "ONTR", 4) != 0) return -1;
    uint32_t ver = 0;
    memcpy(&ver, ontr + 4, 4);
    if (ver != 1) return -1;
    uint64_t n_recs = 0;
    memcpy(&n_recs, ontr + 8, 8);
    if (n_recs > 1000000) return -1;
    size_t n_alloc = n_recs ? (size_t)n_recs : 1;
    int16_t **sigs = malloc(sizeof(int16_t *) * n_alloc);
    uint32_t *lens = malloc(sizeof(uint32_t) * n_alloc);
    ReadSigma *rs = malloc(sizeof(ReadSigma) * n_alloc);
    uint8_t *cfgs = calloc(n_alloc, 1);
    ReadOut *outs = calloc(n_alloc, sizeof(ReadOut));
    if (!sigs || !lens || !rs || !cfgs || !outs) {
        free(sigs); free(lens); free(rs); free(cfgs); free(outs);
        return -1;
    }
    size_t pos = 16;
    for (uint64_t j = 0; j < n_recs; j++) {
        if (pos + 54 > ontr_len) { free(sigs); free(lens); free(rs); free(cfgs); free(outs); return -1; }
        uint32_t ns = 0;
        memcpy(&ns, ontr + pos + 50, 4);
        size_t rlen = (size_t)ns * 2;
        if (pos + 54 + rlen > ontr_len) { free(sigs); free(lens); free(rs); free(cfgs); free(outs); return -1; }
        sigs[j] = (int16_t *)(ontr + pos + 54);
        lens[j] = ns;
        pos += 54 + rlen;
    }
    if (pos != ontr_len) { free(sigs); free(lens); free(rs); free(cfgs); free(outs); return -1; }
    Corpus cb;
    memset(&cb, 0, sizeof(cb));
    cb.n_reads = n_recs;
    cb.sigs = sigs;
    cb.lens = lens;
    for (uint64_t j = 0; j < n_recs; j++) {
        if (lens[j] == 0) { rs[j].sq = 1; rs[j].mean = 0; rs[j].stdq = 1; }
        else rs[j] = read_sigma(sigs[j], lens[j]);
    }
    select_cfgs(&cb, rs, cfgs, threads);
    g_lr = (float)lr_x100000 / 100000.0f;
    g_decay = (float)decay_x100000 / 100000.0f;
    sf_set_bias_mode(bias_mode);
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if ((uint64_t)nt > n_recs) nt = (int)n_recs;
    if (nt < 1) nt = 1;
    if (nt <= 1) {
        for (uint64_t j = 0; j < n_recs; j++) {
            uint32_t rid = (uint32_t)(((uint64_t)rid_base + j) % m->nrid);
            encode_read(&cb, m, &rs[j], cfgs[j], j, rid, &outs[j]);
        }
    } else {
        SfbEncCtx ec = { &cb, m, rs, cfgs, outs, rid_base, 0, PTHREAD_MUTEX_INITIALIZER };
        pthread_t th[MAX_THREADS];
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, sfb_enc_worker, &ec);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
    }
    size_t total = 8 + 28 * (size_t)n_recs;
    for (uint64_t j = 0; j < n_recs; j++) total += outs[j].rc_len + outs[j].eb_len + outs[j].x0_len;
    if (total > out_cap) {
        for (uint64_t j = 0; j < n_recs; j++) { free(outs[j].rc); free(outs[j].eb); free(outs[j].x0); }
        free(sigs); free(lens); free(rs); free(cfgs); free(outs);
        return -1;
    }
    memcpy(out, "SFB1", 4);
    uint32_t nr32 = (uint32_t)n_recs;
    memcpy(out + 4, &nr32, 4);
    size_t mp = 8;
    for (uint64_t j = 0; j < n_recs; j++) {
        uint32_t rid = (uint32_t)(((uint64_t)rid_base + j) % m->nrid);
        uint32_t rcl = (uint32_t)outs[j].rc_len, ebl = (uint32_t)outs[j].eb_len, x0l = (uint32_t)outs[j].x0_len;
        memcpy(out + mp, &lens[j], 4);
        memcpy(out + mp + 4, &rid, 4);
        out[mp + 8] = cfgs[j];
        out[mp + 9] = rs[j].sq;
        memcpy(out + mp + 10, &rs[j].mean, 4);
        memcpy(out + mp + 14, &rs[j].stdq, 2);
        memcpy(out + mp + 16, &rcl, 4);
        memcpy(out + mp + 20, &ebl, 4);
        memcpy(out + mp + 24, &x0l, 4);
        mp += 28;
    }
    for (uint64_t j = 0; j < n_recs; j++) {
        if (outs[j].rc_len) { memcpy(out + mp, outs[j].rc, outs[j].rc_len); mp += outs[j].rc_len; }
    }
    for (uint64_t j = 0; j < n_recs; j++) {
        if (outs[j].eb_len) { memcpy(out + mp, outs[j].eb, outs[j].eb_len); mp += outs[j].eb_len; }
    }
    for (uint64_t j = 0; j < n_recs; j++) {
        if (outs[j].x0_len) { memcpy(out + mp, outs[j].x0, outs[j].x0_len); mp += outs[j].x0_len; }
    }
    for (uint64_t j = 0; j < n_recs; j++) { free(outs[j].rc); free(outs[j].eb); free(outs[j].x0); }
    free(sigs); free(lens); free(rs); free(cfgs); free(outs);
    return (int64_t)total;
}

typedef struct {
    DecCtx dc;
    const uint32_t *rids;
} SfbDecCtx;

static void *sfb_dec_worker(void *arg) {
    SfbDecCtx *s = (SfbDecCtx *)arg;
    DecCtx *dc = &s->dc;
    for (;;) {
        pthread_mutex_lock(&dc->mu);
        int r = dc->next;
        if (r < dc->nreads) dc->next++;
        pthread_mutex_unlock(&dc->mu);
        if (r >= dc->nreads) break;
        decode_read(dc, (uint64_t)r, s->rids[r]);
    }
    return NULL;
}

int64_t sfb_decode_block(int64_t h, const uint8_t *payload, size_t payload_len,
                         uint8_t *out, size_t out_len, int threads,
                         int lr_x100000, int decay_x100000, int bias_mode) {
    Model *m = (Model *)(intptr_t)h;
    if (!m || !payload || !out || payload_len < 8) return -1;
    sf_eb_table_clear();
    sf_set_adapter_lr_w(0.0);
    sf_set_adapter_group_mode(-1);
    if (memcmp(payload, "SFB1", 4) != 0) return -1;
    uint32_t n_recs = 0;
    memcpy(&n_recs, payload + 4, 4);
    if (n_recs > 1000000) return -1;
    size_t meta_len = 8 + 28 * (size_t)n_recs;
    if (meta_len > payload_len) return -1;
    size_t n_alloc = n_recs ? (size_t)n_recs : 1;
    uint32_t *ns = malloc(4 * n_alloc), *rids = malloc(4 * n_alloc);
    uint32_t *rc_lens = malloc(4 * n_alloc), *eb_lens = malloc(4 * n_alloc), *x0_lens = malloc(4 * n_alloc);
    uint64_t *rc_offs = malloc(8 * n_alloc), *eb_offs = malloc(8 * n_alloc), *x0_offs = malloc(8 * n_alloc);
    uint8_t *meta = calloc(54 * n_alloc, 1), *params = calloc(8 * n_alloc, 1);
    uint8_t **outs = calloc(n_alloc, sizeof(uint8_t *));
    uint32_t *lens = calloc(n_alloc, 4);
    int64_t rc = -1;
    if (!ns || !rids || !rc_lens || !eb_lens || !x0_lens || !rc_offs || !eb_offs || !x0_offs || !meta || !params || !outs || !lens) goto done;
    uint64_t sum_rc = 0, sum_eb = 0, sum_x0 = 0;
    const uint8_t *mp = payload + 8;
    for (uint32_t j = 0; j < n_recs; j++) {
        memcpy(&ns[j], mp, 4);
        memcpy(&rids[j], mp + 4, 4);
        params[j * 8] = mp[8];
        params[j * 8 + 1] = mp[9];
        memcpy(params + j * 8 + 2, mp + 10, 4);
        memcpy(params + j * 8 + 6, mp + 14, 2);
        memcpy(&rc_lens[j], mp + 16, 4);
        memcpy(&eb_lens[j], mp + 20, 4);
        memcpy(&x0_lens[j], mp + 24, 4);
        memcpy(meta + j * 54 + 50, &ns[j], 4);
        sum_rc += rc_lens[j];
        sum_eb += eb_lens[j];
        sum_x0 += x0_lens[j];
        mp += 28;
    }
    const uint8_t *streams = payload + meta_len;
    if (meta_len + sum_rc + sum_eb + sum_x0 != payload_len) goto done;
    uint64_t off = 0;
    for (uint32_t j = 0; j < n_recs; j++) { rc_offs[j] = off; off += rc_lens[j]; }
    for (uint32_t j = 0; j < n_recs; j++) { eb_offs[j] = off; off += eb_lens[j]; }
    for (uint32_t j = 0; j < n_recs; j++) { x0_offs[j] = off; off += x0_lens[j]; }
    g_lr = (float)lr_x100000 / 100000.0f;
    g_decay = (float)decay_x100000 / 100000.0f;
    sf_set_bias_mode(bias_mode);
    SfbDecCtx s;
    memset(&s, 0, sizeof(s));
    DecCtx *dc = &s.dc;
    dc->m = m;
    dc->stream = streams;
    dc->stream_len = payload_len - meta_len;
    dc->meta = meta;
    dc->params = params;
    dc->rc_lens = rc_lens;
    dc->eb_lens = eb_lens;
    dc->rc_offs = rc_offs;
    dc->eb_offs = eb_offs;
    dc->x0 = streams;
    dc->x0_offs = x0_offs;
    dc->outs = outs;
    dc->lens = lens;
    dc->nreads = (int)n_recs;
    pthread_mutex_init(&dc->mu, NULL);
    s.rids = rids;
    int nt = threads <= 1 ? 1 : (threads > MAX_THREADS ? MAX_THREADS : threads);
    if ((uint32_t)nt > n_recs) nt = (int)n_recs;
    if (nt < 1) nt = 1;
    if (nt <= 1) {
        for (uint32_t j = 0; j < n_recs; j++) decode_read(dc, j, rids[j]);
    } else {
        pthread_t th[MAX_THREADS];
        for (int t = 0; t < nt; t++) pthread_create(&th[t], NULL, sfb_dec_worker, &s);
        for (int t = 0; t < nt; t++) pthread_join(th[t], NULL);
    }
    pthread_mutex_destroy(&dc->mu);
    size_t need = 16;
    for (uint32_t j = 0; j < n_recs; j++) need += 54 + (size_t)lens[j] * 2;
    if (need == out_len) {
        memcpy(out, "ONTR", 4);
        uint32_t v1 = 1;
        memcpy(out + 4, &v1, 4);
        uint64_t nr64 = n_recs;
        memcpy(out + 8, &nr64, 8);
        size_t rp = 16;
        for (uint32_t j = 0; j < n_recs; j++) {
            memset(out + rp, 0, 54);
            memcpy(out + rp + 50, &lens[j], 4);
            if (lens[j]) memcpy(out + rp + 54, outs[j], (size_t)lens[j] * 2);
            rp += 54 + (size_t)lens[j] * 2;
        }
        rc = 0;
    }
done:
    if (outs) { for (uint32_t j = 0; j < n_recs; j++) free(outs[j]); free(outs); }
    free(lens); free(meta); free(params); free(ns); free(rids);
    free(rc_lens); free(eb_lens); free(x0_lens); free(rc_offs); free(eb_offs); free(x0_offs);
    return rc;
}
