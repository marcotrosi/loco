#!/bin/sh
# usage: tst/run.sh <path to loco>

BIN=${1:-bin/loco}
TMP=$(mktemp -d) || exit 1
trap 'rm -rf "$TMP"' EXIT
pass=0
fail=0

# check <name> <expected exit code> <expected output, printf format> <input, printf format> [loco args...]
check()
{
   name=$1; code=$2; expected=$3; input=$4
   shift 4
   printf "$input" > "$TMP/in"
   printf "$expected" > "$TMP/expected"
   "$BIN" "$@" < "$TMP/in" > "$TMP/out" 2> "$TMP/err"
   result $? "$code" "$name"
}

# result <actual exit code> <expected exit code> <name>, compares $TMP/out with $TMP/expected
result()
{
   if [ "$1" -eq "$2" ] && cmp -s "$TMP/expected" "$TMP/out"; then
      pass=$((pass + 1))
   else
      fail=$((fail + 1))
      echo "FAIL: $3 (exit code $1, expected $2)"
      diff "$TMP/expected" "$TMP/out"
   fi
}

demo='abcone\nabctwo\nabcthree\n'
tree='foo/\nfoo/abc\nfoo/def\nfoo/ghi\n'

# README examples
check "-p"                     0 'abc\n'                      "$demo"            -p
check "-d"                     0 'one\ntwo\nthree\n'          "$demo"            -d
check "-r"                     0 '___one\n___two\n___three\n' "$demo"            -r _
check "-R"                     0 'p-one\np-two\np-three\n'    "$demo"            -R p-
check "-s -R"                  0 'foo/\n├─ abc\n├─ def\n├─ ghi\n' "$tree"        -s -R '├─ '

# -s and -i
hdr='header\nab1\nab2\nab3\n'
check "-s -d"                  0 'foo/\nabc\ndef\nghi\n'      "$tree"            -s -d
check "-s -r"                  0 'foo/\n____abc\n____def\n____ghi\n' "$tree"     -s -r _
check "-s -p"                  0 'foo/\n'                     "$tree"            -s -p
check "-i -d"                  0 'header\n1\n2\n3\n'          "$hdr"             -i -d
check "-i -p"                  0 'ab\n'                       "$hdr"             -i -p
check "-i -r"                  0 'header\n__1\n__2\n__3\n'    "$hdr"             -i -r _
check "-i -R"                  0 'header\nx1\nx2\nx3\n'       "$hdr"             -i -R x
check "-i -s -d"               0 'header\nab1\n2\n3\n'        "$hdr"             -i -s -d
check "-i -s -r"               0 'header\nab1\n__2\n__3\n'    "$hdr"             -i -s -r _

# -i with nothing left to compare (used to hang)
check "-i one line -d"         0 'abc\n'                      'abc\n'            -i -d
check "-i one line -p"         0 '\n'                         'abc\n'            -i -p
check "-i one line -r"         0 'abc\n'                      'abc\n'            -i -r _
check "-i one line -R"         0 'abc\n'                      'abc\n'            -i -R x
check "-i -s one line"         0 'abc\n'                      'abc\n'            -i -s -d

# no common string
check "none -p"                0 '\n'                         'abc\nxyz\n'       -p
check "none -d"                0 'abc\nxyz\n'                 'abc\nxyz\n'       -d
check "none -R"                0 'abc\nxyz\n'                 'abc\nxyz\n'       -R x
check "empty line in between"  0 'ab1\n\nab2\n'               'ab1\n\nab2\n'     -d

# empty input: no lines out, -p still prints the (empty) common string
check "empty input -d"         0 ''                           ''                 -d
check "empty input -r"         0 ''                           ''                 -r _
check "empty input -R"         0 ''                           ''                 -R x
check "empty input -p"         0 '\n'                         ''                 -p
check "empty input -i -d"      0 ''                           ''                 -i -d

# line splitting
check "no final newline"       0 '1\n2\n'                     'ab1\nab2'         -d
check "empty last line"        0 'ab1\nab2\n\n'               'ab1\nab2\n\n'     -d
check "CRLF"                   0 '1\r\n2\r\n'                 'ab1\r\nab2\r\n'   -d

# byte 0xFF is data, not end of input
check "0xFF in line"           0 '1\n\377x\n3\n'              'ab1\nab\377x\nab3\n' -d
check "0xFF in prefix"         0 '1\n2\n'                     '\377a1\n\377a2\n' -d
check "0xFF after newline"     0 'ab1\n\377\n'                'ab1\n\377\n'      -d

