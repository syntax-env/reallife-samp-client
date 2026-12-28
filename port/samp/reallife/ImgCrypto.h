#pragma once

#include <stddef.h>
#include <stdint.h>

// Sector-seekable RFC 8439 ChaCha20 decryption for Real Life Roleplay
// encrypted IMG archives ("RL01" prelude header + encrypted VER2 payload).
// Platform-independent: shared by Windows, Android, and iOS.
namespace RlImgCrypto {

// 4-byte magic at file offset 0 identifying an encrypted IMG archive.
constexpr uint8_t kMagic[4] = { 'R', 'L', '0', '1' };

// Fixed 2048-byte (1 CD sector) prelude header before the encrypted VER2 data.
// Layout:
//   [0..3]     "RL01" magic
//   [4..7]     uint32_t LE version (1)
//   [8..19]    12-byte random ChaCha20 nonce
//   [20..2047] reserved padding
constexpr uint32_t kHeaderSize = 2048;
constexpr uint32_t kFormatVersion = 1;
constexpr size_t   kNonceSize = 12;

// Returns true if the 4-byte magic matches "RL01".
inline bool IsEncryptedMagic(const void *magic4) {
    if (!magic4) return false;
    const uint8_t *b = static_cast<const uint8_t *>(magic4);
    return b[0] == kMagic[0] && b[1] == kMagic[1] &&
           b[2] == kMagic[2] && b[3] == kMagic[3];
}

// Parses the first 20 bytes of an RL01 header.
// Returns true if magic == "RL01" and version == kFormatVersion, writing the
// 12-byte nonce to outNonce12.
bool ParseHeaderPrefix(const uint8_t header20[20], uint8_t outNonce12[12]);

// XORs `data[0..len)` in-place with the ChaCha20 keystream starting at
// `logicalByteOffset` (byte offset into the decrypted VER2 IMG stream,
// i.e. fileOffset - kHeaderSize). Supports arbitrary byte offsets and lengths.
void XorStream(void *data, size_t len, const uint8_t nonce[12], uint64_t logicalByteOffset);

} // namespace RlImgCrypto
