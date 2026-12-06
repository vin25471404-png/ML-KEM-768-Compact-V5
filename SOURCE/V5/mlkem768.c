#include "mlkem768.h"

#if defined(MLKEM768_TEST_API) && MLKEM768_TEST_API
#include "mlkem768_testonly.h"
#endif

#include <string.h>

enum { N = 256, Q = 3329, K = 3, PACKED = 384, U_BYTES = 320 };
enum { SECRET = K * PACKED, HASH = SECRET + MLKEM768_EK_BYTES };

typedef uint16_t poly[N];

typedef struct {
    uint64_t lane[25];
    unsigned pos;
    unsigned rate;
} sponge;

typedef struct {
    poly acc, temp;
    sponge xof;
} workspace;

/* FIPS 203 NTT roots in 7-bit bit-reversed exponent order. */
static const uint16_t roots[128] = {
    1, 1729, 2580, 3289, 2642, 630, 1897, 848, 1062, 1919, 193, 797,
    2786, 3260, 569, 1746, 296, 2447, 1339, 1476, 3046, 56, 2240, 1333,
    1426, 2094, 535, 2882, 2393, 2879, 1974, 821, 289, 331, 3253, 1756,
    1197, 2304, 2277, 2055, 650, 1977, 2513, 632, 2865, 33, 1320, 1915,
    2319, 1435, 807, 452, 1438, 2868, 1534, 2402, 2647, 2617, 1481, 648,
    2474, 3110, 1227, 910, 17, 2761, 583, 2649, 1637, 723, 2288, 1100,
    1409, 2662, 3281, 233, 756, 2156, 3015, 3050, 1703, 1651, 2789, 1789,
    1847, 952, 1461, 2687, 939, 2308, 2437, 2388, 733, 2337, 268, 641,
    1584, 2298, 2037, 3220, 375, 2549, 2090, 1645, 1063, 319, 2773, 757,
    2099, 561, 2466, 2594, 2804, 1092, 403, 1026, 1143, 2150, 2775, 886,
    1722, 1212, 1874, 1029, 2110, 2935, 885, 2154,
};

/* Keep the low byte; encode bits 15, 31 and 63 in bits 8, 9 and 10. */
static const uint16_t rc[24] = {
    0x001, 0x182, 0x58a, 0x700, 0x18b, 0x201, 0x781, 0x509,
    0x08a, 0x088, 0x309, 0x20a, 0x38b, 0x48b, 0x589, 0x503,
    0x502, 0x480, 0x10a, 0x60a, 0x781, 0x580, 0x201, 0x708,
};

/* Keep one copy of each erasure loop in the linked firmware. */
#if defined(__GNUC__) || defined(__clang__)
#define MLKEM_NOINLINE __attribute__((noinline))
#define MLKEM_INLINE inline __attribute__((always_inline))
#else
#define MLKEM_NOINLINE
#define MLKEM_INLINE inline
#endif

static MLKEM_NOINLINE void wipe(void *memory, size_t length)
{
    volatile uint8_t *p = memory;
    while (length-- != 0)
        *p++ = 0;
}

static MLKEM_NOINLINE void wipe_lanes(uint64_t *lane, unsigned count)
{
    volatile uint64_t *p = lane;
    while (count-- != 0)
        *p++ = 0;
}

/* Fixed theta/rho/pi indices let RV32 use constant shifts. Chi also
 * builds the five column parities required by the next round. */
