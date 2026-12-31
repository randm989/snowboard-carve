#!/usr/bin/env bash
# Compiles and runs tests of BoardSim/tests, from the repository root, and tells new failures from known ones.
#   core-tests.sh                    all of them
#   core-tests.sh part 2 6           the second of six shares, for machines that share the work
#   core-tests.sh touched <commit>   those that touch what changed since then
# Ends badly only if something new failed, or something that stops a version. BoardSim/tests/which.py decides that.
# A test that fails is run once more on its own, because a few of them measure time and a busy machine can spoil that.
# The first time has more minutes, as it shares the machine with three others and would else be stopped and start over.
# With RESULTS set, what each test said is left in that folder.
set -u
which=BoardSim/tests/which.py
out=$(mktemp -d)
export out RESULTS=${RESULTS:-$out/results}
mkdir -p "$RESULTS"
[ $# = 0 ] && set -- part 1 1
names=$(python3 $which "$@") || exit 1
[ -n "$names" ] || { echo "No test touches this change."; exit 0; }
echo "Running:" $names
one() {
	t=${1%%:*} f=${1/:/+} arg=
	[ "$1" = "$t" ] || arg=${1#*:}
	began=$SECONDS
	if ! g++ -std=c++20 -O2 -pthread -IBoardSim/core -IBoardSim/tests "BoardSim/tests/test_$t.cpp" -o "$out/$f" 2>"$out/$f.build"; then
		{ echo "does not compile"; cat "$out/$f.build"; } | tee "$RESULTS/$f.failed"
	elif timeout 1500 "$out/$f" $arg >"$out/$f.log" 2>&1; then
		echo "pass  $1  $((SECONDS - began)) s" | tee "$RESULTS/$f.ok"
	else
		echo "$1" >"$out/$f.again"
	fi
}
export -f one
printf '%s\n' "$names" | xargs -P"$(nproc)" -I{} bash -c 'one {}'
for again in "$out"/*.again; do
	[ -e "$again" ] || continue
	f=$(basename "$again" .again) name=$(cat "$again") arg=
	case $name in *:*) arg=${name#*:} ;; esac
	if timeout 900 "$out/$f" $arg >"$out/$f.log" 2>&1; then
		echo "pass  $name (the second time, on its own)" | tee "$RESULTS/$f.ok"
	else
		{ echo "stopped early (exit $?)"; cat "$out/$f.log"; } >"$RESULTS/$f.failed"
		tail -40 "$out/$f.log"
	fi
done
python3 $which verdict "$RESULTS"
[ $? != 1 ]
