#pragma once
#include "main.h"
template <typename T> static inline void nativePush(T val) {
  UINT64 val64 = 0;
  static_assert(sizeof(T) <= sizeof(UINT64), "arg too big");
  *reinterpret_cast<T*>(&val64) = val;
  nativePush64(val64);
}
static inline void pushArgs() {}
template <typename T, typename... Ts> static inline void pushArgs(T a, Ts... r) { nativePush(a); pushArgs(r...); }
template <typename R, typename... Args> static inline R invoke(UINT64 hash, Args... args) {
  nativeInit(hash); pushArgs(args...); return *reinterpret_cast<R*>(nativeCall());
}
