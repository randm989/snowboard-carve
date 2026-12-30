#!/usr/bin/env bash
# Compiles and runs every core test at once, and says which failed. From anywhere:
#   BoardSim/check.sh              all of them, except those that passed before with exactly the same code
#   BoardSim/check.sh board pose   only these
#   BoardSim/check.sh --all        all of them, whatever passed before
# Passes are remembered in BoardSim/build, and the output of each test is left there too.
set -u
cd "$(dirname "$0")/.."
out=BoardSim/build/check
mkdir -p "$out"
export out flags="-std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests"
export again=; [ "${1:-}" = --all ] && { again=1; shift; }

one() {
    local t=$1 began=$SECONDS key
    # What the compiler sees, comments and all the headers included, and the data that tests read.
    key=$( { echo "$flags"; g++ --version; g++ $flags -E -P "BoardSim/tests/test_$t.cpp"; cat BoardSim/data/mountain.bin BoardSim/data/scenes/* Levels/*.json; } 2>/dev/null | sha256sum | cut -c1-32)
    if [ -z "$again" ] && [ "$(cat "$out/$t.passed" 2>/dev/null)" = "$key" ]; then echo "same    $t"; return; fi
    rm -f "$out/$t.passed"
    if ! g++ $flags "BoardSim/tests/test_$t.cpp" -o "$out/$t" > "$out/$t.txt" 2>&1; then echo "BROKEN  $t does not compile: $out/$t.txt"; return 1; fi
    if "$out/$t" > "$out/$t.txt" 2>&1; then echo "$key" > "$out/$t.passed"; echo $((SECONDS - began)) > "$out/$t.seconds"; echo "pass    $t  $((SECONDS - began)) s"
    else echo "FAILED  $t (exit $?): $out/$t.txt"; tail -5 "$out/$t.txt" | sed 's/^/        /'; return 1; fi
}
export -f one

# Microsoft's compiler, which builds the game on Windows, refuses a name that hides another. Seen here, it costs seconds.
hides=$(for h in BoardSim/core/*.h; do echo "#include \"${h##*/}\""; done | g++ $flags -Wshadow -fsyntax-only -x c++ - 2>&1 | grep -E "\[-Wshadow\]|error:" | sort -u)
[ -n "$hides" ] && { echo "HIDES   rename these, or Windows won't build:"; echo "$hides" | sed 's/^/        /'; }

names=("$@")
if [ ${#names[@]} = 0 ]; then for f in BoardSim/tests/test_*.cpp; do f=${f##*/test_}; names+=("${f%.cpp}"); done; fi
# The slowest start first, by how long each took last time, so that none is left running alone at the end.
mapfile -t names < <(for t in "${names[@]}"; do echo "$(cat "$out/$t.seconds" 2>/dev/null || echo 999) $t"; done | sort -rn | cut -d' ' -f2)
printf '%s\n' "${names[@]}" | xargs -P "$(nproc 2>/dev/null || echo 4)" -I{} bash -c 'one {}'
failed=$?
[ $failed = 0 ] && echo "All ${#names[@]} good, $SECONDS s" || echo "Some failed, $SECONDS s"
exit $(( failed != 0 || ${#hides} > 0 ))
