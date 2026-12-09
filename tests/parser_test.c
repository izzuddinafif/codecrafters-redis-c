// Unit tests for parse_RESP.
//
// Build & run (from repo root):
//   cb -Isrc -Ivendor/afiflib/include -fsanitize=address,undefined \
//      -fno-omit-frame-pointer tests/parser_test.c src/parser.c \
//      vendor/afiflib/src/str.c
// or via CMake: configure with -DBUILD_TESTS=ON, then `ctest
// --output-on-failure` (the VS Code task "debug: test" does both).
//
// Always run under ASan: the *_exact helpers copy inputs into exact-size heap
// buffers so that any read past the end of the input is reported.

#include "parser.h"
#include "test_util.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// If you choose a max bulk length below 512 MB this file still works:
// the "huge bulk" cases only use values >= 512 MB + 1.

static void run_resp_case(const char *name, Slice input,
                          ParseOutcome expected_outcome, u32 expected_n_args,
                          const Slice *expected_args,
                          size_t expected_consumed) {
  ParseResult pr;
  memset(&pr, 0xAA, sizeof(pr)); // poison to catch fields never written

  ParseOutcome actual = parse_RESP(&input, &pr);

  if (actual != expected_outcome) {
    fprintf(stderr,
            CLR_RED "[FAIL]" CLR_RESET " %s: expected outcome %d, got %d\n",
            name, (int)expected_outcome, (int)actual);
    assert(actual == expected_outcome);
  }

  if (expected_outcome == PARSE_COMPLETE) {
    if (pr.consumed != expected_consumed) {
      fprintf(stderr,
              CLR_RED "[FAIL]" CLR_RESET
                      " %s: expected consumed=%zu, got %zu\n",
              name, expected_consumed, pr.consumed);
      assert(pr.consumed == expected_consumed);
    }
    if (pr.n_args != expected_n_args) {
      fprintf(stderr,
              CLR_RED "[FAIL]" CLR_RESET " %s: expected n_args=%u, got %u\n",
              name, expected_n_args, pr.n_args);
      assert(pr.n_args == expected_n_args);
    }
    for (u32 i = 0; i < expected_n_args; i++) {
      if (!slice_eq(pr.slices[i], expected_args[i])) {
        fprintf(stderr,
                CLR_RED
                "[FAIL]" CLR_RESET
                " %s: arg[%u] mismatch (expected len=%zu, got len=%zu)\n",
                name, i, expected_args[i].len, pr.slices[i].len);
        assert(slice_eq(pr.slices[i], expected_args[i]));
      }
    }
  }

  printf(CLR_GREEN "[PASS]" CLR_RESET " %s\n", name);
}

// Copies `input` into a heap buffer of EXACTLY input.len bytes before parsing.
// Any read at ptr[len] or beyond is then outside the allocation and ASan
// reports it, instead of silently reading the next byte of a string literal.
static void run_resp_case_exact(const char *name, Slice input,
                                ParseOutcome expected_outcome,
                                u32 expected_n_args, const Slice *expected_args,
                                size_t expected_consumed) {
  char *copy = malloc(input.len); // malloc(0) is fine: any read of it is a bug
  if (!copy && input.len > 0) {
    perror("malloc");
    abort();
  }
  if (input.len > 0)
    memcpy(copy, input.ptr, input.len);

  run_resp_case(name, (Slice){.ptr = copy, .len = input.len}, expected_outcome,
                expected_n_args, expected_args, expected_consumed);
  free(copy);
}

// Every strict prefix of a single complete command must be INCOMPLETE.
// Each prefix gets its own exact-size heap buffer.
static void run_all_prefixes(const char *name, Slice full) {
  for (size_t partial = 0; partial < full.len; partial++) {
    char label[160];
    snprintf(label, sizeof label, "%s [prefix %zu/%zu]", name, partial,
             full.len);
    run_resp_case_exact(label, (Slice){.ptr = full.ptr, .len = partial},
                        PARSE_INCOMPLETE, 0, nullptr, 0);
  }
}

