#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace zonaapple { namespace ompcef {

// SHA-256 (FIPS 180-4)
void sha256(uint8_t out32[32], const uint8_t* data, size_t len);
std::string sha256Hex(const uint8_t* data, size_t len);

// AES-128/192/256-CBC decrypt with PKCS#7 unpadding
bool aesCbcDecrypt(const uint8_t* ct, size_t ctLen,
                   const uint8_t* key, size_t keyLen,
                   const uint8_t iv[16],
                   std::vector<uint8_t>& outPlain);

// Fill buf with cryptographically secure random bytes.
void randomBytes(uint8_t* buf, size_t len);

// X25519 (RFC 7748). Returns false if output is all-zero (low-order point).
bool x25519(uint8_t out32[32], const uint8_t scalar32[32], const uint8_t point32[32]);

// Generate X25519 keypair: sk32 random, pk32 = x25519(sk32, basepoint=9).
void generateKeypair(uint8_t pk32[32], uint8_t sk32[32]);

// Unkeyed BLAKE2b-512 (RFC 7693).
void blake2b512(uint8_t out64[64], const uint8_t* data, size_t len);

// libsodium crypto_kx_client_session_keys:
// rx || tx = BLAKE2b-512(x25519(clientSk, serverPk) || clientPk || serverPk)
bool kxClientSessionKeys(uint8_t rx32[32], uint8_t tx32[32],
                         const uint8_t clientPk32[32],
                         const uint8_t clientSk32[32],
                         const uint8_t serverPk32[32]);

// libsodium crypto_secretbox_easy (XSalsa20-Poly1305):
// returns tag(16) || ciphertextBody
std::vector<uint8_t> secretboxEncrypt(const uint8_t* plain, size_t plainLen,
                                      const uint8_t nonce24[24],
                                      const uint8_t key32[32]);

// libsodium crypto_secretbox_open_easy:
// input is tag(16) || ciphertextBody. Returns false on bad tag.
bool secretboxDecrypt(std::vector<uint8_t>& outPlain,
                      const uint8_t* boxed, size_t boxedLen,
                      const uint8_t nonce24[24],
                      const uint8_t key32[32]);

} } // namespace zonaapple::ompcef
