#include "parser.h"
#include "afif/str.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
constexpr i32 MAX_HEADER_DIGIT = 10;
constexpr i32 MAX_ARG_LEN = (64 * 1024 * 1024); // 64 MB; same as nax buffer len
static ParseOutcome read_number_line(const Slice *s, size_t *pos,
                                     u32 *num_result) {
  const char *start = s->ptr + *pos;
  if (s->len < *pos) {
    // not enough bytes to parse
    return PARSE_INCOMPLETE;
  }
  size_t limit = s->len - *pos;
  if (limit > MAX_HEADER_DIGIT + 1) {
    limit = MAX_HEADER_DIGIT + 1;
  }
  const char *cr = memchr(start, '\r', limit);
  if (!cr) {
    if (limit < MAX_HEADER_DIGIT + 1)
      return PARSE_INCOMPLETE;
    // max header digit exceeded but cr wasnt found
    return PARSE_ERROR;
  }
  if (((s->ptr + s->len - 1) < cr + 1)) {
    // cr is the last byte parsed
    return PARSE_INCOMPLETE;
  }

  if (start == cr) {
    // no number found
    return PARSE_ERROR;
  }

  if (*(cr + 1) != '\n') {
    // printf("lf is not found after cr\n");
    return PARSE_ERROR;
  }
  size_t len = (size_t)(cr - start);
  char num[MAX_HEADER_DIGIT + 1];
  memcpy(num, start, len);
  num[len] = '\0';
  if (strlen(num) < len) {
    // there's \0 somewhere before we add \0
    return PARSE_ERROR;
  }
  u32 result;
  if (str_to_u32(num, &result) != 0) {
    // printf("number parsing failed\n");
    return PARSE_ERROR;
  }

  *num_result = result;

  *pos = (size_t)(cr - s->ptr); // move to \r

  *pos += 2; // move past \n
  return PARSE_COMPLETE;
}

ParseOutcome parse_RESP(Slice *s, ParseResult *pr) {
  size_t pos = 0;

  if (s->len > 0 && *(s->ptr) != '*') {
    return PARSE_ERROR;
  }

  pos++;

  ParseOutcome outcome = read_number_line(s, &pos, &pr->n_args);

  switch (outcome) {
  case PARSE_ERROR:
    return PARSE_ERROR;
  case PARSE_INCOMPLETE:
    return PARSE_INCOMPLETE;
  case PARSE_COMPLETE:
    if (pr->n_args == 0) {
      // printf("commmand must have at least 1 arg\n");
      return PARSE_ERROR;
    }
    if (pr->n_args > MAX_ARG_COUNT) {
      // printf("MAX_ARG_COUNT exceeded\n");
      return PARSE_ERROR;
    }

    for (u32 i = 0; i < pr->n_args; i++) {
      if (pos >= s->len)
        return PARSE_INCOMPLETE;
      if (*(s->ptr + pos) != '$')
        return PARSE_ERROR;

      pos++;
      u32 arg_len;
      ParseOutcome inner_outcome = read_number_line(s, &pos, &arg_len);
      switch (inner_outcome) {
      case PARSE_ERROR:
        return PARSE_ERROR;
      case PARSE_INCOMPLETE:
        return PARSE_INCOMPLETE;
      case PARSE_COMPLETE:
        if (arg_len > MAX_ARG_LEN)
          return PARSE_ERROR;
        if (s->len < pos + arg_len + 2) {
          return PARSE_INCOMPLETE;
        }
        if (*(s->ptr + pos + arg_len) != '\r' ||
            *(s->ptr + pos + arg_len + 1) != '\n') {
          return PARSE_ERROR;
        }
        pr->slices[i].ptr = s->ptr + pos;
        pr->slices[i].len = arg_len;
        pos = pos + arg_len + 2;
      }
    }
    pr->consumed = pos;
    return PARSE_COMPLETE;
  }
  return PARSE_ERROR;
}
