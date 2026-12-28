#!/usr/bin/env node
'use strict';

// Real Life Roleplay IMG Archive Encryptor / Decryptor ("RL01" ChaCha20)
// Matches port/samp/reallife/ImgCrypto.cpp byte-for-byte (RFC 8439 ChaCha20).
//
// Usage:
//   node tools/rl_img_crypt.js encrypt <input_ver2.img> <output_rl01.img>
//   node tools/rl_img_crypt.js decrypt <input_rl01.img> <output_ver2.img>
//   node tools/rl_img_crypt.js info    <archive.img>

const crypto = require('crypto');
const fs = require('fs');
const path = require('path');

const RL_MAGIC = Buffer.from('RL01', 'ascii');
const VER2_MAGIC = Buffer.from('VER2', 'ascii');
const HEADER_SIZE = 2048;
const FORMAT_VERSION = 1;
const NONCE_SIZE = 12;

function deriveKey() {
  const partA = [
    0x7A, 0x19, 0xE4, 0x52, 0x8B, 0xC3, 0x0F, 0x6D,
    0x31, 0xA8, 0x4E, 0xD7, 0x92, 0x15, 0xBC, 0x40,
    0x63, 0xF1, 0x28, 0x9E, 0x05, 0x74, 0xCA, 0x3B,
    0xE9, 0x56, 0x1C, 0x83, 0xAD, 0x2F, 0x70, 0xD4,
  ];
  const partB = [
    0xC1, 0x8F, 0x3A, 0x67, 0x24, 0x5E, 0x91, 0xB8,
    0x7D, 0x02, 0xE3, 0x49, 0x55, 0xAC, 0x18, 0x6E,
    0xA4, 0x37, 0xDF, 0x11, 0x8C, 0x42, 0x29, 0xF0,
    0x3E, 0x95, 0x6B, 0x14, 0x47, 0xC8, 0x0A, 0x53,
  ];
  const key = Buffer.alloc(32);
  for (let i = 0; i < 32; i++) {
    const mix = (i * 0x3D + 0x5A) & 0xFF;
    key[i] = (partA[i] ^ partB[31 - i] ^ mix) & 0xFF;
  }
  return key;
}

function makeIv16(nonce12, counter = 0) {
  const iv = Buffer.alloc(16);
  iv.writeUInt32LE(counter >>> 0, 0);
  nonce12.copy(iv, 4, 0, NONCE_SIZE);
  return iv;
}

