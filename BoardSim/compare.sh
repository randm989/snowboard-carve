#!/usr/bin/env bash
# Sends the same scripted riders down every level before and after a change, and says what moved: falls,
# clean runs and speed. The tracks of two earlier riders lie in the snow. From anywhere:
#   BoardSim/compare.sh                       the last commit against the files as they are now
#   BoardSim/compare.sh origin/claude/next-clean    any commit or branch against the files as they are now
#   BoardSim/compare.sh main my-branch        two commits
#   BoardSim/compare.sh --switch weight       with a new change switched off, against with it on (core/Trials.h)
#   RIDES=80 BoardSim/compare.sh ...          more riders for each level and skill, for less luck; 24 otherwise
# It cannot judge feel. What a commit or switch gave is kept in BoardSim/build, so asking again is quick.
set -eu
cd "$(dirname "$0")/.."
root=$PWD out=$PWD/BoardSim/build/compare rides=${RIDES:-24}
mkdir -p "$out"

# Builds the comparer against the game in folder $1 and leaves its rides in $out/$2.txt. $3 is a switch to turn off.
ride() {
    local from=$1 key name=$2
    # The comparer is always the one here, so that both sides are measured alike. The scripted rider is the version's own.
    mkdir -p "$out/src-$name"
    cp "$root/BoardSim/playtest/compare.cpp" "$from/BoardSim/playtest/Rider.h" "$out/src-$name/"
    sed -i "s#\.\./tests/Pilot.h#$from/BoardSim/core/Pilot.h#" "$out/src-$name/Rider.h"
    local flags="-std=c++20 -O2 -pthread -I$from/BoardSim/core -I$from/BoardSim/tests"
    key=$( { echo "$rides ${3:-}"; g++ --version; g++ $flags -E -P "$out/src-$name/compare.cpp"; } | sha256sum | cut -c1-32)
    if [ ! -s "$out/$key.txt" ]; then
        g++ $flags "$out/src-$name/compare.cpp" -o "$out/$name"
        "$out/$name" --rows "$rides" ${3:+"$3"} > "$out/$key.part"
        mv "$out/$key.part" "$out/$key.txt"
    fi
    cp "$out/$key.txt" "$out/$name.txt"
}
# The game as it was in commit $1, in a folder of its own.
at() {
    local id
    id=$(git rev-parse --verify --quiet "$1^{commit}") || { echo "no commit called $1" >&2; exit 2; }
    if [ ! -d "$out/tree-$id" ]; then
        rm -rf "$out/part"; mkdir -p "$out/part"
        git archive "$id" BoardSim/core BoardSim/tests BoardSim/playtest | tar -x -C "$out/part"
        mv "$out/part" "$out/tree-$id"
    fi
    echo "$out/tree-$id"
}

if [ "${1:-}" = --switch ]; then
    echo "Without $2 -> with it"
    ride "$root" before "$2"
    ride "$root" after
else
    before=$(at "${1:-HEAD}")
    ride "$before" before
    if [ -n "${2:-}" ]; then after=$(at "$2"); ride "$after" after; else ride "$root" after; fi
    echo "${1:-HEAD} -> ${2:-the files as they are}"
fi
[ -x "$out/after" ] || g++ -std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests BoardSim/playtest/compare.cpp -o "$out/after"
"$out/after" "$out/before.txt" "$out/after.txt"