static void keccak(uint64_t a[25])
{
    uint64_t parity[5], temp[25];
    for (unsigned x = 0; x < 5; ++x)
        parity[x] = a[x] ^ a[x+5] ^ a[x+10] ^ a[x+15] ^ a[x+20];
    for (unsigned round = 0; round < 24; ++round) {

        {
            const uint64_t k = parity[1];
            const uint64_t d = parity[4] ^ ((k << 1) | (k >> 63));
            const uint64_t v0 = a[0] ^ d;
            temp[0] = v0;
            const uint64_t v1 = a[5] ^ d;
            temp[16] = (v1 << 36) | (v1 >> 28);
            const uint64_t v2 = a[10] ^ d;
            temp[7] = (v2 << 3) | (v2 >> 61);
            const uint64_t v3 = a[15] ^ d;
            temp[23] = (v3 << 41) | (v3 >> 23);
            const uint64_t v4 = a[20] ^ d;
            temp[14] = (v4 << 18) | (v4 >> 46);
        }
        {
            const uint64_t k = parity[2];
            const uint64_t d = parity[0] ^ ((k << 1) | (k >> 63));
            const uint64_t v0 = a[1] ^ d;
            temp[10] = (v0 << 1) | (v0 >> 63);
            const uint64_t v1 = a[6] ^ d;
            temp[1] = (v1 << 44) | (v1 >> 20);
            const uint64_t v2 = a[11] ^ d;
            temp[17] = (v2 << 10) | (v2 >> 54);
            const uint64_t v3 = a[16] ^ d;
            temp[8] = (v3 << 45) | (v3 >> 19);
            const uint64_t v4 = a[21] ^ d;
            temp[24] = (v4 << 2) | (v4 >> 62);
        }
        {
            const uint64_t k = parity[3];
            const uint64_t d = parity[1] ^ ((k << 1) | (k >> 63));
            const uint64_t v0 = a[2] ^ d;
            temp[20] = (v0 << 62) | (v0 >> 2);
            const uint64_t v1 = a[7] ^ d;
            temp[11] = (v1 << 6) | (v1 >> 58);
            const uint64_t v2 = a[12] ^ d;
            temp[2] = (v2 << 43) | (v2 >> 21);
            const uint64_t v3 = a[17] ^ d;
            temp[18] = (v3 << 15) | (v3 >> 49);
            const uint64_t v4 = a[22] ^ d;
            temp[9] = (v4 << 61) | (v4 >> 3);
        }
        {
            const uint64_t k = parity[4];
            const uint64_t d = parity[2] ^ ((k << 1) | (k >> 63));
            const uint64_t v0 = a[3] ^ d;
            temp[5] = (v0 << 28) | (v0 >> 36);
            const uint64_t v1 = a[8] ^ d;
            temp[21] = (v1 << 55) | (v1 >> 9);
            const uint64_t v2 = a[13] ^ d;
            temp[12] = (v2 << 25) | (v2 >> 39);
            const uint64_t v3 = a[18] ^ d;
            temp[3] = (v3 << 21) | (v3 >> 43);
            const uint64_t v4 = a[23] ^ d;
            temp[19] = (v4 << 56) | (v4 >> 8);
        }
        {
            const uint64_t k = parity[0];
            const uint64_t d = parity[3] ^ ((k << 1) | (k >> 63));
            const uint64_t v0 = a[4] ^ d;
            temp[15] = (v0 << 27) | (v0 >> 37);
            const uint64_t v1 = a[9] ^ d;
            temp[6] = (v1 << 20) | (v1 >> 44);
            const uint64_t v2 = a[14] ^ d;
            temp[22] = (v2 << 39) | (v2 >> 25);
            const uint64_t v3 = a[19] ^ d;
            temp[13] = (v3 << 8) | (v3 >> 56);
            const uint64_t v4 = a[24] ^ d;
            temp[4] = (v4 << 14) | (v4 >> 50);
        }
        uint64_t c0 = 0, c1 = 0, c2 = 0, c3 = 0, c4 = 0;
        for (unsigned y = 0; y < 25; y += 5) {
            uint64_t p = temp[y], q = temp[y+1], r = temp[y+2], s = temp[y+3], t = temp[y+4];
            a[y] = p ^ (~q & r);
            c0 ^= a[y];
            a[y+1] = q ^ (~r & s);
            c1 ^= a[y+1];
            a[y+2] = r ^ (~s & t);
            c2 ^= a[y+2];
            a[y+3] = s ^ (~t & p);
            c3 ^= a[y+3];
            a[y+4] = t ^ (~p & q);
            c4 ^= a[y+4];
        }
        parity[0] = c0;
        parity[1] = c1;
        parity[2] = c2;
        parity[3] = c3;
        parity[4] = c4;
        uint32_t r = rc[round];
        uint32_t low = (r & 255u) | ((r & 0x100u) << 7) | ((r & 0x200u) << 22);
        uint64_t constant = (uint64_t)low | ((uint64_t)(r & 0x400u) << 53);
        a[0] ^= constant;
        parity[0] ^= constant;
    }
    wipe_lanes(parity, sizeof parity / sizeof *parity);
    wipe_lanes(temp, sizeof temp / sizeof *temp);
}

