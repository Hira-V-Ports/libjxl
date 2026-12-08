// Copyright (c) the JPEG XL Project Authors. All rights reserved.
//
// Use of this source code is governed by a BSD-style
// license that can be found in the LICENSE file.

#ifndef LIB_JXL_BASE_PROCESS_LOCAL_H_
#define LIB_JXL_BASE_PROCESS_LOCAL_H_

// JXL_PROCESS_STATIC(T, name, init...) declares, inside a function,
//
//   static T name = init...;
//
// an object made on first use and kept -- the library's only writable state of
// its own. An embedder that shares ONE copy of the library's code and data
// between processes without an MMU (so the library may have nothing writable)
// defines JXL_PROCESS_STATE_FN as the name of a function
//
//   extern "C" void* fn(const void* key, size_t bytes, void (*init)(void*));
//
// that returns the calling process's block for `key` -- made on the first call
// in that process (zeroed, `init` run on it), the same block ever after, null
// if there is no memory -- and each such object is kept there instead: one per
// process, made by the same initializer. `init` must not reach another
// JXL_PROCESS_STATIC object (the embedder may hold a lock while it runs).

#include <cstddef>
#include <cstdlib>
#include <new>

#if defined(JXL_PROCESS_STATE_FN)

extern "C" void* JXL_PROCESS_STATE_FN(const void* key, size_t bytes,
                                      void (*init)(void*));

namespace jxl {
// The block for the object `init` makes; its key is `init` itself, a function
// of the library's own, at the same address in every process.
inline void* ProcessState(void (*init)(void*), size_t bytes) {
  void* block = JXL_PROCESS_STATE_FN(reinterpret_cast<const void*>(init),
                                     bytes, init);
  if (block == nullptr) abort();
  return block;
}
}  // namespace jxl

#define JXL_PROCESS_STATIC(T, name, ...)                             \
  struct JxlProcessStatic_##name {                                    \
    static void Init(void* block) { new (block) T(__VA_ARGS__); }     \
  };                                                                  \
  T& name = *static_cast<T*>(                                         \
      ::jxl::ProcessState(&JxlProcessStatic_##name::Init, sizeof(T)))

#else

#define JXL_PROCESS_STATIC(T, name, ...) static T name = __VA_ARGS__

#endif  // JXL_PROCESS_STATE_FN

#endif  // LIB_JXL_BASE_PROCESS_LOCAL_H_