int main(void) {
  // 1. Valid basic commands
  {
    const Slice args[] = {SLICE_LIT("PING")};
    const Slice wire = SLICE_LIT("*1\r\n$4\r\nPING\r\n");
    run_resp_case_exact("complete: single arg PING", wire, PARSE_COMPLETE, 1,
                        args, wire.len);
  }
  {
    const Slice args[] = {SLICE_LIT("SET"), SLICE_LIT("mykey"),
                          SLICE_LIT("hello")};
    const Slice wire =
        SLICE_LIT("*3\r\n$3\r\nSET\r\n$5\r\nmykey\r\n$5\r\nhello\r\n");
    run_resp_case_exact("complete: 3-arg SET", wire, PARSE_COMPLETE, 3, args,
                        wire.len);
  }
  {
    const Slice args[] = {SLICE_LIT("ECHO"), SLICE_LIT("hey")};
    const Slice wire = SLICE_LIT("*2\r\n$4\r\nECHO\r\n$3\r\nhey\r\n");
    run_resp_case_exact("complete: ECHO hey", wire, PARSE_COMPLETE, 2, args,
                        wire.len);
  }
  {
    const Slice args[] = {SLICE_LIT("ECHO"), SLICE_LIT("hello world!")};
    const Slice wire = SLICE_LIT("*2\r\n$4\r\nECHO\r\n$12\r\nhello world!\r\n");
    run_resp_case_exact("complete: multi-digit bulk length", wire,
                        PARSE_COMPLETE, 2, args, wire.len);
  }

  // 2. Empty bulk string & binary-safe payloads
  {
    const Slice args[] = {SLICE_LIT("SET"), SLICE_LIT("empty"), SLICE_LIT("")};
    const Slice wire =
        SLICE_LIT("*3\r\n$3\r\nSET\r\n$5\r\nempty\r\n$0\r\n\r\n");
    run_resp_case_exact("complete: empty bulk string ($0)", wire,
                        PARSE_COMPLETE, 3, args, wire.len);
  }
  {
    const Slice raw_payload = {.ptr = "a\r\n\0b", .len = 5};
    const Slice args[] = {SLICE_LIT("SET"), SLICE_LIT("bin"), raw_payload};
    const Slice wire =
        SLICE_LIT("*3\r\n$3\r\nSET\r\n$3\r\nbin\r\n$5\r\na\r\n\0b\r\n");
    run_resp_case_exact("complete: binary payload with CRLF and NUL inside",
                        wire, PARSE_COMPLETE, 3, args, wire.len);
  }

  // 3. Pipelining / extra bytes after a complete command
  {
    const Slice args[] = {SLICE_LIT("PING")};
    const Slice first = SLICE_LIT("*1\r\n$4\r\nPING\r\n");
    const Slice wire = SLICE_LIT("*1\r\n$4\r\nPING\r\n*1\r\n$4\r\nPING\r\n");
    run_resp_case_exact("complete: pipelined second command untouched", wire,
                        PARSE_COMPLETE, 1, args, first.len);
  }
  {
    const Slice args[] = {SLICE_LIT("PING")};
    const Slice first = SLICE_LIT("*1\r\n$4\r\nPING\r\n");
    const Slice wire = SLICE_LIT("*1\r\n$4\r\nPING\r\n*2\r\n$4\r\nEC");
    run_resp_case_exact("complete: first of two, second partial", wire,
                        PARSE_COMPLETE, 1, args, first.len);
  }

  // 4. Max argument boundary (exact MAX_ARG_COUNT)
  {
    char buf[2048];
    size_t off = (size_t)snprintf(buf, sizeof(buf), "*%d\r\n", MAX_ARG_COUNT);
    Slice args[MAX_ARG_COUNT];
    for (int i = 0; i < MAX_ARG_COUNT; i++) {
      memcpy(buf + off, "$1\r\nx\r\n", 7);
      off += 7;
      args[i] = SLICE_LIT("x");
    }
    run_resp_case_exact("complete: exact MAX_ARG_COUNT",
                        (Slice){.ptr = buf, .len = off}, PARSE_COMPLETE,
                        MAX_ARG_COUNT, args, off);
  }

  // 5. Fragmentation: every strict prefix is INCOMPLETE, in exact-size buffers
  run_resp_case_exact("incomplete: zero-length input", (Slice){.len = 0},
                      PARSE_INCOMPLETE, 0, nullptr, 0);
  run_all_prefixes("prefixes: GET key",
                   SLICE_LIT("*2\r\n$3\r\nGET\r\n$3\r\nkey\r\n"));
  run_all_prefixes("prefixes: ECHO hey",
                   SLICE_LIT("*2\r\n$4\r\nECHO\r\n$3\r\nhey\r\n"));
  run_all_prefixes("prefixes: empty bulk",
                   SLICE_LIT("*2\r\n$4\r\nECHO\r\n$0\r\n\r\n"));
  run_all_prefixes("prefixes: binary payload",
                   SLICE_LIT("*2\r\n$4\r\nECHO\r\n$5\r\na\r\n\0b\r\n"));
  run_all_prefixes("prefixes: multi-digit lengths",
                   SLICE_LIT("*1\r\n$12\r\nhello world!\r\n"));
  run_resp_case_exact("incomplete: fewer elements than count",
                      SLICE_LIT("*2\r\n$4\r\nECHO\r\n"), PARSE_INCOMPLETE, 0,
                      nullptr, 0);

  // 6. Array header & count errors
  run_resp_case_exact("error: wrong top-level prefix (+OK)",
                      SLICE_LIT("+OK\r\n"), PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: wrong top-level prefix ($3)",
                      SLICE_LIT("$3\r\nfoo\r\n"), PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: zero array count (*0)", SLICE_LIT("*0\r\n"),
                      PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: negative array count (*-1)", SLICE_LIT("*-1\r\n"),
                      PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: exceeds MAX_ARG_COUNT (*65)",
                      SLICE_LIT("*65\r\n"), PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: malformed array header (*2a)",
                      SLICE_LIT("*2a\r\n$4\r\nPING\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);

  // 7. Bulk string header & payload framing errors
  run_resp_case_exact("error: element not bulk string (:1)",
                      SLICE_LIT("*1\r\n:1\r\n"), PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: negative bulk length ($-1)",
                      SLICE_LIT("*1\r\n$-1\r\n"), PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: malformed bulk length ($4x)",
                      SLICE_LIT("*1\r\n$4x\r\nPING\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: payload longer than declared length",
                      SLICE_LIT("*1\r\n$4\r\nPINGX\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: payload missing CR before LF",
                      SLICE_LIT("*1\r\n$4\r\nPINGX\n"), PARSE_ERROR, 0, nullptr,
                      0);
  run_resp_case_exact("error: payload has CR but wrong LF byte",
                      SLICE_LIT("*1\r\n$4\r\nPING\rX"), PARSE_ERROR, 0, nullptr,
                      0);
  run_resp_case_exact("incomplete: payload present, CRLF missing",
                      SLICE_LIT("*1\r\n$4\r\nPING"), PARSE_INCOMPLETE, 0,
                      nullptr, 0);
  run_resp_case_exact("incomplete: payload present, only CR",
                      SLICE_LIT("*1\r\n$4\r\nPING\r"), PARSE_INCOMPLETE, 0,
                      nullptr, 0);

  // 8. Header digit window (u32 => max 10 digits)
  run_resp_case_exact("incomplete: 10 digits, no CR yet",
                      SLICE_LIT("*1234567890"), PARSE_INCOMPLETE, 0, nullptr,
                      0);
  run_resp_case_exact("error: 11 digits, no CR", SLICE_LIT("*12345678901"),
                      PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: 11-digit array count",
                      SLICE_LIT("*12345678901\r\n"), PARSE_ERROR, 0, nullptr,
                      0);
  run_resp_case_exact("error: long digit run without CR",
                      SLICE_LIT("*111111111111111111111111111111"), PARSE_ERROR,
                      0, nullptr, 0);

  // 9. Header line endings
  run_resp_case_exact("incomplete: header CR is last byte", SLICE_LIT("*1\r"),
                      PARSE_INCOMPLETE, 0, nullptr, 0);
  run_resp_case_exact("error: header CR followed by non-LF", SLICE_LIT("*1\rX"),
                      PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: bare LF line ending in header",
                      SLICE_LIT("*1\n$4\r\nPING\r\n"), PARSE_ERROR, 0, nullptr,
                      0);
  run_resp_case_exact("incomplete: bulk header CR is last byte",
                      SLICE_LIT("*1\r\n$4\r"), PARSE_INCOMPLETE, 0, nullptr, 0);
  run_resp_case_exact("error: bulk header CR followed by non-LF",
                      SLICE_LIT("*1\r\n$4\rX"), PARSE_ERROR, 0, nullptr, 0);

  // 10. Number format: digits only (no sign, no space, not empty)
  run_resp_case_exact("error: empty array count (*\\r\\n)", SLICE_LIT("*\r\n"),
                      PARSE_ERROR, 0, nullptr, 0);
  run_resp_case_exact("error: plus sign in count (*+1)",
                      SLICE_LIT("*+1\r\n$4\r\nPING\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: space in count (* 1)",
                      SLICE_LIT("* 1\r\n$4\r\nPING\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: empty bulk length ($\\r\\n)",
                      SLICE_LIT("*1\r\n$\r\nPING\r\n"), PARSE_ERROR, 0, nullptr,
                      0);
  run_resp_case_exact("error: plus sign in bulk length ($+4)",
                      SLICE_LIT("*1\r\n$+4\r\nPING\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);

  // 11. u32 overflow while accumulating digits
  run_resp_case_exact("error: bulk length overflows u32 (4294967296)",
                      SLICE_LIT("*1\r\n$4294967296\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: bulk length 9999999999",
                      SLICE_LIT("*1\r\n$9999999999\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);

  // 12. Huge declared bulk length must fail IMMEDIATELY, not wait as INCOMPLETE
  //     (CVE-2021-32675 class). Assumes your max bulk size is <= 512 MB.
  run_resp_case_exact("error: bulk length 536870913 (> 512 MB), no data yet",
                      SLICE_LIT("*1\r\n$536870913\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);
  run_resp_case_exact("error: bulk length u32 max, no data yet",
                      SLICE_LIT("*1\r\n$4294967295\r\n"), PARSE_ERROR, 0,
                      nullptr, 0);

  puts("\n" CLR_GREEN "All parse_RESP tests passed!" CLR_RESET);
  return 0;
}
