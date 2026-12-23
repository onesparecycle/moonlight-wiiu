// SPDX-License-Identifier: GPL-3.0-or-later
// wasm32 here is single-threaded. Clang does not support C11 atomic struct
// initialization on this target. Only this translation unit uses plain loads.
#include <stdatomic.h>
#undef atomic_load
#undef atomic_store
#undef atomic_fetch_add
#define _Atomic(T) T
#define atomic_load(p) (*(p))
#define atomic_store(p,x) (*(p)=(x))
#define atomic_fetch_add(p,x) (*(p)+=(x))
#include "quick.c"