# UTF-8: the common string never ends inside a character, -r works per character
check "UTF-8 shared first byte -d" 0 'äb\növ\n'               'äb\növ\n'         -d
check "UTF-8 shared first byte -p" 0 '\n'                     'äb\növ\n'         -p
check "UTF-8 shared first byte -R" 0 'äb\növ\n'               'äb\növ\n'         -R x
check "UTF-8 common char -d"   0 'a\nb\n'                     'äa\näb\n'         -d
check "UTF-8 common char -p"   0 'ä\n'                        'äa\näb\n'         -p
check "UTF-8 -r per character" 0 '_a\n_b\n'                   'äa\näb\n'         -r _
check "UTF-8 3 bytes, 2 shared" 0 '€1\n₤2\n'                  '€1\n₤2\n'         -d
check "UTF-8 4 bytes, 3 shared" 0 '😀1\n😁2\n'                 '😀1\n😁2\n'        -d
check "UTF-8 4 bytes common"   0 '1\n2\n'                     '😀1\n😀2\n'        -d
check "multi-byte -r"          0 'foo/\n────abc\n────def\n────ghi\n' "$tree"    -s -r ─
check "multi-byte -r, UTF-8 text" 0 '──1\n──2\n'              'äö1\näö2\n'       -r ─

# option values
check "-r empty"               6 ''                           "$demo"            -r ''
check "-r two characters"      6 ''                           "$demo"            -r _x
check "-r two UTF-8 characters" 6 ''                          "$demo"            -r ──
check "-r incomplete UTF-8"    6 ''                           "$demo"            -r "$(printf '\342\224')"
check "-r continuation byte"   6 ''                           "$demo"            -r "$(printf '\200')"
long=$(printf '%0600d' 0)
check "600 character -R"       0 "${long}one\n${long}two\n${long}three\n" "$demo" -R "$long"
check "-R empty"               0 'one\ntwo\nthree\n'          "$demo"            -R ''

# file arguments and stdin
printf 'ab1\nab2\n' > "$TMP/file"
check "file, other stdin"      0 '1\n2\n'                     'ignored\n'        -d "$TMP/file"
check "file, empty stdin"      0 '1\n2\n'                     ''                 -d "$TMP/file"
check "- reads stdin"          0 '1\n2\n'                     'ab1\nab2\n'       -d -
check "too many files"         3 ''                           ''                 -d "$TMP/file" "$TMP/file"
check "missing file"           4 ''                           ''                 -d "$TMP/missing"
check "directory"              10 ''                          ''                 -d "$TMP"

# write error: closed stdout works everywhere, /dev/full only exists on some systems
: > "$TMP/expected"
: > "$TMP/out"
"$BIN" -d "$TMP/file" >&- 2> "$TMP/err"
result $? 11 "closed stdout"
if [ -c /dev/full ]; then
   "$BIN" -d "$TMP/file" > /dev/full 2> "$TMP/err"
   result $? 11 "full disk"
else
   echo "SKIP: full disk (no /dev/full)"
fi

# more than one memory block (64 KiB, 256 lines)
i=1
while [ "$i" -le 20000 ]; do echo "a_common_prefix_$i"; i=$((i + 1)); done > "$TMP/in"
sed 's/^a_common_prefix_//' "$TMP/in" > "$TMP/expected"
"$BIN" -d < "$TMP/in" > "$TMP/out" 2> "$TMP/err"
result $? 0 "large input"

# options
check "-v"                     0 'VERSION: 0.2\n'             ''                 -v
"$BIN" -h > "$TMP/full" 2> "$TMP/err"
code=$?
head -n 1 "$TMP/full" > "$TMP/out"
printf 'USAGE: loco [-vhpdis] [-r <char>] [-R <string>] [file]\n' > "$TMP/expected"
result $code 0 "-h prints help to stdout"
check "no action, stdin"       5 ''                           "$demo"
check "no action, file"        5 ''                           ''                 "$TMP/file"
check "only -s"                5 ''                           "$demo"            -s
check "-p and -d"              9 ''                           "$demo"            -p -d
check "-p -d before file"      9 ''                           ''                 -p -d "$TMP/missing"
check "-r and -R"              9 ''                           "$demo"            -r _ -R x
check "-r without value"       6 ''                           "$demo"            -r
check "-R without value"       7 ''                           "$demo"            -R
check "unknown option"         8 ''                           "$demo"            -x

echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
