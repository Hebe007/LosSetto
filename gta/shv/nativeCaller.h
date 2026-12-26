// invoke<R>(hash, args...): call a GTA native through ScriptHookV. Each argument goes in as one 64-bit slot
// (floats and ints in the low bytes); the result is read back as R.
#pragma once
#include <cstring>
#include <type_traits>
#include "main.h"

template <typename T>
inline void nativePush(T value) {
  static_assert(sizeof(T) <= sizeof(UINT64), "a native argument must fit in 64 bits");
  UINT64 slot = 0;
  std::memcpy(&slot, &value, sizeof(T));
  nativePush64(slot);
}

template <typename R, typename... Args>
inline R invoke(UINT64 hash, Args... args) {
  nativeInit(hash);
  (nativePush(args), ...);
  return *reinterpret_cast<R*>(nativeCall());
}
