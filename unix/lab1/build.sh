#!/bin/sh

fail() {
    printf '%s\n' "$2" >&2
    exit "$1"
}

[ "$#" -eq 1 ] || fail 2 "Usage: sh build.sh SOURCE"
case $1 in
    /*) source_path=$1 ;;
    *) source_path=$PWD/$1 ;;
esac
[ -f "$source_path" ] && [ -r "$source_path" ] || fail 2 "Cannot read: $source_path"
case $source_path in
    *.c) compiler=cc ;;
    *.cpp|*.cc|*.cxx) compiler=c++ ;;
    *) fail 2 "Expected a .c, .cpp, .cc, or .cxx source file." ;;
esac

output=$(awk '
    match($0, /^[[:blank:]]*\/\/[[:blank:]]*Output:[[:blank:]]*/) {
        name = substr($0, RLENGTH + 1)
        sub(/[[:space:]]+$/, "", name)
        count++
    }
    END { if (count != 1) exit 1; print name }
' "$source_path") || fail 3 "Expected exactly one // Output: name comment."
case $output in
    ''|.|..|*/*|"${source_path##*/}") fail 3 "Invalid output name: $output" ;;
esac
destination=${source_path%/*}/$output
[ ! "$source_path" -ef "$destination" ] || fail 3 "Output points to the source file: $destination"

tmp=
compiler_pid=
starting=1
interrupted=0

interrupt() {
    interrupted=$1
    [ "$starting" -eq 1 ] || exit "$interrupted"
}

cleanup() {
    trap '' HUP INT QUIT TERM
    if [ -n "$compiler_pid" ]; then
        # The group may not exist yet if setsid has not started.
        kill -KILL "-$compiler_pid" 2>/dev/null || kill -KILL "$compiler_pid" 2>/dev/null || :
        wait "$compiler_pid" 2>/dev/null || :
    fi
    [ -z "$tmp" ] || rm -rf "$tmp" || fail 7 "Cannot remove: $tmp"
}

trap cleanup 0
trap 'interrupt 129' HUP
trap 'interrupt 130' INT
trap 'interrupt 131' QUIT
trap 'interrupt 143' TERM

# Let mktemp return its path if a signal arrives during startup.
tmp=$(trap '' HUP INT QUIT TERM; mktemp -d) || fail 4 "Cannot create a temporary directory."
case $tmp in /*) ;; *) tmp=$PWD/$tmp ;; esac
[ "$interrupted" -eq 0 ] || exit "$interrupted"

# With job control off, setsid keeps this PID as the new group ID.
set +m
(
    cd "$tmp" || exit 1
    TMPDIR=$tmp exec setsid "$compiler" "$source_path" -o program
) >&2 &
compiler_pid=$!
starting=0
[ "$interrupted" -eq 0 ] || exit "$interrupted"

wait "$compiler_pid"
status=$?
compiler_pid=
[ "$status" -eq 0 ] || fail 5 "Compilation failed (compiler status: $status)."

mv -fT "$tmp/program" "$destination" || fail 6 "Cannot move result to: $destination"
printf '%s\n' "$destination"
