
set -u

DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BIN=${1:-"$DIR/../build/bminor.exe"}
TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/bminor-tests.XXXXXX") || exit 1
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM

fail=0

run_expect_status() {
    expected=$1
    label=$2
    shift 2

    "$@" >"$TMP_DIR/stdout" 2>"$TMP_DIR/stderr"
    actual=$?
    if [ "$actual" -eq "$expected" ]; then
        echo "PASS $label"
    else
        echo "FAIL $label (expected exit $expected, got $actual)"
        cat "$TMP_DIR/stderr"
        fail=1
    fi
}

run_expect_status 0 "valid.bminor" "$BIN" "$DIR/valid.bminor" --no-ansi
run_expect_status 1 "lexer_errors.bminor (errors detected)" "$BIN" "$DIR/lexer_errors.bminor" --no-ansi
run_expect_status 1 "parser_errors.bminor (errors detected)" "$BIN" "$DIR/parser_errors.bminor" --no-ansi

run_expect_status 0 "HTML output creation" "$BIN" "$DIR/valid.bminor" --html "$TMP_DIR/highlighted.html" --no-ansi
if [ -s "$TMP_DIR/highlighted.html" ] && grep -q '<pre>' "$TMP_DIR/highlighted.html"; then
    echo "PASS HTML output content"
else
    echo "FAIL HTML output content"
    fail=1
fi

run_expect_status 2 "HTML output path error" "$BIN" "$DIR/valid.bminor" --html "$TMP_DIR/missing-dir/out.html" --no-ansi
if grep -q 'cannot create HTML output file' "$TMP_DIR/stderr"; then
    echo "PASS HTML output error message"
else
    echo "FAIL HTML output error message"
    fail=1
fi

# ---------------------------------------------------------------- phase 2
# Semantic analysis: errors give exit 1, warnings/infos alone never do.
run_expect_status 1 "semantic_errors.bminor (errors detected)" "$BIN" "$DIR/semantic_errors.bminor" --no-ansi
for expected in \
    "3:1: semantic error: redeclaration of 'g'" \
    "duplicate parameter 'a'" \
    "use of undeclared identifier 'missing'" \
    "use of 'later' before its declaration" \
    "redefinition of function 'dup'" \
    "8:5: info: variable 'unused' is declared but never read" \
    "9:5: warning: variable 'g' shadows" \
    "13:11: warning: variable 'h' is used before being initialized"
do
    if grep -qF "$expected" "$TMP_DIR/stderr"; then
        echo "PASS semantic message: $expected"
    else
        echo "FAIL semantic message: $expected"
        fail=1
    fi
done

run_expect_status 0 "valid.bminor stays free of semantic errors" "$BIN" "$DIR/valid.bminor" --no-ansi
run_expect_status 0 "strict forward mode on valid.bminor" "$BIN" "$DIR/valid.bminor" --no-ansi --strict-forward

run_expect_status 0 "--symbols" "$BIN" "$DIR/valid.bminor" --no-ansi --symbols
if grep -q "Function Scope \[main\]" "$TMP_DIR/stdout"; then
    echo "PASS --symbols output"
else
    echo "FAIL --symbols output"
    fail=1
fi

run_expect_status 0 "--hover" "$BIN" "$DIR/valid.bminor" --no-ansi --hover 13:5
if grep -q "variable 'i': integer" "$TMP_DIR/stdout"; then
    echo "PASS --hover output"
else
    echo "FAIL --hover output"
    fail=1
fi

run_expect_status 0 "--complete" "$BIN" "$DIR/valid.bminor" --no-ansi --complete 16:20:to
if grep -q "^total" "$TMP_DIR/stdout"; then
    echo "PASS --complete output"
else
    echo "FAIL --complete output"
    fail=1
fi

run_expect_status 2 "--hover with a malformed position" "$BIN" "$DIR/valid.bminor" --no-ansi --hover abc

# Unit tests (optional second argument, or next to the CLI binary).
UNIT=${2:-"$(dirname -- "$BIN")/semantic_tests"}
[ -x "$UNIT" ] || UNIT="$UNIT.exe"
if [ -x "$UNIT" ]; then
    "$UNIT" >"$TMP_DIR/unit" 2>&1
    if [ $? -eq 0 ]; then
        echo "PASS semantic unit tests ($(tail -n 1 "$TMP_DIR/unit"))"
    else
        echo "FAIL semantic unit tests"
        cat "$TMP_DIR/unit"
        fail=1
    fi
fi

exit "$fail"
