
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

exit "$fail"