function encryptImg(inputPath, outputPath) {
  if (!fs.existsSync(inputPath)) {
    throw new Error(`Input file not found: ${inputPath}`);
  }
  const stat = fs.statSync(inputPath);
  if (stat.size < 8) {
    throw new Error(`Input file too small (${stat.size} bytes): ${inputPath}`);
  }

  const fdIn = fs.openSync(inputPath, 'r');
  const magicBuf = Buffer.alloc(8);
  fs.readSync(fdIn, magicBuf, 0, 8, 0);

  if (magicBuf.subarray(0, 4).equals(RL_MAGIC)) {
    fs.closeSync(fdIn);
    throw new Error('Input file is already encrypted (RL01).');
  }
  if (!magicBuf.subarray(0, 4).equals(VER2_MAGIC)) {
    fs.closeSync(fdIn);
    throw new Error(`Input file is not a standard VER2 IMG archive (magic=${magicBuf.subarray(0, 4).toString('hex')}).`);
  }
  const numEntries = magicBuf.readUInt32LE(4);

  const tmpOut = path.resolve(outputPath) === path.resolve(inputPath)
    ? `${outputPath}.rl01.tmp`
    : outputPath;
  fs.mkdirSync(path.dirname(path.resolve(tmpOut)), { recursive: true });

  const key = deriveKey();
  const nonce = crypto.randomBytes(NONCE_SIZE);
  const header = Buffer.alloc(HEADER_SIZE, 0);
  RL_MAGIC.copy(header, 0);
  header.writeUInt32LE(FORMAT_VERSION, 4);
  nonce.copy(header, 8);

  const cipher = crypto.createCipheriv('chacha20', key, makeIv16(nonce, 0));
  const fdOut = fs.openSync(tmpOut, 'w');
  try {
    fs.writeSync(fdOut, header, 0, HEADER_SIZE);

    const chunkSize = 4 * 1024 * 1024;
    const buf = Buffer.allocUnsafe(chunkSize);
    let offset = 0;
    while (offset < stat.size) {
      const toRead = Math.min(chunkSize, stat.size - offset);
      const bytesRead = fs.readSync(fdIn, buf, 0, toRead, offset);
      if (bytesRead <= 0) break;
      const enc = cipher.update(buf.subarray(0, bytesRead));
      fs.writeSync(fdOut, enc, 0, enc.length);
      offset += bytesRead;
    }
    const finalChunk = cipher.final();
    if (finalChunk.length > 0) {
      fs.writeSync(fdOut, finalChunk, 0, finalChunk.length);
    }
  } finally {
    fs.closeSync(fdIn);
    fs.closeSync(fdOut);
  }

  if (tmpOut !== outputPath) {
    fs.renameSync(tmpOut, outputPath);
  }

  console.log(
    `Encrypted ${inputPath} -> ${outputPath}\n` +
    `  Format:  RL01 v${FORMAT_VERSION} (ChaCha20, ${HEADER_SIZE}-byte prelude)\n` +
    `  Entries: ${numEntries}\n` +
    `  Nonce:   ${nonce.toString('hex')}\n` +
    `  Size:    ${stat.size} -> ${stat.size + HEADER_SIZE} bytes`
  );
}

function decryptImg(inputPath, outputPath) {
  if (!fs.existsSync(inputPath)) {
    throw new Error(`Input file not found: ${inputPath}`);
  }
  const stat = fs.statSync(inputPath);
  if (stat.size < HEADER_SIZE + 8) {
    throw new Error(`Input file too small (${stat.size} bytes): ${inputPath}`);
  }

  const fdIn = fs.openSync(inputPath, 'r');
  const prefix = Buffer.alloc(20);
  fs.readSync(fdIn, prefix, 0, 20, 0);
  if (!prefix.subarray(0, 4).equals(RL_MAGIC)) {
    fs.closeSync(fdIn);
    throw new Error('Input file is not an RL01 encrypted IMG archive.');
  }
  const version = prefix.readUInt32LE(4);
  if (version !== FORMAT_VERSION) {
    fs.closeSync(fdIn);
    throw new Error(`Unsupported RL01 version: ${version}`);
  }
  const nonce = prefix.subarray(8, 20);

  const key = deriveKey();
  const decipher = crypto.createDecipheriv('chacha20', key, makeIv16(nonce, 0));

  // Verify decrypted VER2 magic before writing output
  const first8Enc = Buffer.alloc(8);
  fs.readSync(fdIn, first8Enc, 0, 8, HEADER_SIZE);
  const first8Dec = decipher.update(first8Enc);
  if (!first8Dec.subarray(0, 4).equals(VER2_MAGIC)) {
    fs.closeSync(fdIn);
    throw new Error('Decryption failed: invalid VER2 magic (wrong key or corrupt archive).');
  }
  const numEntries = first8Dec.readUInt32LE(4);

  const tmpOut = path.resolve(outputPath) === path.resolve(inputPath)
    ? `${outputPath}.ver2.tmp`
    : outputPath;
  fs.mkdirSync(path.dirname(path.resolve(tmpOut)), { recursive: true });

  const fdOut = fs.openSync(tmpOut, 'w');
  try {
    fs.writeSync(fdOut, first8Dec, 0, first8Dec.length);

    const chunkSize = 4 * 1024 * 1024;
    const buf = Buffer.allocUnsafe(chunkSize);
    let offset = HEADER_SIZE + 8;
    while (offset < stat.size) {
      const toRead = Math.min(chunkSize, stat.size - offset);
      const bytesRead = fs.readSync(fdIn, buf, 0, toRead, offset);
      if (bytesRead <= 0) break;
      const dec = decipher.update(buf.subarray(0, bytesRead));
      fs.writeSync(fdOut, dec, 0, dec.length);
      offset += bytesRead;
    }
    const finalChunk = decipher.final();
    if (finalChunk.length > 0) {
      fs.writeSync(fdOut, finalChunk, 0, finalChunk.length);
    }
  } finally {
    fs.closeSync(fdIn);
    fs.closeSync(fdOut);
  }

  if (tmpOut !== outputPath) {
    fs.renameSync(tmpOut, outputPath);
  }

  console.log(
    `Decrypted ${inputPath} -> ${outputPath}\n` +
    `  Entries: ${numEntries}\n` +
    `  Size:    ${stat.size} -> ${stat.size - HEADER_SIZE} bytes`
  );
}

