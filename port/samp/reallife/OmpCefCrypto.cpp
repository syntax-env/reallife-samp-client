#include "OmpCefCrypto.h"

#include <algorithm>
#include <cstring>
#include <random>

#if defined(__APPLE__)
#include <stdlib.h>
#include <Security/Security.h>
#endif

namespace zonaapple { namespace ompcef {
namespace {

using i64 = int64_t;
using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using gf = i64[16];

// ---------------------------------------------------------------------------
// X25519 (RFC 7748) — TweetNaCl GF(2^255 - 19) constant-time implementation
// ---------------------------------------------------------------------------

static const gf kGf0 = {0};
static const gf kGf1 = {1};
static const gf k121665 = {0xDB41, 1};

static void set25519(gf r, const gf a) {
    for (int i = 0; i < 16; ++i) r[i] = a[i];
}

static void car25519(gf o) {
    for (int i = 0; i < 16; ++i) {
        o[i] += (1LL << 16);
        i64 c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= c << 16;
    }
}

static void sel25519(gf p, gf q, int b) {
    i64 c = ~(i64)(b - 1);
    for (int i = 0; i < 16; ++i) {
        i64 t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

static void pack25519(u8* o, const gf n) {
    gf m, t;
    for (int i = 0; i < 16; ++i) t[i] = n[i];
    car25519(t);
    car25519(t);
    car25519(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xFFED;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xFFFF - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xFFFF;
        }
        m[15] = t[15] - 0x7FFF - ((m[14] >> 16) & 1);
        int b = (int)((m[15] >> 16) & 1);
        m[14] &= 0xFFFF;
        sel25519(t, m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) {
        o[2 * i] = (u8)(t[i] & 0xFF);
        o[2 * i + 1] = (u8)(t[i] >> 8);
    }
}

static void unpack25519(gf o, const u8* n) {
    for (int i = 0; i < 16; ++i) {
        o[i] = (i64)n[2 * i] + ((i64)n[2 * i + 1] << 8);
    }
    o[15] &= 0x7FFF;
}

static void gfAdd(gf o, const gf a, const gf b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i];
}

static void gfSub(gf o, const gf a, const gf b) {
    for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i];
}

static void gfMul(gf o, const gf a, const gf b) {
    i64 t[31] = {0};
    for (int i = 0; i < 16; ++i) {
        for (int j = 0; j < 16; ++j) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (int i = 0; i < 15; ++i) {
        t[i] += 38 * t[i + 16];
    }
    for (int i = 0; i < 16; ++i) o[i] = t[i];
    car25519(o);
    car25519(o);
}

static void gfSqr(gf o, const gf a) {
    gfMul(o, a, a);
}

static void inv25519(gf o, const gf i) {
    gf c;
    set25519(c, i);
    for (int a = 253; a >= 0; --a) {
        gfSqr(c, c);
        if (a != 2 && a != 4) gfMul(c, c, i);
    }
    set25519(o, c);
}

// ---------------------------------------------------------------------------
// BLAKE2b-512 (RFC 7693)
// ---------------------------------------------------------------------------

static const u64 kBlake2bIV[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
    0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const u8 kBlake2bSigma[10][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
    {14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3},
    {11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4},
    {7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8},
    {9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13},
    {2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9},
    {12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11},
    {13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10},
    {6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5},
    {10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0}
};

static inline u64 rotr64(u64 x, int n) {
    return (x >> n) | (x << (64 - n));
}

static inline u64 load64Le(const u8* p) {
    return (u64)p[0] | ((u64)p[1] << 8) | ((u64)p[2] << 16) | ((u64)p[3] << 24) |
           ((u64)p[4] << 32) | ((u64)p[5] << 40) | ((u64)p[6] << 48) | ((u64)p[7] << 56);
}

static inline void store64Le(u8* p, u64 v) {
    for (int i = 0; i < 8; ++i) p[i] = (u8)(v >> (8 * i));
}

static inline void blake2bG(u64 v[16], int a, int b, int c, int d, u64 x, u64 y) {
    v[a] = v[a] + v[b] + x;
    v[d] = rotr64(v[d] ^ v[a], 32);
    v[c] = v[c] + v[d];
    v[b] = rotr64(v[b] ^ v[c], 24);
    v[a] = v[a] + v[b] + y;
    v[d] = rotr64(v[d] ^ v[a], 16);
    v[c] = v[c] + v[d];
    v[b] = rotr64(v[b] ^ v[c], 63);
}

static void blake2bCompress(u64 h[8], const u8 block[128], u64 counter, bool last) {
    u64 m[16];
    for (int i = 0; i < 16; ++i) m[i] = load64Le(block + i * 8);
    u64 v[16];
    for (int i = 0; i < 8; ++i) v[i] = h[i];
    for (int i = 0; i < 8; ++i) v[i + 8] = kBlake2bIV[i];
    v[12] ^= counter;
    if (last) v[14] = ~v[14];

    for (int r = 0; r < 12; ++r) {
        const u8* s = kBlake2bSigma[r % 10];
        blake2bG(v, 0, 4, 8, 12, m[s[0]], m[s[1]]);
        blake2bG(v, 1, 5, 9, 13, m[s[2]], m[s[3]]);
        blake2bG(v, 2, 6, 10, 14, m[s[4]], m[s[5]]);
        blake2bG(v, 3, 7, 11, 15, m[s[6]], m[s[7]]);
        blake2bG(v, 0, 5, 10, 15, m[s[8]], m[s[9]]);
        blake2bG(v, 1, 6, 11, 12, m[s[10]], m[s[11]]);
        blake2bG(v, 2, 7, 8, 13, m[s[12]], m[s[13]]);
        blake2bG(v, 3, 4, 9, 14, m[s[14]], m[s[15]]);
    }
    for (int i = 0; i < 8; ++i) h[i] ^= v[i] ^ v[i + 8];
}

// ---------------------------------------------------------------------------
// HSalsa20 / Salsa20
// ---------------------------------------------------------------------------

static inline u32 load32Le(const u8* p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static inline void store32Le(u8* p, u32 v) {
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

static inline u32 rotl32(u32 x, int n) {
    return (x << n) | (x >> (32 - n));
}

static inline void salsaQr(u32 x[16], int a, int b, int c, int d) {
    x[b] ^= rotl32(x[a] + x[d], 7);
    x[c] ^= rotl32(x[b] + x[a], 9);
    x[d] ^= rotl32(x[c] + x[b], 13);
    x[a] ^= rotl32(x[d] + x[c], 18);
}

static void salsaCore(u32 out[16], const u32 in[16]) {
    for (int i = 0; i < 16; ++i) out[i] = in[i];
    for (int r = 0; r < 10; ++r) {
        salsaQr(out, 0, 4, 8, 12);
        salsaQr(out, 5, 9, 13, 1);
        salsaQr(out, 10, 14, 2, 6);
        salsaQr(out, 15, 3, 7, 11);
        salsaQr(out, 0, 1, 2, 3);
        salsaQr(out, 5, 6, 7, 4);
        salsaQr(out, 10, 11, 8, 9);
        salsaQr(out, 15, 12, 13, 14);
    }
}

static constexpr u32 kSalsaC0 = 0x61707865u;
static constexpr u32 kSalsaC1 = 0x3320646eu;
static constexpr u32 kSalsaC2 = 0x79622d32u;
static constexpr u32 kSalsaC3 = 0x6b206574u;

static void hsalsa20(u8 subkey[32], const u8 key32[32], const u8 nonce16[16]) {
    u32 st[16] = {
        kSalsaC0,
        load32Le(key32 + 0), load32Le(key32 + 4), load32Le(key32 + 8), load32Le(key32 + 12),
        kSalsaC1,
        load32Le(nonce16 + 0), load32Le(nonce16 + 4), load32Le(nonce16 + 8), load32Le(nonce16 + 12),
        kSalsaC2,
        load32Le(key32 + 16), load32Le(key32 + 20), load32Le(key32 + 24), load32Le(key32 + 28),
        kSalsaC3
    };
    u32 out[16];
    salsaCore(out, st);
    static const int order[8] = {0, 5, 10, 15, 6, 7, 8, 9};
    for (int i = 0; i < 8; ++i) store32Le(subkey + i * 4, out[order[i]]);
}

static void salsa20Stream(u8* out, size_t len, const u8 key32[32], const u8 nonce8[8]) {
    u32 base[16] = {
        kSalsaC0,
        load32Le(key32 + 0), load32Le(key32 + 4), load32Le(key32 + 8), load32Le(key32 + 12),
        kSalsaC1,
        load32Le(nonce8 + 0), load32Le(nonce8 + 4),
        0, 0,
        kSalsaC2,
        load32Le(key32 + 16), load32Le(key32 + 20), load32Le(key32 + 24), load32Le(key32 + 28),
        kSalsaC3
    };
    u64 counter = 0;
    size_t produced = 0;
    while (produced < len) {
        u32 st[16];
        std::memcpy(st, base, sizeof(st));
        st[8] = (u32)(counter & 0xFFFFFFFFULL);
        st[9] = (u32)(counter >> 32);
        u32 core[16];
        salsaCore(core, st);
        u8 block[64];
        for (int i = 0; i < 16; ++i) store32Le(block + i * 4, core[i] + st[i]);
        const size_t take = std::min<size_t>(64, len - produced);
        std::memcpy(out + produced, block, take);
        produced += take;
        ++counter;
    }
}

// ---------------------------------------------------------------------------
// Poly1305 — TweetNaCl 17-byte radix-256 constant-time implementation
// ---------------------------------------------------------------------------

static const u32 kPolyMinusp[17] = {
    5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 252
};

static void polyAdd(u32 h[17], const u32 c[17]) {
    u32 u = 0;
    for (int j = 0; j < 17; ++j) {
        u += h[j] + c[j];
        h[j] = u & 255;
        u >>= 8;
    }
}

static void polySqueeze(u32 h[17]) {
    u32 u = 0;
    for (int j = 0; j < 16; ++j) {
        u += h[j];
        h[j] = u & 255;
        u >>= 8;
    }
    u += h[16];
    h[16] = u & 3;
    u = 5 * (u >> 2);
    for (int j = 0; j < 16; ++j) {
        u += h[j];
        h[j] = u & 255;
        u >>= 8;
    }
    u += h[16];
    h[16] = u;
}

static void polyFreeze(u32 h[17]) {
    u32 horig[17];
    for (int j = 0; j < 17; ++j) horig[j] = h[j];
    polyAdd(h, kPolyMinusp);
    u32 negative = (u32)(-(int32_t)(h[16] >> 7));
    for (int j = 0; j < 17; ++j) h[j] ^= negative & (horig[j] ^ h[j]);
}

static void polyMulmod(u32 h[17], const u32 r[17]) {
    u32 hr[17];
    for (int i = 0; i < 17; ++i) {
        u32 u = 0;
        for (int j = 0; j <= i; ++j) u += h[j] * r[i - j];
        for (int j = i + 1; j < 17; ++j) u += 320 * h[j] * r[i + 17 - j];
        hr[i] = u;
    }
    for (int i = 0; i < 17; ++i) h[i] = hr[i];
    polySqueeze(h);
}

static void poly1305(u8 out16[16], const u8* m, size_t n, const u8 k32[32]) {
    u32 r[17] = {0};
    u32 h[17] = {0};
    u32 c[17] = {0};

    r[0] = k32[0];
    r[1] = k32[1];
    r[2] = k32[2];
    r[3] = k32[3] & 15;
    r[4] = k32[4] & 252;
    r[5] = k32[5];
    r[6] = k32[6];
    r[7] = k32[7] & 15;
    r[8] = k32[8] & 252;
    r[9] = k32[9];
    r[10] = k32[10];
    r[11] = k32[11] & 15;
    r[12] = k32[12] & 252;
    r[13] = k32[13];
    r[14] = k32[14];
    r[15] = k32[15] & 15;
    r[16] = 0;

    while (n > 0) {
        std::memset(c, 0, sizeof(c));
        size_t j = 0;
        for (; j < 16 && j < n; ++j) c[j] = m[j];
        c[j] = 1;
        m += j;
        n -= j;
        polyAdd(h, c);
        polyMulmod(h, r);
    }
    polyFreeze(h);
    for (int j = 0; j < 16; ++j) c[j] = k32[j + 16];
    c[16] = 0;
    polyAdd(h, c);
    for (int j = 0; j < 16; ++j) out16[j] = (u8)h[j];
}

} // namespace

void randomBytes(uint8_t* buf, size_t len) {
    if (!buf || len == 0) return;
#if defined(__APPLE__)
    if (SecRandomCopyBytes(kSecRandomDefault, len, buf) != errSecSuccess) {
        arc4random_buf(buf, len);
    }
#else
    std::random_device rd;
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(rd() & 0xFF);
    }
#endif
}

bool x25519(uint8_t out32[32], const uint8_t scalar32[32], const uint8_t point32[32]) {
    u8 z[32];
    std::memcpy(z, scalar32, 32);
    z[0] &= 248;
    z[31] = (u8)((z[31] & 127) | 64);

    gf x, a, b, c, d, e, f;
    unpack25519(x, point32);
    set25519(a, kGf1);
    set25519(b, x);
    set25519(c, kGf0);
    set25519(d, kGf1);

    for (int i = 254; i >= 0; --i) {
        int r = (z[i >> 3] >> (i & 7)) & 1;
        sel25519(a, b, r);
        sel25519(c, d, r);
        gfAdd(e, a, c);
        gfSub(a, a, c);
        gfAdd(c, b, d);
        gfSub(b, b, d);
        gfSqr(d, e);
        gfSqr(f, a);
        gfMul(a, c, a);
        gfMul(c, b, e);
        gfAdd(e, a, c);
        gfSub(a, a, c);
        gfSqr(b, a);
        gfSub(c, d, f);
        gfMul(a, c, k121665);
        gfAdd(a, a, d);
        gfMul(c, c, a);
        gfMul(a, d, f);
        gfMul(d, b, x);
        gfSqr(b, e);
        sel25519(a, b, r);
        sel25519(c, d, r);
    }

    inv25519(c, c);
    gfMul(a, a, c);
    pack25519(out32, a);

    u8 acc = 0;
    for (int i = 0; i < 32; ++i) acc |= out32[i];
    return acc != 0;
}

void generateKeypair(uint8_t pk32[32], uint8_t sk32[32]) {
    static const u8 kBasePoint[32] = {9};
    randomBytes(sk32, 32);
    x25519(pk32, sk32, kBasePoint);
}

void blake2b512(uint8_t out64[64], const uint8_t* data, size_t len) {
    u64 h[8];
    for (int i = 0; i < 8; ++i) h[i] = kBlake2bIV[i];
    h[0] ^= 0x01010040ULL; // digest=64, key=0, fanout=1, depth=1

    size_t offset = 0;
    size_t remaining = len;
    while (remaining > 128) {
        blake2bCompress(h, data + offset, (u64)(offset + 128), false);
        offset += 128;
        remaining -= 128;
    }
    u8 last[128] = {0};
    if (remaining > 0) std::memcpy(last, data + offset, remaining);
    blake2bCompress(h, last, (u64)len, true);

    for (int i = 0; i < 8; ++i) store64Le(out64 + i * 8, h[i]);
}

bool kxClientSessionKeys(uint8_t rx32[32], uint8_t tx32[32],
                         const uint8_t clientPk32[32],
                         const uint8_t clientSk32[32],
                         const uint8_t serverPk32[32]) {
    u8 shared[32];
    if (!x25519(shared, clientSk32, serverPk32)) return false;
    u8 material[96];
    std::memcpy(material + 0, shared, 32);
    std::memcpy(material + 32, clientPk32, 32);
    std::memcpy(material + 64, serverPk32, 32);
    u8 hash[64];
    blake2b512(hash, material, sizeof(material));
    std::memcpy(rx32, hash + 0, 32);
    std::memcpy(tx32, hash + 32, 32);
    std::memset(shared, 0, sizeof(shared));
    std::memset(material, 0, sizeof(material));
    std::memset(hash, 0, sizeof(hash));
    return true;
}

std::vector<uint8_t> secretboxEncrypt(const uint8_t* plain, size_t plainLen,
                                      const uint8_t nonce24[24],
                                      const uint8_t key32[32]) {
    u8 subkey[32];
    hsalsa20(subkey, key32, nonce24);
    std::vector<u8> stream(32 + plainLen);
    salsa20Stream(stream.data(), stream.size(), subkey, nonce24 + 16);

    std::vector<u8> out(16 + plainLen);
    for (size_t i = 0; i < plainLen; ++i) {
        out[16 + i] = plain[i] ^ stream[32 + i];
    }
    poly1305(out.data(), out.data() + 16, plainLen, stream.data());
    std::memset(subkey, 0, sizeof(subkey));
    return out;
}

bool secretboxDecrypt(std::vector<uint8_t>& outPlain,
                      const uint8_t* boxed, size_t boxedLen,
                      const uint8_t nonce24[24],
                      const uint8_t key32[32]) {
    if (!boxed || boxedLen < 16) return false;
    const size_t bodyLen = boxedLen - 16;
    u8 subkey[32];
    hsalsa20(subkey, key32, nonce24);
    std::vector<u8> stream(32 + bodyLen);
    salsa20Stream(stream.data(), stream.size(), subkey, nonce24 + 16);

    u8 expectedTag[16];
    poly1305(expectedTag, boxed + 16, bodyLen, stream.data());
    u8 diff = 0;
    for (int i = 0; i < 16; ++i) diff |= (u8)(expectedTag[i] ^ boxed[i]);
    std::memset(subkey, 0, sizeof(subkey));
    if (diff != 0) return false;

    outPlain.resize(bodyLen);
    for (size_t i = 0; i < bodyLen; ++i) {
        outPlain[i] = boxed[16 + i] ^ stream[32 + i];
    }
    return true;
}

// ---------------------------------------------------------------------------
// Portable SHA-256 (FIPS 180-4)
// ---------------------------------------------------------------------------
void sha256(uint8_t out32[32], const uint8_t* data, size_t len) {
    static const u32 K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    u32 h[8] = {
        0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
        0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
    };
    auto rotr = [](u32 x, int n) -> u32 { return (x >> n) | (x << (32 - n)); };
    auto compress = [&](const u8 blk[64]) {
        u32 w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = ((u32)blk[i*4] << 24) | ((u32)blk[i*4+1] << 16) | ((u32)blk[i*4+2] << 8) | blk[i*4+3];
        }
        for (int i = 16; i < 64; ++i) {
            u32 s0 = rotr(w[i-15], 7) ^ rotr(w[i-15], 18) ^ (w[i-15] >> 3);
            u32 s1 = rotr(w[i-2], 17) ^ rotr(w[i-2], 19) ^ (w[i-2] >> 10);
            w[i] = w[i-16] + s0 + w[i-7] + s1;
        }
        u32 a=h[0], b=h[1], c=h[2], d=h[3], e=h[4], f=h[5], g=h[6], hh=h[7];
        for (int i = 0; i < 64; ++i) {
            u32 S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            u32 ch = (e & f) ^ ((~e) & g);
            u32 t1 = hh + S1 + ch + K[i] + w[i];
            u32 S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            u32 maj = (a & b) ^ (a & c) ^ (b & c);
            u32 t2 = S0 + maj;
            hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
        }
        h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
    };

    size_t pos = 0;
    while (pos + 64 <= len) {
        compress(data + pos);
        pos += 64;
    }
    u8 tail[128] = {};
    size_t rem = len - pos;
    if (rem > 0) std::memcpy(tail, data + pos, rem);
    tail[rem] = 0x80;
    size_t padLen = (rem < 56) ? 64 : 128;
    u64 bitLen = (u64)len * 8ULL;
    for (int i = 0; i < 8; ++i) tail[padLen - 1 - i] = (u8)((bitLen >> (i * 8)) & 0xFF);
    compress(tail);
    if (padLen == 128) compress(tail + 64);

    for (int i = 0; i < 8; ++i) {
        out32[i*4]   = (u8)(h[i] >> 24);
        out32[i*4+1] = (u8)(h[i] >> 16);
        out32[i*4+2] = (u8)(h[i] >> 8);
        out32[i*4+3] = (u8)(h[i]);
    }
}

std::string sha256Hex(const uint8_t* data, size_t len) {
    u8 d[32];
    sha256(d, data, len);
    static const char kHex[] = "0123456789abcdef";
    std::string out(64, '0');
    for (int i = 0; i < 32; ++i) {
        out[i*2] = kHex[(d[i] >> 4) & 0xF];
        out[i*2+1] = kHex[d[i] & 0xF];
    }
    return out;
}

// ---------------------------------------------------------------------------
// Portable AES-128/192/256-CBC Decrypt with PKCS#7 unpadding
// ---------------------------------------------------------------------------
namespace {
static const u8 kAesSbox[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};
static const u8 kAesInvSbox[256] = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d
};
static const u8 kRcon[11] = {0x00,0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36};
static inline u8 xtime(u8 x) { return (u8)((x << 1) ^ ((x & 0x80) ? 0x1b : 0x00)); }
static inline u8 gmul(u8 a, u8 b) {
    u8 p = 0;
    for (int i = 0; i < 8; ++i) {
        if (b & 1) p ^= a;
        a = xtime(a);
        b >>= 1;
    }
    return p;
}
} // namespace

bool aesCbcDecrypt(const uint8_t* ct, size_t ctLen,
                   const uint8_t* key, size_t keyLen,
                   const uint8_t iv[16],
                   std::vector<uint8_t>& outPlain) {
    if (!ct || ctLen == 0 || (ctLen % 16) != 0 || !key || !iv) return false;
    if (keyLen != 16 && keyLen != 24 && keyLen != 32) return false;

    int Nk = (int)(keyLen / 4);
    int Nr = Nk + 6;
    u8 rk[240];
    std::memcpy(rk, key, keyLen);
    int bytes = (int)keyLen;
    int rconIter = 1;
    while (bytes < 16 * (Nr + 1)) {
        u8 temp[4];
        std::memcpy(temp, rk + bytes - 4, 4);
        if ((bytes % (int)keyLen) == 0) {
            u8 t = temp[0];
            temp[0] = kAesSbox[temp[1]] ^ kRcon[rconIter++];
            temp[1] = kAesSbox[temp[2]];
            temp[2] = kAesSbox[temp[3]];
            temp[3] = kAesSbox[t];
        } else if (Nk > 6 && (bytes % (int)keyLen) == 16) {
            for (int i = 0; i < 4; ++i) temp[i] = kAesSbox[temp[i]];
        }
        for (int i = 0; i < 4; ++i) {
            rk[bytes] = rk[bytes - (int)keyLen] ^ temp[i];
            bytes++;
        }
    }

    outPlain.resize(ctLen);
    u8 prev[16];
    std::memcpy(prev, iv, 16);

    for (size_t off = 0; off < ctLen; off += 16) {
        u8 s[16];
        std::memcpy(s, ct + off, 16);
        auto addRK = [&](int round) {
            const u8* r = rk + round * 16;
            for (int i = 0; i < 16; ++i) s[i] ^= r[i];
        };
        addRK(Nr);
        for (int round = Nr - 1; round >= 1; --round) {
            // InvShiftRows
            u8 t = s[13]; s[13]=s[9]; s[9]=s[5]; s[5]=s[1]; s[1]=t;
            t = s[2]; s[2]=s[10]; s[10]=t; t = s[6]; s[6]=s[14]; s[14]=t;
            t = s[3]; s[3]=s[7]; s[7]=s[11]; s[11]=s[15]; s[15]=t;
            // InvSubBytes
            for (int i = 0; i < 16; ++i) s[i] = kAesInvSbox[s[i]];
            addRK(round);
            // InvMixColumns
            for (int c = 0; c < 4; ++c) {
                u8 a0=s[c*4], a1=s[c*4+1], a2=s[c*4+2], a3=s[c*4+3];
                s[c*4]   = gmul(a0,14)^gmul(a1,11)^gmul(a2,13)^gmul(a3,9);
                s[c*4+1] = gmul(a0,9)^gmul(a1,14)^gmul(a2,11)^gmul(a3,13);
                s[c*4+2] = gmul(a0,13)^gmul(a1,9)^gmul(a2,14)^gmul(a3,11);
                s[c*4+3] = gmul(a0,11)^gmul(a1,13)^gmul(a2,9)^gmul(a3,14);
            }
        }
        u8 t = s[13]; s[13]=s[9]; s[9]=s[5]; s[5]=s[1]; s[1]=t;
        t = s[2]; s[2]=s[10]; s[10]=t; t = s[6]; s[6]=s[14]; s[14]=t;
        t = s[3]; s[3]=s[7]; s[7]=s[11]; s[11]=s[15]; s[15]=t;
        for (int i = 0; i < 16; ++i) s[i] = kAesInvSbox[s[i]];
        addRK(0);

        for (int i = 0; i < 16; ++i) outPlain[off + i] = s[i] ^ prev[i];
        std::memcpy(prev, ct + off, 16);
    }

    // PKCS#7 unpad
    u8 pad = outPlain[ctLen - 1];
    if (pad == 0 || pad > 16 || pad > ctLen) {
        outPlain.clear();
        return false;
    }
    for (size_t i = ctLen - pad; i < ctLen; ++i) {
        if (outPlain[i] != pad) {
            outPlain.clear();
            return false;
        }
    }
    outPlain.resize(ctLen - pad);
    return true;
}

} } // namespace zonaapple::ompcef
