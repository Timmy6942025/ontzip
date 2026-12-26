"""Independent Python model of the ONTZ signal codec (SFST v1: predictor, rice, rANS).

Used for differential testing: encode valid ONTR blocks in Python, wrap in a container
with correct raw CRC32C/XXH64, and check the CLI decoder reproduces the exact ONTR bytes.
"""
import struct

WTAB = [2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6,
        7, 8, 9, 11, 13, 16, 19, 23, 29, 35, 43, 53, 64, 78, 94, 112,
        130, 150, 169, 186, 202, 215, 226, 234, 241, 245, 249, 251, 253, 254, 255, 255,
        255, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256, 256]
ACTB = [0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
        5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
        7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7]
AGEB = [0, 1, 2, 2, 3, 3, 3, 3]

RANS_NCTX = 16
RANS_NSYM = 1024
RANS_HALF = 511
RANS_ESC = 1023
PROB_BITS = 15
PROB_SCALE = 32768
RANS_L = 65536
RANS_CHUNK = 524288
RICE_NCTX = 32
RICE_ESC = 32
RICE_ESC_BITS = 17


def i32(x):
    x &= 0xFFFFFFFF
    return x - 0x100000000 if x & 0x80000000 else x


def i64(x):
    x &= 0xFFFFFFFFFFFFFFFF
    return x - 0x10000000000000000 if x & 0x8000000000000000 else x


def u32(x):
    return x & 0xFFFFFFFF


def u64(x):
    return x & 0xFFFFFFFFFFFFFFFF


def zigzag(r):
    r = i32(r)
    if r >= 0:
        return u32(r << 1)
    return u32(((-r) << 1) - 1)


def unzigzag(u):
    v = i32((u & 0xFFFFFFFF) >> 1)
    return v if (u & 1) == 0 else i32(-v - 1)


class Pred:
    __slots__ = ("level", "act", "age", "prev_sign", "prev_abs")

    def __init__(self, x0):
        self.level = i32(x0 << 8)
        self.act = 256
        self.age = 100
        self.prev_sign = 0
        self.prev_abs = 16

    def pred_round(self):
        return i32((self.level + 128) >> 8)

    def update(self, x):
        pred = self.level
        ri = i32(x - ((pred + 128) >> 8))
        r = i32((x << 8) - pred)
        a = i32(-ri) if ri < 0 else ri
        wi = a if a < 63 else 63
        w = WTAB[wi & 63]
        g = 96 + ((w * 160) >> 8)
        self.level = i32(pred + i32((i64(r) * g) >> 8))
        self.act = i32(self.act + i32(((a << 4) - self.act) >> 3))
        if w > 128:
            self.age = 0
        elif self.age < 65535:
            self.age += 1
        self.prev_sign = -1 if ri < 0 else (1 if ri > 0 else 0)
        self.prev_abs = a
        return ri

    def ctx16(self):
        ab = self.act >> 4
        ai = ab if ab < 63 else 63
        b = ACTB[ai & 63]
        ageb = 0 if self.age < 2 else 1
        return b * 2 + ageb

    def ctx32(self):
        ab = self.act >> 4
        ai = ab if ab < 63 else 63
        b = ACTB[ai & 63]
        agi = self.age if self.age < 7 else 7
        ageb = AGEB[agi & 7]
        return b * 4 + ageb


class BitWriter:
    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.nbits = 0

    def _flush(self):
        while self.nbits >= 8:
            self.out.append(self.acc & 0xFF)
            self.acc >>= 8
            self.nbits -= 8

    def write_bits(self, v, n):
        self.acc = u64(self.acc | u64(v << self.nbits))
        self.nbits += n
        self._flush()

    def write_unary(self, q):
        self.acc = u64(self.acc | u64(1 << (self.nbits + q)))
        self.nbits += q + 1
        self._flush()

    def finish(self):
        if self.nbits > 0:
            self.out.append(self.acc & 0xFF)
            self.acc = 0
            self.nbits = 0
        self.out += b"\x00" * 8
        return bytes(self.out)


def parse_ontr_records(raw):
    """Return (has_header, header_bytes, [(meta54, samples_i16_list)])."""
    if len(raw) >= 4 and raw[:4] == b"ONTR":
        if len(raw) < 16:
            raise ValueError("short ONTR header")
        if struct.unpack_from("<I", raw, 4)[0] != 1:
            raise ValueError("bad ONTR version")
        has_header = True
        hdr = raw[:16]
        pos = 16
    else:
        has_header = False
        hdr = b"\x00" * 16
        pos = 0
    recs = []
    while pos < len(raw):
        if pos + 54 > len(raw):
            raise ValueError("truncated meta")
        meta = raw[pos:pos + 54]
        n = struct.unpack_from("<I", meta, 50)[0]
        if pos + 54 + n * 2 > len(raw):
            raise ValueError("truncated samples")
        smp = list(struct.unpack_from("<%dh" % n, raw, pos + 54))
        recs.append((meta, smp))
        pos += 54 + n * 2
    return has_header, hdr, recs


def sig_header(mode, nctx, flags, n_records, raw_len, total_samples):
    return b"SFST" + struct.pack("<BBBB", 1, mode, nctx, flags) + \
        struct.pack("<IQQI", n_records, raw_len, total_samples, 0)


def write_prefix(raw, mode, nctx):
    has_header, hdr, recs = parse_ontr_records(raw)
    total_samples = sum(len(s) for _, s in recs)
    out = bytearray(sig_header(mode, nctx, 1 if has_header else 0, len(recs), len(raw),
                               total_samples))
    out += hdr if has_header else b"\x00" * 16
    for meta, _ in recs:
        out += meta
    for _, smp in recs:
        if len(smp) > 0:
            out += struct.pack("<h", smp[0])
        else:
            out += b"\x00\x00"
    return out, has_header, recs