static unsigned lane_byte(unsigned pos)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return pos ^ 7u;
#else
    return pos;
#endif
}

static void sponge_start(sponge *s, unsigned rate)
{
    memset(s->lane, 0, sizeof s->lane);
    s->rate = rate;
    s->pos = 0;
}

static void absorb(sponge *s, const uint8_t *src, size_t n)
{
    uint8_t *bytes = (uint8_t *)s->lane;
    while (n != 0) {
        unsigned pos = s->pos;
        size_t count = s->rate - pos;
        if (count > n)
            count = n;
        for (size_t i = 0; i < count; ++i)
            bytes[lane_byte(pos + (unsigned)i)] ^= src[i];
        s->pos += (unsigned)count;
        src += count;
        n -= count;
        if (s->pos == s->rate) {
            keccak(s->lane);
            s->pos = 0;
        }
    }
}

static void finish(sponge *s, uint8_t domain)
{
    uint8_t *bytes = (uint8_t *)s->lane;
    bytes[lane_byte(s->pos)] ^= domain;
    bytes[lane_byte(s->rate - 1)] ^= 0x80;
    s->pos = s->rate;
}

/* Both sampler prefixes (33 or 34 bytes) fit in one unpermuted block. */
static void seed_xof(sponge *s, unsigned rate, const uint8_t seed[32],
                     const uint8_t *suffix, unsigned count)
{
    sponge_start(s, rate);
    uint8_t *bytes = (uint8_t *)s->lane;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    for (unsigned i = 0; i < 32; ++i)
        bytes[lane_byte(i)] = seed[i];
    for (unsigned i = 0; i < count; ++i)
        bytes[lane_byte(32 + i)] = suffix[i];
#else
    memcpy(bytes, seed, 32);
    memcpy(bytes + 32, suffix, count);
#endif
    s->pos = 32 + count;
    finish(s, 0x1f);
}

/* SHA3-256, SHA3-512 and SHAKE256 use the same sponge code. */
static void hash(sponge *s, unsigned rate, uint8_t domain, uint8_t *out,
                 size_t out_n, const uint8_t *a, size_t na,
                 const uint8_t *b, size_t nb)
{
    sponge_start(s, rate);
    absorb(s, a, na);
    absorb(s, b, nb);
    finish(s, domain);
    while (out_n != 0) {
        keccak(s->lane);
        size_t count = out_n < rate ? out_n : rate;
        const uint8_t *block = (const uint8_t *)s->lane;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        for (unsigned i = 0; i < count; ++i)
            out[i] = block[lane_byte(i)];
#else
        memcpy(out, block, count);
#endif
        out += count;
        out_n -= count;
    }
}

/* Exact bounded division: M=ceil(2^40/Q), M*Q-2^40=3177.
 * For any x up to 346084868, x*3177 < 2^40 guarantees that the floor
 * below equals floor(x/Q). Only unsigned inputs within this bound are used. */
static MLKEM_INLINE uint32_t quotient(uint32_t x)
{
    return (uint32_t)(((uint64_t)x * 330282857u) >> 40);
}

/* Prevent optimizers from turning a secret all-zero/all-one mask into a
 * conditional branch. Recheck generated code for each target and compiler. */
static uint32_t opaque_mask(uint32_t mask)
{
#if defined(__GNUC__) || defined(__clang__)
    __asm__("" : "+r"(mask));
    return mask;
#else
    volatile uint32_t value = mask;
    return value;
#endif
}

