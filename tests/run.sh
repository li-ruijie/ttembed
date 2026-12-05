#!/usr/bin/env bash
# Regression tests for ttembed. Usage: tests/run.sh path/to/ttembed
#
# Each fixture is a minimal sfnt file built byte by byte. The OS/2 table is 96 zero bytes apart from
# fsType at offset 8, so its checksum is 0x01080000 while fsType is 0x0108 and 0 once it is cleared.

set -u
bin=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Relative names keep MSYS from rewriting the paths handed to a native Windows build.
cd "$tmp" || exit 1
fail=0

hex() { for b in "$@"; do printf "\\$(printf %03o "0x$b")"; done; }
zeros() { head -c "$1" /dev/zero; }
bytes() { od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n'; }

# OTTO font with a CFF table whose directory record holds 0xFF bytes ahead of the OS/2 record.
# Layout is the header (12), two records (32), CFF data at 44 (4), and OS/2 data at 48 (96).
font_with_os2() { # $1 = file, $2 $3 = fsType bytes, $4-$7 = OS/2 checksum bytes
    {
        hex 4f 54 54 4f 00 02 00 20 00 01 00 00
        hex 43 46 46 20 ff ff ff ff 00 00 00 2c 00 00 00 04
        hex 4f 53 2f 32 "$4" "$5" "$6" "$7" 00 00 00 30 00 00 00 60
        hex ff ff ff ff
        zeros 8; hex "$2" "$3"; zeros 86
    } > "$1"
}

check() { # $1 = description, $2 = actual, $3 = expected
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        echo "FAIL  $1"
        echo "      expected: $3"
        echo "      actual:   $2"
        fail=1
    fi
}

# Restricted font is cleared, its OS/2 checksum is recalculated, and nothing is reported.
f=restricted.otf
font_with_os2 "$f" 01 08 01 08 00 00
err=$("$bin" "$f" 2>&1 >/dev/null); rc=$?
check "restricted: no error" "$err" ""
check "restricted: exit status" "$rc" "0"
check "restricted: fsType cleared" "$(bytes "$f" 56 2)" "0000"
check "restricted: OS/2 checksum" "$(bytes "$f" 32 4)" "00000000"

# Dry run reports the restricted font and leaves it unchanged.
f=dryrun.otf
font_with_os2 "$f" 01 08 01 08 00 00
cp "$f" "dryrun.orig"
out=$("$bin" -n "$f" 2>"err"); rc=$?
check "dry run: report" "$out" "fstype=0108 $f"
check "dry run: exit status" "$rc" "0"
check "dry run: no error" "$(cat "err")" ""
cmp -s "$f" "dryrun.orig"
check "dry run: file unchanged" "$?" "0"

# Already installable font is left alone without any message.
f=installable.otf
font_with_os2 "$f" 00 00 00 00 00 00
cp "$f" "installable.orig"
out=$("$bin" "$f" 2>&1); rc=$?
check "installable: no output" "$out" ""
check "installable: exit status" "$rc" "0"
cmp -s "$f" "installable.orig"
check "installable: file unchanged" "$?" "0"

# Font whose only table is CFF reports the missing OS/2 table.
f=no-os2.otf
{ hex 4f 54 54 4f 00 01 00 10 00 00 00 00; hex 43 46 46 20 ff ff ff ff 00 00 00 1c 00 00 00 04
  hex ff ff ff ff; } > "$f"
err=$("$bin" "$f" 2>&1 >/dev/null); rc=$?
check "no OS/2: error" "$err" "$f: No OS/2 table"
check "no OS/2: exit status" "$rc" "1"

# File with an unknown sfnt version is rejected.
f=not-font.otf
hex 00 00 00 00 00 00 00 00 00 00 00 00 > "$f"
err=$("$bin" "$f" 2>&1 >/dev/null); rc=$?
check "not a font: error" "$err" "$f: Not TTF/OTF"
check "not a font: exit status" "$rc" "1"

# OS/2 as the last table, 94 bytes long with no padding after it. The checksum treats the missing
# bytes as zeros, as the OpenType specification does.
os2_at_end() { # $1 = file, $2 = OS/2 length byte in the directory
    {
        hex 4f 54 54 4f 00 02 00 20 00 01 00 00
        hex 43 46 46 20 ff ff ff ff 00 00 00 2c 00 00 00 04
        hex 4f 53 2f 32 01 08 00 00 00 00 00 30 00 00 00 "$2"
        hex ff ff ff ff
        zeros 8; hex 01 08; zeros 84
    } > "$1"
}
f=unpadded.otf
os2_at_end "$f" 5e
err=$("$bin" "$f" 2>&1 >/dev/null); rc=$?
check "unpadded: no error" "$err" ""
check "unpadded: exit status" "$rc" "0"
check "unpadded: fsType cleared" "$(bytes "$f" 56 2)" "0000"
check "unpadded: OS/2 checksum" "$(bytes "$f" 32 4)" "00000000"
check "unpadded: size unchanged" "$(wc -c < "$f" | tr -d ' ')" "142"

# A directory that claims more OS/2 bytes than the file holds is rejected before anything is written.
f=truncated.otf
os2_at_end "$f" 60
cp "$f" truncated.orig
err=$("$bin" "$f" 2>&1 >/dev/null); rc=$?
check "truncated: error" "$err" "$f: Malformed TTF"
check "truncated: exit status" "$rc" "1"
cmp -s "$f" truncated.orig
check "truncated: file unchanged" "$?" "0"

# A failure on one file fails the run without stopping the files after it.
font_with_os2 later.otf 01 08 01 08 00 00
"$bin" not-font.otf later.otf 2>/dev/null; rc=$?
check "mixed: exit status" "$rc" "1"
check "mixed: later file cleared" "$(bytes later.otf 56 2)" "0000"

# A missing file is an error too.
"$bin" missing.otf 2>/dev/null; rc=$?
check "missing file: exit status" "$rc" "1"

exit $fail
