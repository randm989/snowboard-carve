#!/usr/bin/env bash
# Compiles and runs core tests, and says which failed and whether that was known. From anywhere:
#   BoardSim/check.sh              the few that touch what you changed since claude/next-clean: use this one
#   BoardSim/check.sh board pose   only these; levels:gully is that one run
#   BoardSim/check.sh --must       those a version may never go out without: saves, best times and settings
#   BoardSim/check.sh --all        every one. Slow: GitHub does it for each combined version, so no thread has to
#   BoardSim/check.sh --every-level ...  the same, with every level in the slow tests, not one of each kind and those you changed
#   BoardSim/check.sh --again ...  the same, but also those that passed before with exactly the same code
# Passes are remembered in BoardSim/build, and the output of each test is left there too.
# With many tests to compile, the game's code is compiled once for all of them: see tests/core_once.py. Numbers can
# come out a hair different that way. If a failure makes no sense, add --plain to have all tests compiled one by one.
# It ends well when all that fails is in tests/known-failures.txt.
set -u
cd "$(dirname "$0")/.."
out=BoardSim/build/check
mkdir -p "$out"
export results=$(mktemp -d)  # what each test of this run said
export out flags="-std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests"
export again= every= alone= fast= LEVELS=
# Compiled by themselves always: one rides for minutes, which g++'s code does faster, and two compare with numbers that g++'s code gave.
export plain="missions own_levels helper"
while :; do case "${1:-}" in --again) again=1 ;; --every-level) every=1 ;; --plain) alone=1 ;; *) break ;; esac; shift; done

one() {
    local t=${1%%:*} arg= f=${1/:/+} began=$SECONDS key
    [ "$1" = "$t" ] || { arg=${1#*:}; export LEVELS=; }
    # What the compiler sees, comments and all the headers included, and the data that tests read.
    key=$( { echo "$flags $LEVELS"; g++ --version; g++ $flags -E -P "BoardSim/tests/test_$t.cpp"; cat BoardSim/data/mountain.bin BoardSim/data/scenes/* Levels/*.json; } 2>/dev/null | sha256sum | cut -c1-32)
    if [ -z "$again" ] && [ "$(cat "$out/$f.passed" 2>/dev/null)" = "$key" ]; then echo "same    $1"; touch "$results/$f.ok"; return; fi
    echo "not yet" > "$out/$f.passed"
    if [ -n "$fast" ] && [[ " $plain " != *" $t "* ]] && python3 BoardSim/tests/core_once.py compile "BoardSim/tests/test_$t.cpp" "$out/$f" > "$out/$f.txt" 2>&1; then
        if "$out/$f" $arg > "$out/$f.txt" 2>&1; then passed "$1" "$f" "$key" "$began"; return; fi
        local code=$?
        { echo "stopped early (exit $code)"; cat "$out/$f.txt"; } > "$results/$f.failed"; echo "FAILED  $1 (exit $code): $out/$f.txt"; return 1
    fi
    if ! g++ $flags "BoardSim/tests/test_$t.cpp" -o "$out/$f" > "$out/$f.txt" 2>&1; then
        echo "BROKEN  $t does not compile: $out/$f.txt"; { echo "does not compile"; cat "$out/$f.txt"; } > "$results/$f.failed"; return 1; fi
    if "$out/$f" $arg > "$out/$f.txt" 2>&1; then
        passed "$1" "$f" "$key" "$began"
    else
        local code=$?
        { echo "stopped early (exit $code)"; cat "$out/$f.txt"; } > "$results/$f.failed"; echo "FAILED  $1 (exit $code): $out/$f.txt"; return 1; fi
}
passed() { echo "$3" > "$out/$2.passed"; touch "$results/$2.ok"; echo $((SECONDS - $4)) > "$out/$2.seconds"; echo "pass    $1  $((SECONDS - $4)) s"; }
export -f one passed

# Microsoft's compiler, which builds the game on Windows, refuses a name that hides another. Seen here, it costs seconds.
for h in BoardSim/core/*.h; do echo "#include \"${h##*/}\""; done | g++ $flags -Wshadow -fsyntax-only -x c++ - 2>&1 | grep -E "\[-Wshadow\]|error:" | sort -u > "$results.hides" &
hiding=$!
hidden() { wait $hiding; hides=$(cat "$results.hides"); [ -n "$hides" ] && { echo "HIDES   rename these, or Windows won't build:"; echo "$hides" | sed 's/^/        /'; }; }

which() { python3 BoardSim/tests/which.py "$@"; }
case "${1:-}" in
    '') picked=$(which touched) || exit 1 ;;
    --all) picked=$(which part 1 1); every=1 ;;
    --must) picked=$(which must) ;;
    *) picked=$(printf '%s\n' "$@") ;;
esac
mapfile -t names < <(printf '%s' "$picked")
[ ${#names[@]} = 0 ] && { echo "No test touches this change."; hidden; exit $(( ${#hides} > 0 )); }
echo "Running: ${names[*]}"
[ -z "$every" ] && LEVELS=$(which levels) && echo "Levels in the slow tests: $LEVELS"
# Compiling all of the game's code pays from about four tests on, or eight if it has never been done here. The first test that
# wants it makes it, while those that don't are on their way.
enough=8; [ -d BoardSim/build/core/parts ] && enough=4
if [ -n "$alone" ]; then :
elif [ ${#names[@]} -ge $enough ]; then fast=1
else python3 BoardSim/tests/core_once.py ready > /dev/null 2>&1 && fast=1; fi
# The slowest start first, by how long each took last time, so that none is left running alone at the end.
mapfile -t names < <(for t in "${names[@]}"; do echo "$(cat "$out/${t/:/+}.seconds" 2>/dev/null || awk -v t="$t" '$1 == t { s = $2 } END { print s ? s : 60 }' BoardSim/tests/seconds.txt) $t"; done | sort -rn | cut -d' ' -f2)
printf '%s\n' "${names[@]}" | xargs -P "$(nproc 2>/dev/null || echo 4)" -I{} bash -c 'one {}'
echo
hidden
which verdict "$results"
result=$?
echo "$SECONDS s"
exit $(( result == 1 || ${#hides} > 0 ))
