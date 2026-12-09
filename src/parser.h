#pragma once
#include "afif/types.h"
#include "slice.h"

constexpr i32 MAX_ARG_COUNT = 64;

typedef struct {
  size_t consumed;
  u32 n_args;
  Slice slices[MAX_ARG_COUNT];
} ParseResult;

typedef enum { PARSE_COMPLETE, PARSE_INCOMPLETE, PARSE_ERROR } ParseOutcome;

ParseOutcome parse_RESP(Slice *s, ParseResult *pr);