/* For inputs in [0, 2Q). */
static MLKEM_INLINE uint16_t subtract_q(uint32_t x)
{
    uint32_t t = x - Q;
    return (uint16_t)(t + (Q & opaque_mask(0u - (t >> 31))));
}

static MLKEM_INLINE uint16_t reduce(uint32_t x)
{
    return (uint16_t)(x - quotient(x) * Q);
}

static void transform(poly p, int inverse)
{
    if (!inverse) {
        unsigned root = 1;
        for (unsigned len = N/2; len >= 2; len /= 2) {
            for (unsigned start = 0; start < N; start += 2*len) {
                uint32_t z = roots[root++];
                for (unsigned i = start; i < start+len; ++i) {
                    uint32_t a = p[i];
                    uint32_t t = reduce(z * p[i+len]);
                    /* Before stage k (zero-based), a < (k+1)*Q. After seven
                     * stages all values are < 8*Q, fitting uint16_t. The
                     * multiplication above is bounded by 8*Q*(Q-1). */
                    p[i] = (uint16_t)(a + t);
                    p[i+len] = (uint16_t)(Q + a - t);
                }
            }
        }
        for (unsigned i = 0; i < N; ++i)
            p[i] = reduce(p[i]);
        return;
    }
    unsigned root = 127;
    for (unsigned len = 2; len <= N/2; len *= 2) {
        for (unsigned start = 0; start < N; start += 2*len) {
            uint32_t z = roots[root--];
            for (unsigned i = start; i < start+len; ++i) {
                uint32_t a = p[i], b = p[i+len];
                p[i] = subtract_q(a + b);
                p[i+len] = reduce(z * (Q + b - a));
            }
        }
    }
    for (unsigned i = 0; i < N; ++i)
        p[i] = reduce(3303u * p[i]); /* 128^(-1) mod Q */
}

static void sample_noise(sponge *s, poly p, const uint8_t seed[32], uint8_t nonce, int add)
{
    seed_xof(s, 136, seed, &nonce, 1);
    /* ML-KEM-768 consumes 128 SHAKE256 bytes for eta=2, all in one rate block. */
    keccak(s->lane);
    const uint8_t *samples = (const uint8_t *)s->lane;
    for (unsigned i = 0; i < N; i += 2) {
        unsigned b = samples[lane_byte(i / 2)];
        unsigned counts = (b & 0x55u) + ((b >> 1) & 0x55u);
        uint16_t a = subtract_q(Q + (counts & 3u) - ((counts >> 2) & 3u));
        uint16_t b2 = subtract_q(Q + ((counts >> 4) & 3u) - (counts >> 6));
        if (add) {
            a = subtract_q((uint32_t)p[i] + a);
            b2 = subtract_q((uint32_t)p[i+1] + b2);
        }
        p[i] = a;
        p[i+1] = b2;
    }
}

static void noise(sponge *s, poly p, const uint8_t seed[32], uint8_t nonce)
{
    sample_noise(s, p, seed, nonce, 0);
}

typedef struct { uint16_t a, b; } pair;

static pair unpack12(const uint8_t *p)
{
    pair r = { (uint16_t)(p[0] | ((p[1] & 15u) << 8)),
               (uint16_t)((p[1] >> 4) | ((unsigned)p[2] << 4)) };
    return r;
}

static void pair_mac(uint16_t dst[2], pair a, pair b, unsigned i)
{
    uint32_t z = roots[64 + i/4];
    if ((i & 2u) != 0)
        z = Q - z;
    uint32_t aa = a.a, ab = a.b, ba = b.a, bb = b.b;
    dst[0] = reduce(dst[0] + aa*ba + z*reduce(ab*bb));
    dst[1] = reduce(dst[1] + aa*bb + ab*ba);
}

