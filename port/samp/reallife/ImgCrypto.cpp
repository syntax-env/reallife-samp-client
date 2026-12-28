#include "ImgCrypto.h"

#include <string.h>

namespace RlImgCrypto {

namespace {

inline uint32_t LoadLE32(const uint8_t *p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline void StoreLE32(uint8_t *p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

inline uint32_t RotL32(uint32_t v, int c) {
    return (v << c) | (v >> (32 - c));
}

inline void QuarterRound(uint32_t &a, uint32_t &b, uint32_t &c, uint32_t &d) {
    a += b; d ^= a; d = RotL32(d, 16);
    c += d; b ^= c; b = RotL32(b, 12);
    a += b; d ^= a; d = RotL32(d, 8);
    c += d; b ^= c; b = RotL32(b, 7);
}

// Reconstruct the 32-byte ChaCha20 key at runtime from split/masked halves
// so the raw key never appears as a contiguous literal in the binary.
void DeriveKey(uint8_t outKey[32]) {
    static const uint8_t kPartA[32] = {
        0x7A, 0x19, 0xE4, 0x52, 0x8B, 0xC3, 0x0F, 0x6D,
        0x31, 0xA8, 0x4E, 0xD7, 0x92, 0x15, 0xBC, 0x40,
        0x63, 0xF1, 0x28, 0x9E, 0x05, 0x74, 0xCA, 0x3B,
        0xE9, 0x56, 0x1C, 0x83, 0xAD, 0x2F, 0x70, 0xD4
    };
    static const uint8_t kPartB[32] = {
        0xC1, 0x8F, 0x3A, 0x67, 0x24, 0x5E, 0x91, 0xB8,
        0x7D, 0x02, 0xE3, 0x49, 0x55, 0xAC, 0x18, 0x6E,
        0xA4, 0x37, 0xDF, 0x11, 0x8C, 0x42, 0x29, 0xF0,
        0x3E, 0x95, 0x6B, 0x14, 0x47, 0xC8, 0x0A, 0x53
    };
    for (int i = 0; i < 32; ++i) {
        uint8_t mix = static_cast<uint8_t>((i * 0x3D + 0x5A) & 0xFFu);
        outKey[i] = static_cast<uint8_t>(kPartA[i] ^ kPartB[31 - i] ^ mix);
    }
}

void ChaCha20Block(const uint32_t keyWords[8], const uint32_t nonceWords[3],
                   uint32_t counter, uint8_t outBlock[64]) {
    uint32_t state[16];
    // "expand 32-byte k"
    state[0]  = 0x61707865u;
    state[1]  = 0x3320646eu;
    state[2]  = 0x79622d32u;
    state[3]  = 0x6b206574u;
    for (int i = 0; i < 8; ++i) state[4 + i] = keyWords[i];
    state[12] = counter;
    state[13] = nonceWords[0];
    state[14] = nonceWords[1];
    state[15] = nonceWords[2];

    uint32_t x[16];
    memcpy(x, state, sizeof(x));

    for (int r = 0; r < 10; ++r) {
        // Column rounds
        QuarterRound(x[0], x[4], x[8],  x[12]);
        QuarterRound(x[1], x[5], x[9],  x[13]);
        QuarterRound(x[2], x[6], x[10], x[14]);
        QuarterRound(x[3], x[7], x[11], x[15]);
        // Diagonal rounds
        QuarterRound(x[0], x[5], x[10], x[15]);
        QuarterRound(x[1], x[6], x[11], x[12]);
        QuarterRound(x[2], x[7], x[8],  x[13]);
        QuarterRound(x[3], x[4], x[9],  x[14]);
    }

    for (int i = 0; i < 16; ++i) {
        StoreLE32(outBlock + i * 4, x[i] + state[i]);
    }
}

} // namespace

bool ParseHeaderPrefix(const uint8_t header20[20], uint8_t outNonce12[12]) {
    if (!header20 || !outNonce12) return false;
    if (!IsEncryptedMagic(header20)) return false;
    uint32_t version = LoadLE32(header20 + 4);
    if (version != kFormatVersion) return false;
    memcpy(outNonce12, header20 + 8, kNonceSize);
    return true;
}

void XorStream(void *data, size_t len, const uint8_t nonce[12], uint64_t logicalByteOffset) {
    if (!data || len == 0 || !nonce) return;

    uint8_t key[32];
    DeriveKey(key);

    uint32_t keyWords[8];
    for (int i = 0; i < 8; ++i) {
        keyWords[i] = LoadLE32(key + i * 4);
    }
    uint32_t nonceWords[3] = {
        LoadLE32(nonce + 0),
        LoadLE32(nonce + 4),
        LoadLE32(nonce + 8)
    };

    uint8_t *bytes = static_cast<uint8_t *>(data);
    uint32_t counter = static_cast<uint32_t>(logicalByteOffset >> 6);
    size_t blockOffset = static_cast<size_t>(logicalByteOffset & 63u);

    uint8_t keystream[64];
    size_t pos = 0;
    while (pos < len) {
        ChaCha20Block(keyWords, nonceWords, counter++, keystream);
        size_t chunk = 64u - blockOffset;
        if (chunk > len - pos) chunk = len - pos;
        for (size_t i = 0; i < chunk; ++i) {
            bytes[pos + i] ^= keystream[blockOffset + i];
        }
        pos += chunk;
        blockOffset = 0;
    }

    // Scrub key material from stack
    volatile uint8_t *wipe = key;
    for (int i = 0; i < 32; ++i) wipe[i] = 0;
}

} // namespace RlImgCrypto
