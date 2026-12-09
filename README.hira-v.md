# libjxl in Hira-V

libjxl is the JPEG XL reference implementation, and Hira-V's two JPEG XL libraries are built on it: **jxl-dec.lib**
(the decoder) and **jxl.lib** (the encoder), in Hira-V's `software/lib/jxl-dec/` and `software/lib/jxl/`, documented in
Hira-V's `docs/JPEG-XL.md`.

| | |
|---|---|
| Upstream | https://github.com/libjxl/libjxl |
| Version | **0.13.0** (tag `v0.13.0`), this branch `hirav` on top of it |
| Its own submodules, as upstream pins them | Highway 1.2.0 (`third_party/highway`), brotli (`third_party/brotli`), skcms (`third_party/skcms`) -- **unchanged**, from their upstream repositories; the others (lcms, googletest, sjpeg, libpng, zlib, libjpeg-turbo, testdata) are not used |
| Licence | BSD-3-Clause (`LICENSE`, `PATENTS`); Highway Apache-2.0 or BSD-3-Clause; brotli MIT; skcms BSD-3-Clause |

## What is built

Upstream's own split (`lib/jxl_lists.cmake`): the decoder's sources (`jxl_dec-obj`, with the box and
JPEG-reconstruction ones) and `jxl_cms` on skcms, with brotli's decoder, are jxl-dec.lib; the encoder's (`jxl_enc-obj`)
with brotli's encoder are jxl.lib, which links to jxl-dec.lib for everything the two share. `hirav/sources.py` writes
the lists Hira-V's Makefile reads (`hirav/sources.mk`) from upstream's: to move to a new release, check out its tag,
merge it into `hirav`, run `python3 hirav/sources.py > hirav/sources.mk`.

The configuration (Hira-V's `software/Makefile`, "JPEG XL"): `NDEBUG`, `JPEGXL_ENABLE_SKCMS`, `..._TRANSCODE_JPEG`,
`..._BOXES`; Highway's static target alone (`HWY_COMPILE_ONLY_STATIC`: RVV where the machine has RVV 1.0, EMU128
elsewhere); hosted C++17 against newlib's and libstdc++'s headers with no libstdc++ linked; `hirav/include/jxl/` has the
headers CMake would generate (`version.h`, the `*_export.h`).

## What `hirav` changes

**Pure**: a Hira-V library is one copy of code and data shared by every process, with no MMU, so it may have nothing
writable. libjxl's writable state, and where each now is:

| libjxl's | Now |
|---|---|
| `ColorEncoding::SRGB()` / `LinearSRGB()`'s two encodings, made on first use | **per process**: `JXL_PROCESS_STATIC` (below) |
| `AlignedMemory`'s alignment-group counter (`next_group`) | **per process**, as it is |
| `ANSEncodingHistogram`'s log table and allowed-counts table (491 KB, made by a static constructor) | **per process**, made on first use: accessors `Lg2()`, `Allowed()` in place of the two statics |
| `DequantMatrices::Library()`'s table, made on first use | **constant**: made at compile time (`LibraryInit` and its seven non-constexpr entries made `constexpr`, as its comment meant) |
| `EstimateWPCost`'s cutoff table | **constant** (`MakeCutoffLookup` constexpr) |
| `ExtractComponent`'s neighbours (a static `std::vector`) | **constant**: an array |
| `ModularOptions`' default properties (a static `std::vector`) | gone: assigned from a constant array |
| `DCT1D` / `IDCT1D`'s chosen wrapper for the vector length (scalable targets: RVV) | chosen at each call -- it was also wrong for a library shared by processes pinned to harts of different VLENs |

`lib/jxl/base/process_local.h` (new): `JXL_PROCESS_STATIC(T, name, init...)` is `static T name = init...;` unless the
embedder defines `JXL_PROCESS_STATE_FN`, the name of a function that keeps a block of memory per process by key -- then
the object lives there, made by the same initializer, one per process. Hira-V defines it as libu's `u::proc_local`.
brotli's one non-const table (`kCmdHistoSeed`, only read) is moved to read-only data by Hira-V's build (objcopy), not
here. Hira-V's `tools/hvlink --pure` checks both libraries on every build.

**Vectors** (vector-length agnostic RVV, VLEN 128 to 1024; `hirav/UPSTREAM-wide-rvv.md` is the bug report): three fixes
for Highway's scalable targets, where a vector is any number of 128-bit blocks, known only at run time --

| libjxl's | Wrong with | Now |
|---|---|---|
| `StoreInterleaved` (`simd_util-inl.h`, 2-, 4- and 8-way): the shuffle recipe chosen by `HWY_CAP_GE256/512`, built from the per-block `InterleaveLower/Upper`; scalable targets got the one-block recipe | vectors over 128 bits (chroma upsampling, the upsampling stages, squeeze: JPEG reconstructions 149 levels off, lossless inexact) | Highway's `StoreInterleaved2/4` on scalable targets (8-way: whole-vector interleaves, then `StoreInterleaved4`) |
| `MakeUnsigned`'s dither (`stage_write.cc`): one `LoadU` from a 32x32 table whose rows are padded to 48 (enough for 16 floats) | vectors over 512 bits (8-bit output a level off, up to 255 past the table's end) | gathered, the x offset wrapped at 32, for vectors over 16 floats |
| `HorizontalChromaUpsamplingStage`'s start rounded down to a whole vector, the output twice that before the row (`stage_chroma_upsampling.cc`) | vectors over 512 bits with a later x border (64 floats written before a row with 32 of padding) | the rounding dropped where it would leave the padding |

Until these, Hira-V's RVV builds capped libjxl's full vectors at 128 bits (a `hwy/highway.h` shim, now gone).

Nothing else of upstream's is changed; every change is in `lib/`, and each could go upstream as it is.

## A repository of its own

This folder is meant to be a submodule of Hira-V from a fork of libjxl (branch `hirav`), as `software/ports/harfbuzz`
is. Its third_party submodules stay upstream's.
