# shellcheck shell=bash
# Shared helpers for tools/cc-*. Sourced, not executed.

CC_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
CC_TOOLS="$CC_ROOT/tools"
CC_DIR="$CC_ROOT/.cc"

# shellcheck source=cc.conf
source "$CC_TOOLS/cc.conf" # CC_TESTER_URL, CC_COURSE_URL

CC_TESTER_NAME="$(basename "$CC_TESTER_URL" .git)"
CC_COURSE_NAME="$(basename "$CC_COURSE_URL" .git)"
CC_TESTER_DIR="$CC_DIR/$CC_TESTER_NAME"
CC_COURSE_DIR="$CC_DIR/$CC_COURSE_NAME"
CC_TESTER_BIN="$CC_TESTER_DIR/dist/main.out"
CC_COURSE_YML="$CC_COURSE_DIR/course-definition.yml"
CC_PASSED="$CC_DIR/passed.txt"

cc_die() {
  printf 'error: %s\n' "$*" >&2
  exit 1
}

cc_require_course() {
  [[ -f "$CC_COURSE_YML" ]] || cc_die "$CC_COURSE_YML not found. Run tools/cc-update first."
}

# One TSV line per stage, in file order: N, slug, extension, name, difficulty.
# Base stages have no primary_extension_slug and are reported as "base".
cc_stages_tsv() {
  cc_require_course
  python3 -I - "$CC_COURSE_YML" <<'PY'
import sys, yaml
with open(sys.argv[1], encoding="utf-8") as f:
    d = yaml.safe_load(f)
for i, s in enumerate(d["stages"], 1):
    ext = s.get("primary_extension_slug") or "base"
    print("\t".join([str(i), s["slug"], ext, s["name"], s.get("difficulty", "")]))
PY
}

# Prints the slug of the first stage not in .cc/passed.txt (the one cc-list
# marks NEXT), or nothing if every stage is passed.
cc_next_slug() {
  cc_stages_tsv | awk -F'\t' -v passed_file="$CC_PASSED" '
    BEGIN { while ((getline line < passed_file) > 0) passed[line] = 1 }
    !found && !($2 in passed) { print $2; found = 1 }'
}

# Prints $1 lowercased, or the NEXT stage's slug when $1 is "next".
cc_resolve_slug() {
  local slug="${1,,}"
  if [[ "$slug" == next ]]; then
    slug="$(cc_next_slug)"
    [[ -n "$slug" ]] || cc_die "every stage is already in .cc/passed.txt, so nothing is next"
    echo "==> next stage: $slug" >&2
  fi
  printf '%s\n' "$slug"
}

# Prints the TSV row for slug $1, or nothing if unknown.
cc_stage_row() {
  cc_stages_tsv | awk -F'\t' -v s="$1" '$2 == s'
}

# Prints the 5 stages whose slug or name best match $1.
cc_suggest() {
  cc_stages_tsv | python3 -I -c '
import sys, difflib
q = sys.argv[1].lower()
ratio = lambda a, b: difflib.SequenceMatcher(None, a, b).ratio()
scored = []
for line in sys.stdin:
    n, slug, ext, name, _ = line.rstrip("\n").split("\t")
    lname = name.lower()
    score = max([ratio(q, slug), ratio(q, lname)] + [ratio(q, w) for w in lname.split()])
    if q in slug or q in lname:
        score += 1
    scored.append((-score, int(n), slug, ext, name))
for _, n, slug, ext, name in sorted(scored)[:5]:
    print(f"  {slug:<5} #{n:<4} [{ext}] {name}")
' "$1"
}