function infoImg(inputPath) {
  if (!fs.existsSync(inputPath)) {
    throw new Error(`File not found: ${inputPath}`);
  }
  const stat = fs.statSync(inputPath);
  const fd = fs.openSync(inputPath, 'r');
  try {
    const prefix = Buffer.alloc(20);
    fs.readSync(fd, prefix, 0, 20, 0);
    if (prefix.subarray(0, 4).equals(RL_MAGIC)) {
      const version = prefix.readUInt32LE(4);
      const nonce = prefix.subarray(8, 20);
      const first8Enc = Buffer.alloc(8);
      fs.readSync(fd, first8Enc, 0, 8, HEADER_SIZE);
      const decipher = crypto.createDecipheriv('chacha20', deriveKey(), makeIv16(nonce, 0));
      const first8Dec = decipher.update(first8Enc);
      const valid = first8Dec.subarray(0, 4).equals(VER2_MAGIC);
      const entries = valid ? first8Dec.readUInt32LE(4) : -1;
      console.log(
        `${inputPath}\n` +
        `  Status:  ENCRYPTED (RL01 v${version})\n` +
        `  Key OK:  ${valid ? 'YES' : 'NO'}\n` +
        `  Entries: ${valid ? entries : 'invalid'}\n` +
        `  Nonce:   ${nonce.toString('hex')}\n` +
        `  Size:    ${stat.size} bytes`
      );
    } else if (prefix.subarray(0, 4).equals(VER2_MAGIC)) {
      const entries = prefix.readUInt32LE(4);
      console.log(
        `${inputPath}\n` +
        `  Status:  UNENCRYPTED (plain VER2)\n` +
        `  Entries: ${entries}\n` +
        `  Size:    ${stat.size} bytes`
      );
    } else {
      console.log(
        `${inputPath}\n` +
        `  Status:  UNKNOWN (magic=${prefix.subarray(0, 4).toString('hex')})\n` +
        `  Size:    ${stat.size} bytes`
      );
    }
  } finally {
    fs.closeSync(fd);
  }
}

function main() {
  const [, , cmd, arg1, arg2] = process.argv;
  try {
    if (cmd === 'encrypt' && arg1 && arg2) {
      encryptImg(arg1, arg2);
    } else if (cmd === 'decrypt' && arg1 && arg2) {
      decryptImg(arg1, arg2);
    } else if (cmd === 'info' && arg1) {
      infoImg(arg1);
    } else {
      console.error(
        'Usage:\n' +
        '  node tools/rl_img_crypt.js encrypt <input_ver2.img> <output_rl01.img>\n' +
        '  node tools/rl_img_crypt.js decrypt <input_rl01.img> <output_ver2.img>\n' +
        '  node tools/rl_img_crypt.js info    <archive.img>'
      );
      process.exit(1);
    }
  } catch (err) {
    console.error(`Error: ${err.message}`);
    process.exit(1);
  }
}

main();