def varint(v):
    out = bytearray()
    while v >= 128:
        out.append((v & 0x7F) | 0x80)
        v >>= 7
    out.append(v)
    return bytes(out)


def build_tables(counts):
    freq = [0] * (RANS_NCTX * RANS_NSYM)
    cum = [0] * (RANS_NCTX * RANS_NSYM)
    for c in range(RANS_NCTX):
        base = c * RANS_NSYM
        total = sum(counts[base:base + RANS_NSYM])
        if total == 0:
            freq[base] = PROB_SCALE
        else:
            ssum = 0
            for s in range(RANS_NSYM):
                cc = counts[base + s]
                if cc == 0:
                    freq[base + s] = 0
                else:
                    f = (cc * PROB_SCALE + total // 2) // total
                    if f == 0:
                        f = 1
                    freq[base + s] = f
                    ssum += f
            while ssum > PROB_SCALE:
                best = 0
                bf = 1
                for s in range(RANS_NSYM):
                    f = freq[base + s]
                    if f > bf:
                        bf = f
                        best = s
                freq[base + best] = bf - 1
                ssum -= 1
            while ssum < PROB_SCALE:
                best = 0
                bc = 0
                for s in range(RANS_NSYM):
                    cc = counts[base + s]
                    if cc > bc:
                        bc = cc
                        best = s
                freq[base + best] += 1
                ssum += 1
        acc = 0
        for s in range(RANS_NSYM):
            cum[base + s] = acc
            acc += freq[base + s]
        assert acc == PROB_SCALE
    return freq, cum


def rans_encode_body(raw):
    """Returns (payload_body_bytes, has_header, recs)."""
    prefix, has_header, recs = write_prefix(raw, 1, 16)
    n_records = len(recs)
    counts = [0] * (RANS_NCTX * RANS_NSYM)
    starts = []
    gidx = 0
    for meta, smp in recs:
        starts.append(gidx)
        n = len(smp)
        if n > 0:
            p = Pred(smp[0])
            for i in range(1, n):
                ctx = p.ctx16()
                ri = p.update(smp[i])
                sym = (ri + RANS_HALF) if -RANS_HALF <= ri <= RANS_HALF else RANS_ESC
                counts[ctx * RANS_NSYM + sym] += 1
            gidx += n - 1
    freq, cum = build_tables(counts)
    out = bytearray(prefix)
    for f in freq:
        out += varint(f)
    recip = [0] * (PROB_SCALE + 1)
    for fi in range(1, PROB_SCALE + 1):
        recip[fi] = (4294967296 + fi - 1) // fi
    st = [RANS_L] * 4
    lanes = [bytearray(), bytearray(), bytearray(), bytearray()]
    esc_vals = []
    for r in range(n_records - 1, -1, -1):
        meta, smp = recs[r]
        n = len(smp)
        if n > 1:
            p = Pred(smp[0])
            start = starts[r]
            coded = n - 1
            res = [0] * coded
            overflow = []
            for i in range(1, n):
                ctx = p.ctx16()
                ri = p.update(smp[i])
                packed = i32((ri << 4) | ctx)
                if -2047 <= ri <= 2047:
                    res[i - 1] = packed
                else:
                    res[i - 1] = -32768
                    overflow.append(u32(packed))
            ov = len(overflow)
            for i in range(coded - 1, -1, -1):
                v = res[i]
                if v == -32768:
                    ov -= 1
                    e = i32(overflow[ov])
                    ri = e >> 4
                    ctx = e & 15
                else:
                    ri = v >> 4
                    ctx = v & 15
                sym = (ri + RANS_HALF) if -RANS_HALF <= ri <= RANS_HALF else RANS_ESC
                idx = ctx * RANS_NSYM + sym
                f = freq[idx]
                c = cum[idx]
                lane = (start + i) & 3
                state = st[lane]
                x_max = 131072 * f
                while state >= x_max:
                    lanes[lane] += struct.pack("<H", state & 0xFFFF)
                    state >>= 16
                q = (state * recip[f]) >> 32
                prod = q * f
                qq = q
                if prod > state:
                    qq -= 1
                    prod -= f
                rem = state - prod
                new_state = u32((qq << PROB_BITS) + rem + c)
                st[lane] = new_state
                if sym == RANS_ESC:
                    esc_vals.append(zigzag(ri))
    for l in range(4):
        out += struct.pack("<I", len(lanes[l]))
    for l in range(4):
        out += struct.pack("<I", st[l])
    for l in range(4):
        out += lanes[l]
    if not esc_vals:
        out += struct.pack("<I", 0)
    else:
        esc_vals.reverse()
        ew = BitWriter()
        for v in esc_vals:
            ew.write_bits(v, 17)
        ebits = ew.finish()
        out += struct.pack("<I", len(ebits))
        out += ebits
    return bytes(out)


def rice_encode_body(raw, ktab):
    """ktab: list of 32 k values (0..16). Returns payload bytes."""
    prefix, has_header, recs = write_prefix(raw, 0, 32)
    out = bytearray(prefix)
    out += bytes(ktab)
    w = BitWriter()
    for meta, smp in recs:
        n = len(smp)
        if n > 0:
            p = Pred(smp[0])
            for i in range(1, n):
                ctx = p.ctx32()
                k = ktab[ctx]
                ri = p.update(smp[i])
                u = zigzag(ri)
                q = u >> k
                if q >= RICE_ESC:
                    w.write_unary(RICE_ESC)
                    w.write_bits(u, RICE_ESC_BITS)
                else:
                    w.write_unary(q)
                    w.write_bits(u & ((1 << k) - 1), k)
    out += w.finish()
    return bytes(out)