/* y,x are FIPS 203's two SampleNTT suffix bytes in their encoded order. */
static void matrix_mac(workspace *w, const uint8_t rho[32],
                       uint8_t y, uint8_t x, const uint8_t *packed, const uint16_t *vec)
{
    uint8_t suffix[2] = { y, x };
    seed_xof(&w->xof, 168, rho, suffix, 2);

    /* Only public matrix coefficients and the public rho affect indices. */
    /* Consume pairs as accepted, carrying one coefficient across SHAKE blocks. */
    uint16_t previous = 0;
    unsigned count = 0;
    while (count < N) {
        keccak(w->xof.lane);
        const uint8_t *block = (const uint8_t *)w->xof.lane;
        for (unsigned pos = 0; pos < 168 && count < N; pos += 3) {
            unsigned mid = block[lane_byte(pos + 1)];
            unsigned candidates = block[lane_byte(pos)] | (mid << 8)
                                | ((unsigned)block[lane_byte(pos + 2)] << 16);
            for (unsigned half = 0; half < 2 && count < N; ++half) {
                uint16_t value = candidates & 4095u;
                candidates >>= 12;
                if (value >= Q)
                    continue;
                if (count & 1u) {
                    unsigned i = count - 1;
                    pair rhs = packed ? unpack12(packed + 3*i/2) : (pair){vec[i], vec[i+1]};
                    pair_mac(w->acc + i, (pair){previous, value}, rhs, i);
                } else {
                    previous = value;
                }
                ++count;
            }
        }
    }
}

static void packed_mac(workspace *w, const uint8_t *packed, const poly vec)
{
    for (unsigned i = 0; i < N; i += 2) {
        pair b = { vec[i], vec[i+1] };
        pair_mac(w->acc + i, unpack12(packed + 3*i/2), b, i);
    }
}

/* Keys encode two 12-bit canonical coefficients in three bytes. */
static void pack_key(uint8_t out[PACKED], const poly p)
{
    for (unsigned i = 0; i < N; i += 2, out += 3) {
        unsigned a = p[i], b = p[i+1];
        out[0] = (uint8_t)a;
        out[1] = (uint8_t)((a >> 8) | (b << 4));
        out[2] = (uint8_t)(b >> 4);
    }
}

/* Write compressed coefficients, or compare them during re-encryption. */
static unsigned pack(uint8_t *out, const uint8_t *expected, const poly p,
                     unsigned width)
{
    uint32_t pending = 0;
    unsigned used = 0, diff = 0;
    uint32_t mask = (1u << width) - 1u;
    for (unsigned i = 0; i < N; ++i) {
        uint32_t v = p[i];
        v = quotient((v << width) + Q/2) & mask;
        pending |= v << used;
        used += width;
        while (used >= 8) {
            uint8_t b = (uint8_t)pending;
            if (expected)
                diff |= b ^ *expected++;
            else
                *out++ = b;
            pending >>= 8;
            used -= 8;
        }
    }
    return diff;
}

static void decompress(poly p, const uint8_t *in, unsigned width)
{
    uint32_t pending = 0, mask = (1u << width) - 1u;
    unsigned used = 0;
    for (unsigned i = 0; i < N; ++i) {
        while (used < width) {
            pending |= (uint32_t)*in++ << used;
            used += 8;
        }
        p[i] = (uint16_t)(((pending & mask) * Q + (mask + 1)/2) >> width);
        pending >>= width;
        used -= width;
    }
}

static unsigned difference(const uint8_t *a, const uint8_t *b, size_t n)
{
    unsigned diff = 0;
    for (size_t i = 0; i < n; ++i)
        diff |= a[i] ^ b[i];
    return diff;
}

int mlkem768_check_ek(const uint8_t ek[MLKEM768_EK_BYTES])
{
    if (!ek)
        return MLKEM768_INVALID_ARGUMENT;
    unsigned invalid = 0;
    for (unsigned i = 0; i < SECRET; i += 3) {
        pair p = unpack12(ek + i);
        invalid |= (p.a >= Q) | (p.b >= Q);
    }
    return invalid ? MLKEM768_INVALID_KEY : MLKEM768_OK;
}

static int check_dk(sponge *s, uint8_t digest[32], const uint8_t *dk)
{
    hash(s, 136, 0x06, digest, 32, dk + SECRET, MLKEM768_EK_BYTES, NULL, 0);
    return difference(digest, dk + HASH, 32) ? MLKEM768_INVALID_KEY : MLKEM768_OK;
}

