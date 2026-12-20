# zlib 1.1.3 (vendored)

Built into the original as `../../RWMBR/SDK/tool/png/zlib113/` (libpng's zlib). Not decompiled or counted:
`tools/verify-thirdparty.sh` builds these files with the original flags and diffs them (75/75 functions match).
See `docs/third-party.md`.

- **Upstream:** <https://zlib.net/fossils/zlib-1.1.3.tar.gz>,
  sha256 `cae5847bc0e1cf113d3f70d037400da3e47c2e2b7b1c96b0b08447a5fbb906f4`.
- **Our changes:** none; the files are byte for byte upstream's.
- **Taken:** the 14 sources the original's DWARF has (`adler32 compress crc32 deflate gzio infblock infcodes inffast
  inflate inftrees infutil trees uncompr zutil`), the headers they include, and `README` (the licence; it's also at
  the top of `zlib.h`).
- **Left out:** the build scripts and makefiles (`configure`, `Makefile*`, `descrip.mms`, `Make_vms.com`), the
  platform directories (`amiga`, `msdos`, `nt`, `os2`), `contrib/`, the example programs (`example.c`,
  `minigzip.c`, `maketree.c`) and the other documentation (`ChangeLog`, `FAQ`, `INDEX`, `algorithm.txt`, `zlib.3`).
- **Licence:** the zlib licence (`README`, `zlib.h`).

`tools/vendor-thirdparty.sh` re-creates this directory from the tarball and diffs it.
