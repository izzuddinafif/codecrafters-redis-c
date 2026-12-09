#pragma once

// Helpers shared by every unit test in tests/.
//
// Parser-specific helpers (run_resp_case, run_resp_case_exact,
// run_all_prefixes) stay in the test file that uses them.
//
// This header is compiled into each test binary, so everything here is
// `static inline`: no unused-function warnings, no linker symbols.

#include "parser.h"

#include <string.h>

// Construct a Slice from a string literal (length excludes the literal's NUL)
#define SLICE_LIT(lit) ((Slice){.ptr = (lit), .len = sizeof(lit) - 1})

#define CLR_RED "\033[1;31m"
#define CLR_GREEN "\033[1;32m"
#define CLR_RESET "\033[0m"

static inline bool slice_eq(Slice a, Slice b) {
  if (a.len != b.len)
    return false;
  if (a.len == 0)
    return true;
  return memcmp(a.ptr, b.ptr, a.len) == 0;
}