int mlkem768_check_dk(const uint8_t dk[MLKEM768_DK_BYTES])
{
    if (!dk)
        return MLKEM768_INVALID_ARGUMENT;
    sponge s;
    uint8_t digest[32];
    int status = check_dk(&s, digest, dk);
    wipe(&s, sizeof s);
    wipe(digest, sizeof digest);
    return status;
}

static void derive_keypair(uint8_t ek[MLKEM768_EK_BYTES], uint8_t dk[MLKEM768_DK_BYTES],
                           const uint8_t dz[64])
{
    workspace w;
    uint8_t seeds[64], k = K;
    hash(&w.xof, 72, 0x06, seeds, sizeof seeds, dz, 32, &k, 1);

    for (uint8_t j = 0; j < K; ++j) {
        noise(&w.xof, w.temp, seeds+32, j);
        transform(w.temp, 0);
        pack_key(dk + j*PACKED, w.temp);
    }

    for (uint8_t i = 0; i < K; ++i) {
        /* Start from the error polynomial, then accumulate the three products. */
        noise(&w.xof, w.acc, seeds+32, K+i);
        transform(w.acc, 0);
        for (uint8_t j = 0; j < K; ++j)
            matrix_mac(&w, seeds, j, i, dk + j*PACKED, NULL);
        pack_key(ek + i*PACKED, w.acc);
    }

    memcpy(ek + SECRET, seeds, 32);
    memcpy(dk + SECRET, ek, MLKEM768_EK_BYTES);
    hash(&w.xof, 136, 0x06, dk + HASH, 32, ek, MLKEM768_EK_BYTES, NULL, 0);
    memcpy(dk + HASH + 32, dz + 32, 32);
    wipe(seeds, sizeof seeds);
    wipe(&w, sizeof w);
}

/* Reuse the three transformed ephemeral polynomials across all ciphertext rows. */
static unsigned encrypt(workspace *w, uint8_t *ct, const uint8_t *expected,
                        const uint8_t *ek, const uint8_t m[32],
                        const uint8_t coins[32])
{
    unsigned diff = 0;
    /* Alternating public row order retains the previous row's last vector. */
    for (uint8_t row = 0; row <= K; ++row) {
        memset(w->acc, 0, sizeof w->acc);
        for (uint8_t step = 0; step < K; ++step) {
            uint8_t j = (row & 1u) ? K-1-step : step;
            if (row == 0 || step != 0) {
                noise(&w->xof, w->temp, coins, j);
                transform(w->temp, 0);
            }
            if (row < K)
                matrix_mac(w, ek + SECRET, row, j, NULL, w->temp);
            else
                packed_mac(w, ek + j*PACKED, w->temp);
        }
        transform(w->acc, 1);
        sample_noise(&w->xof, w->acc, coins, K+row, 1);
        if (row == K) {
            for (unsigned i = 0; i < N; ++i) {
                uint32_t bit = (m[i/8] >> (i%8)) & 1u;
                w->acc[i] = subtract_q(w->acc[i] + 1665u * bit);
            }
        }
        size_t offset = row * U_BYTES;
        diff |= pack(ct ? ct + offset : NULL,
                     expected ? expected + offset : NULL,
                     w->acc, row < K ? 10 : 4);
    }
    return diff;
}

static void encaps_validated(uint8_t ct[MLKEM768_CT_BYTES], uint8_t ss[32],
                             const uint8_t ek[MLKEM768_EK_BYTES], const uint8_t m[32])
{
    workspace w;
    uint8_t g[64];
    hash(&w.xof, 136, 0x06, g, 32, ek, MLKEM768_EK_BYTES, NULL, 0);
    hash(&w.xof, 72, 0x06, g, sizeof g, m, 32, g, 32);
    encrypt(&w, ct, NULL, ek, m, g+32);
    memcpy(ss, g, 32);
    wipe(g, sizeof g);
    wipe(&w, sizeof w);
}

