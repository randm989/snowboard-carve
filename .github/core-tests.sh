#!/usr/bin/env bash
# Compiles and runs every test in BoardSim/tests, from the repository root. A test that fails is run once more
# on its own, because a few of them measure time and a busy machine can spoil that.
# Given two numbers, as in `core-tests.sh 2 3`, it runs only the second third of them, for machines that share the work.
# The first time has more minutes, as the longest one shares the machine with three others and would else be stopped and start over.
set -u
part=${1:-1} parts=${2:-1}
out=$(mktemp -d)
export out
one() {
	name=$(basename "$1" .cpp)
	if ! g++ -std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests "$1" -o "$out/$name" 2>"$out/$name.build"; then
		echo "::error file=$1::does not compile"
		cat "$out/$name.build"
		touch "$out/$name.bad"
	elif timeout 1500 "$out/$name" >"$out/$name.log" 2>&1; then
		echo "pass  $name"
	else
		touch "$out/$name.again"
	fi
}
export -f one
# The slowest go first, so that none of them is left running alone at the end.
slow='test_(together|handover|camera|joints|friends|pose|riders)'
{ ls BoardSim/tests/test_*.cpp | grep -E "$slow"; ls BoardSim/tests/test_*.cpp | grep -vE "$slow"; } | awk -v part="$part" -v parts="$parts" 'NR % parts == part % parts' | xargs -P"$(nproc)" -I{} bash -c 'one {}'
for again in "$out"/*.again; do
	[ -e "$again" ] || continue
	name=$(basename "$again" .again)
	if timeout 900 "$out/$name" >"$out/$name.log" 2>&1; then
		echo "pass  $name (the second time, on its own)"
	else
		echo "::error file=BoardSim/tests/$name.cpp::$(grep -m1 FAIL "$out/$name.log" || echo "stopped early")"
		tail -40 "$out/$name.log"
		touch "$out/$name.bad"
	fi
done
! ls "$out"/*.bad >/dev/null 2>&1
