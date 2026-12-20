#!/usr/bin/env python3
"""Fetch members of a remote zip with HTTP range reads (the central directory, then the members), without
downloading the archive. Used for libgcc.a and clang.exe from the 850 MB Windows NDK (tools/vendor-thirdparty.sh --ndk).

    python tools/zipmember.py URL MEMBER OUT             one member, written to OUT
    python tools/zipmember.py URL --tree PREFIX OUTDIR    every file under PREFIX/, at its path below PREFIX in OUTDIR

Each member's CRC and size are checked against the central directory; the caller checks the sha256s.
"""
import os
import struct
import subprocess
import sys
import zlib


def main():
    url = sys.argv[1]
    if sys.argv[2] == "--tree":
        prefix, outdir = sys.argv[3].rstrip("/") + "/", sys.argv[4]
    else:
        prefix, outdir = None, None
        member, out = sys.argv[2:4]

    def get(a, b):
        return subprocess.run(["curl", "-sfL", "-r", f"{a}-{b - 1}", url], capture_output=True, check=True).stdout

    head = subprocess.run(["curl", "-sfIL", url], capture_output=True, text=True, check=True).stdout
    size = int([x for x in head.splitlines() if x.lower().startswith("content-length")][-1].split()[1])
    tail = get(max(0, size - 65536), size)
    e = tail.rindex(b"PK\x05\x06")
    cd_size, cd_off = struct.unpack_from("<II", tail, e + 12)
    cd = get(cd_off, cd_off + cd_size)
    wanted = []  # (name, out path, method, crc, csize, usize, local header offset)
    p = 0
    while p < len(cd):
        method, = struct.unpack_from("<H", cd, p + 10)
        crc, csize, usize, nlen, xlen, clen = struct.unpack_from("<IIIHHH", cd, p + 16)
        off, = struct.unpack_from("<I", cd, p + 42)
        name = cd[p + 46:p + 46 + nlen].decode()
        if prefix is None and name == member:
            wanted.append((name, out, method, crc, csize, usize, off))
        elif prefix is not None and name.startswith(prefix) and not name.endswith("/"):
            rel = name[len(prefix):]
            if rel.startswith("/") or ".." in rel.split("/"):
                sys.exit(f"{name}: unsafe path")
            wanted.append((name, os.path.join(outdir, rel), method, crc, csize, usize, off))
        p += 46 + nlen + xlen + clen
    if not wanted:
        sys.exit(f"{member if prefix is None else prefix} isn't in {url}")

    # members stored next to each other (a directory's files) come in one read; scattered ones one by one
    lo = min(w[6] for w in wanted)
    hi = min(max(w[6] + 30 + 2 * 65535 + w[4] for w in wanted), cd_off)
    total = sum(w[4] for w in wanted)
    span = get(lo, hi) if len(wanted) > 1 and hi - lo < 4 * total + (1 << 20) else None
    for name, path, method, crc, csize, usize, off in wanted:
        if span is not None:
            hn, hx = struct.unpack_from("<HH", span, off - lo + 26)
            start = off - lo + 30 + hn + hx
            data = span[start:start + csize]
        else:
            hn, hx = struct.unpack_from("<HH", get(off, off + 30), 26)
            data = get(off + 30 + hn + hx, off + 30 + hn + hx + csize)
        data = zlib.decompress(data, -15) if method == 8 else data
        if zlib.crc32(data) & 0xFFFFFFFF != crc or len(data) != usize:
            sys.exit(f"{name}: bad CRC or size")
        if os.path.dirname(path):
            os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()
