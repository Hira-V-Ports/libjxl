# libjxl decodes wrongly on RVV (and SVE) with vectors wider than 128 bits

A bug report and patch description for libjxl upstream (https://github.com/libjxl/libjxl), written by Hira-V.
**Not filed yet.** The patches are three commits on this fork's `hirav` branch, one a cause:

1. `simd_util: StoreInterleaved for scalable vectors (RVV, SVE)`
2. `stage_write: dither lookup for vectors wider than 16 floats`
3. `stage_chroma_upsampling: keep the output within the row's padding`

They apply to libjxl `main` as of 2026-12 (`lib/jxl/simd_util-inl.h` has not changed there since "Massive include
fixes (#4042)", January 2025; the other two files are as in v0.13.0). Each changes nothing on targets with fixed
vectors of at most 512 bits (x86, NEON, WASM, EMU128, SCALAR).

## Setting

libjxl 0.13.0 with its bundled Highway 1.2.0 (1.4.0 behaves the same), GCC 15, RISC-V RV64GCV, Highway's static
target (`HWY_COMPILE_ONLY_STATIC`: `HWY_RVV`, vector-length agnostic). Run under spike at VLEN 128, 256, 512 and 1024,
and on a SpacemiT K3 (X100 cores, VLEN 256; A100 cores, VLEN 1024).

## Symptoms

- With VLEN >= 256: JPEG reconstructions (4:2:0) off by up to 149 levels against libjpeg's decode; lossless images
  with squeeze ("responsive") inexact -- 136,252 of 183,309 bytes wrong in a 301x203 RGB test picture, up to 215 off.
- With VLEN 1024 also: 8-bit output a level off in places, and 255 where the dither read past its table.
- With VLEN 128 everything is right, which is why it looks like a Highway problem at first; a kernel of the same
  Highway ops alone is right at every VLEN.

## 1. StoreInterleaved assumes the vector size from HWY_CAP_GE256/GE512

`lib/jxl/simd_util-inl.h`'s three `StoreInterleaved` overloads (2-, 4- and 8-way) choose their shuffle recipe at
compile time from `HWY_CAP_GE256` / `HWY_CAP_GE512`, and build it from `InterleaveLower` / `InterleaveUpper`, which
Highway defines **per 128-bit block**. On x86 and NEON the flags give the exact vector size. On Highway's scalable
targets (`HWY_RVV`, `HWY_SVE`, `HWY_SVE2`) both flags are 0, so the one-block recipe is used -- but the vector is a
runtime number of blocks, and with more than one every block after the first is stored in the wrong place.

Measured (spike; wrong output lanes of a single call):

| VLEN | `HWY_FULL(float)` lanes | 2-way | 4-way | 8-way | `HWY_CAPPED(int32_t, 8)` 2-way |
|---|---|---|---|---|---|
| 128 | 4 | 0 / 8 | 0 / 16 | 0 / 32 | 0 / 8 |
| 256 | 8 | 8 / 16 | 24 / 32 | 56 / 64 | 8 / 16 |
| 512 | 16 | 24 / 32 | 48 / 64 | 120 / 128 | 8 / 16 |
| 1024 | 32 | 56 / 64 | 120 / 128 | 224 / 256 | 8 / 16 |

`lib/jxl/simd_util_test.cc` checks exactly this, so running libjxl's tests on such a machine shows it. The callers:
`stage_chroma_upsampling.cc` (2-way), `stage_upsampling.cc` (2-, 4-, 8-way), `modular/transform/squeeze.cc`
(`InvHSqueeze`'s fast path, 2-way on `HWY_CAPPED(pixel_type, 8)` -- wrong at VLEN >= 256 even with `HWY_FULL` limited
to 128 bits, since that capped tag still has 8 lanes there).

**Fix**: a `HWY_HAVE_SCALABLE` branch ahead of the fixed-size ones, using Highway's vector-length-agnostic operations:
`StoreInterleaved2` and `StoreInterleaved4` (on RVV `vsseg2`/`vsseg4`, on SVE `st2`/`st4`); for 8 ways (Highway has
none) `InterleaveWholeLower/Upper` of the pairs (v[j], v[j+4]), each half stored with `StoreInterleaved4` -- the
whole-vector interleave puts v[j][i] and v[j+4][i] next to each other, the order a 4-way interleave of the four pairs
gives. `InterleaveWholeLower/Upper` need Highway >= 1.1.

## 2. The 8-bit dither table is padded for 16 lanes

`lib/jxl/render_pipeline/stage_write.cc`'s `MakeUnsigned` loads the ordered-dither pattern with one `LoadU` from
`kDither`, a 32x32 table whose rows are padded to 48 floats ("to allow SIMD to wrap around horizontally") -- enough
for vectors of up to 16 floats (AVX-512). With 32 floats (RVV at VLEN 1024) the load reads the next row's values, and
on the table's last row past its end. Measured: 5,588 of the 131,072 lanes of a test over every x/y phase and channel
wrong at VLEN 1024, none at 512; in a decode, 8-bit samples 255 where 75 was right.

**Fix**: for vectors of more than 16 floats (a run-time check that folds away where `MaxLanes` <= 16), gather the
row's values with the x offset wrapped at 32 (`GatherIndex` of `Iota(x_off) & 31`).

## 3. The horizontal chroma upsampling writes past the row's left padding

`HorizontalChromaUpsamplingStage::ProcessRow` starts at `-RoundUpTo(xextra_left, Lanes(df))` and writes twice that
many floats before the row's first pixel. The row has `kRenderPipelineXOffset` (32) floats of padding -- enough for
vectors of up to 16 floats. With 32 lanes (VLEN 1024) and any `xextra_left` (a later stage with an x border:
gaborish, EPF, upsampling), it writes 64 floats before the first pixel: into the previous row of the stage's ring
buffer, or before the buffer's allocation. Measured: one row with `xextra_left = 3` writes from -64 at VLEN 1024 (from
-32 at 512, -16 at 256). Neither libjxl's JPEG transcoding nor the conformance suite produces a chroma-subsampled frame
with such a stage, so no decode we have shows it; the write is outside the stage's contract all the same.

**Fix**: where the rounded start would leave the padding, start at `-xextra_left` (unaligned; only reachable with
vectors of more than 16 floats, i.e. scalable targets, whose interleaved stores need no alignment).

## Why it was not seen

libjxl is tested on x86 (SSE4, AVX2, AVX-512) and NEON, whose vector sizes are fixed and at most 512 bits, and match
`HWY_CAP_GE*`. On RVV with VLEN 128 (or 128-bit SVE) a vector is one block, where the per-block interleave is the
whole-vector one; the dither and the chroma padding are sized for 16 lanes, so they only go wrong above 512 bits.

## Verified

- RVV under spike at VLEN 128, 256, 512 and 1024: the pieces alone (a stage, one row, against a scalar reference;
  `StoreInterleaved` every way; the dither at every phase) right; all 27 cases of the conformance suite's
  `main_level10` list within its tolerances, and encode/decode round trips (lossless bit-exact, squeezed lossless
  bit-exact, JPEG bytes back exact) at every VLEN with full-width `HWY_FULL` vectors; no write outside a libjxl
  allocation (4 KiB guards each side) at VLEN 1024.
- The K3: a recompressed 1920x1080 JPEG, a lossy and a lossless picture decoded on the X100s (VLEN 256) and the A100s
  (VLEN 1024) -- within 1 level of the same decode on an Apple M-series host (NEON), lossless identical.
- SVE and SVE2 (clang, `-march=armv8.2-a+sve` / `armv9-a+sve2`): `simd_util-inl.h` compiles; not run.

## Suggested commit messages

The three commits' messages on `hirav` are written to go upstream as they are.