#if defined(MLKEM768_TEST_API) && MLKEM768_TEST_API
void mlkem768_keygen_from_seed(uint8_t ek[MLKEM768_EK_BYTES], uint8_t dk[MLKEM768_DK_BYTES],
                              const uint8_t dz[64])
{
    derive_keypair(ek, dk, dz);
}

int mlkem768_encaps_with_coins(uint8_t ct[MLKEM768_CT_BYTES], uint8_t ss[32],
                              const uint8_t ek[MLKEM768_EK_BYTES], const uint8_t m[32])
{
    if (!ct || !ss || !ek || !m)
        return MLKEM768_INVALID_ARGUMENT;
    if (mlkem768_check_ek(ek) != MLKEM768_OK)
        return MLKEM768_INVALID_KEY;
    encaps_validated(ct, ss, ek, m);
    return MLKEM768_OK;
}
#endif

int mlkem768_decaps(uint8_t ss[32], const uint8_t ct[MLKEM768_CT_BYTES],
                    const uint8_t dk[MLKEM768_DK_BYTES])
{
    if (!ss || !ct || !dk)
        return MLKEM768_INVALID_ARGUMENT;
    workspace w;
    uint8_t m[32], g[64];
    if (check_dk(&w.xof, g, dk) != MLKEM768_OK) {
        wipe(&w.xof, sizeof w.xof);
        wipe(g, sizeof g);
        return MLKEM768_INVALID_KEY;
    }

    memset(w.acc, 0, sizeof w.acc);
    for (unsigned i = 0; i < K; ++i) {
        decompress(w.temp, ct + i*U_BYTES, 10);
        transform(w.temp, 0);
        packed_mac(&w, dk + i*PACKED, w.temp);
    }
    transform(w.acc, 1);
    decompress(w.temp, ct + K*U_BYTES, 4);
    for (unsigned i = 0; i < N; ++i)
        w.acc[i] = subtract_q(Q + (uint32_t)w.temp[i] - w.acc[i]);
    pack(m, NULL, w.acc, 1);

    hash(&w.xof, 72, 0x06, g, sizeof g, m, 32, dk + HASH, 32);
    unsigned diff = encrypt(&w, NULL, ct, dk + SECRET, m, g+32);
    hash(&w.xof, 136, 0x1f, ss, 32, dk + HASH + 32, 32, ct, MLKEM768_CT_BYTES);
    /* Select K only when every byte matched; compute J unconditionally. */
    unsigned mask = opaque_mask(((diff - 1u) >> 8) & 255u);
    for (unsigned i = 0; i < 32; ++i)
        ss[i] ^= (uint8_t)(mask & (ss[i] ^ g[i]));

    wipe(g, sizeof g);
    wipe(m, sizeof m);
    wipe(&w, sizeof w);
    return MLKEM768_OK;
}

int mlkem768_keygen(uint8_t ek[MLKEM768_EK_BYTES], uint8_t dk[MLKEM768_DK_BYTES],
                    mlkem768_rng rng, void *rng_context)
{
    if (!ek || !dk || !rng)
        return MLKEM768_INVALID_ARGUMENT;
    uint8_t dz[64];
    int status = rng(rng_context, dz, sizeof dz);
    if (status == 0)
        derive_keypair(ek, dk, dz);
    wipe(dz, sizeof dz);
    return status == 0 ? MLKEM768_OK : MLKEM768_RNG_FAILED;
}

int mlkem768_encaps(uint8_t ct[MLKEM768_CT_BYTES], uint8_t ss[32],
                    const uint8_t ek[MLKEM768_EK_BYTES], mlkem768_rng rng,
                    void *rng_context)
{
    if (!ct || !ss || !ek || !rng)
        return MLKEM768_INVALID_ARGUMENT;
    if (mlkem768_check_ek(ek) != MLKEM768_OK)
        return MLKEM768_INVALID_KEY;
    uint8_t m[32];
    int status = rng(rng_context, m, sizeof m);
    if (status == 0)
        encaps_validated(ct, ss, ek, m);
    wipe(m, sizeof m);
    return status == 0 ? MLKEM768_OK : MLKEM768_RNG_FAILED;
}
