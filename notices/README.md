# WarpU third-party notices

WarpU is based in part on the work of the [FreeType Team](https://freetype.org/). Its [font renderer](../src/wiiu/font.c) reads the system font from the console at runtime. The C runtime includes software developed by the University of California, Berkeley.

## Code in this tree

| Component | Credits and notices |
|---|---|
| WarpU, Moonlight Wii U, Moonlight Embedded and GameStream | [GPL v3](../LICENSE). See the [project credits](../CREDITS.md) and individual source headers. |
| Moonlight streaming core | [moonlight-common-c](../third_party/moonlight-common-c/LICENSE.txt), GPL v3. Its [ENet](../third_party/moonlight-common-c/enet/LICENSE) fork carries Lee Salzman's MIT notice. |
| Reed–Solomon error correction | Luigi Rizzo, Alain Knaff, Iwan Timmer and contributors. [BSD 2-clause notice](reedsolomon.txt) from [rs.c](../third_party/moonlight-common-c/reedsolomon/rs.c). |
| H.264 bitstream parser | Alex Izvorski and Alex Giladi. [LGPL 2.1 or later](../third_party/h264bitstream/LICENSE), as specified in [h264_stream.c](../third_party/h264bitstream/h264_stream.c). |
| UUID support | Theodore Ts'o. [BSD 3-clause notice](libuuid.txt) combines the copyright lines and shared terms in the [libuuid sources](../third_party/libuuid/). [randutils.c](../third_party/libuuid/randutils.c) specifies the LGPL separately. |
| Steam Remote Play | João Gabriel Santos Franco. [MIT notice](../third_party/steamlink/LICENSE) for code from steamlink-muos in the [client](../third_party/steamlink/) and [desktop pairing helper](../tools/steam-pair/). |

## Libraries linked into the Wii U build

The [Makefile](../Makefile) uses devkitPPC r45. The paths in this table are relative to devkitPro's `portlibs` directory. The package versions identify the RC3.2 build. The license text for SDL2 and bzip2 has trailing whitespace removed.

| Package | Notice | Source in the SDK |
|---|---|---|
| ppc-freetype 2.13.2-3 | [FreeType Project License](FTL.TXT) | `ppc/licenses/ppc-freetype/FTL.TXT` |
| ppc-libpng 1.6.39-3 | [PNG Reference Library License](libpng.txt) | `ppc/licenses/ppc-libpng/LICENSE` |
| ppc-bzip2 1.0.8-2 | [bzip2 license](bzip2.txt) | `ppc/licenses/ppc-bzip2/LICENSE` |
| ppc-zlib 1.3-1 | [zlib license](zlib.txt) | `ppc/licenses/ppc-zlib/LICENSE` |
| ppc-libexpat 2.5.0-1 | [MIT notices](expat.txt) | Opening comments in `ppc/include/expat.h` and `ppc/include/expat_external.h` |
| wiiu-sdl2 2.28.5-1 | [zlib license](SDL2.txt) | `wiiu/share/licenses/SDL2/LICENSE.txt` |
| wiiu-curl 8.0.1-2 | [curl license](curl.txt) | `wiiu/licenses/wiiu-curl/COPYING` |
| wiiu-mbedtls 2.28.3-1 | Copyright The Mbed TLS Contributors. [Apache 2.0](mbedtls.txt) | `wiiu/licenses/wiiu-mbedtls/LICENSE` and `wiiu/include/mbedtls/version.h` |

Three notices come directly from the matching upstream releases.

- [Opus 1.3](opus-1.3.txt) uses the BSD terms in [Xiph's COPYING](https://github.com/xiph/opus/blob/v1.3/COPYING).
- [WUT 1.4.0](wut-1.4.0.txt) uses the zlib license in [devkitPro's LICENSE.txt](https://github.com/devkitPro/wut/blob/v1.4.0/LICENSE.txt).
- [Newlib 4.4.0](COPYING.NEWLIB) collects per-component terms in [COPYING.NEWLIB](https://github.com/mirror/newlib-cygwin/blob/newlib-4.4.0/COPYING.NEWLIB). [Additional header notices](newlib-headers.txt) come from `devkitPPC/powerpc-eabi/include` in the SDK. Files with identical notices share an entry.
