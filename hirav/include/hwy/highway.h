// hirav/include/hwy/highway.h -- Highway as Hira-V builds libjxl with it: Highway's own header (#include_next, this
// folder being first on the include path), then, where HWY_FULL_MAX_BYTES is defined, libjxl's full vectors
// (HWY_FULL(T)) capped at that many bytes.
//
// WHY: on RVV, libjxl 0.13 is right only with full vectors of 128 bits. With wider ones (the K3's VLEN 256 and 1024, the
// Blackhole's 512) its JPEG-reconstruction and lossless decodes came out wrong -- under spike and on the K3 --
// while a kernel of the same Highway ops alone was right, so it is an assumption of libjxl's about vector sizes
// (x86's AVX2 and AVX-512, which it is tested on, are fixed-size). Capped (Hira-V's RVV builds: 16 bytes), every
// libjxl test and the conformance cases pass at VLEN 128 to 1024: the vector unit runs at LMUL 1/2, 1/4 or 1/8 there.
// Wider vectors are a speed to win back where libjxl's code is fixed (Hira-V's docs/JPEG-XL.md "Vectors").
//
// This file is Hira-V's (MPL-2.0); Highway is Apache-2.0 / BSD-3-Clause.
#include_next <hwy/highway.h>

#if defined(HWY_FULL_MAX_BYTES) && !defined(HIRAV_HWY_FULL_CAPPED)
#define HIRAV_HWY_FULL_CAPPED
#undef HWY_FULL1
#define HWY_FULL1(T) hwy::HWY_NAMESPACE::CappedTag<T, HWY_FULL_MAX_BYTES / sizeof(T)>
#endif
