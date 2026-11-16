#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Unsigned fixed-width integers */
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

/* Signed fixed-width integers */
typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

/* Pointer-sized / memory-size integers */
typedef size_t usize;
typedef ptrdiff_t isize;
typedef uintptr_t uptr;
typedef intptr_t iptr;

/* Floating-point types */
typedef float f32;
typedef double f64;

/* Boolean & byte aliases */
typedef bool b8;
typedef uint8_t byte;

/* Compile-time sanity checks (C11+ _Static_assert / C23 static_assert) */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(f32) == 4, "f32 must be 4 bytes");
_Static_assert(sizeof(f64) == 8, "f64 must be 8 bytes");
_Static_assert(sizeof(b8) == 1, "b8 must be 1 byte");
#endif
