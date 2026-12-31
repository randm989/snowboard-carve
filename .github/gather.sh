#!/usr/bin/env bash
# Gathers finished branches into one checked batch, so the PC that builds the game gets one version, not many.
#   .github/gather.sh <branch> [<branch> ...]
# Starts a local branch `batch` at origin/claude/next-clean and merges the branches in the order given. One that
# conflicts, holds something that may not be public, or breaks a test that touches it is left out and named at the end.
# Pushes nothing. When it is good:  git push origin batch:claude/next-clean
set -u
cd "$(git rev-parse --show-toplevel)" || exit 1
[ $# -gt 0 ] || { sed -n '2,6s/^# *//p' "$0"; exit 1; }
[ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "Commit or put away your changes first."; exit 1; }
git fetch -q origin || exit 1
# A copy, because the branches being merged may change these scripts.
tools=$(mktemp -d) && cp .github/core-tests.sh .github/public-scan.sh "$tools"
git checkout -q -B batch origin/claude/next-clean || exit 1
start=$(git rev-parse HEAD) in=() out=()

merge() { git merge -q --no-edit "origin/${1#origin/}" >"$tools/merge" 2>&1; }
for branch; do
	before=$(git rev-parse HEAD)
	if ! git rev-parse -q --verify "origin/${branch#origin/}" >/dev/null; then
		out+=("$branch: there is no such branch")
	elif ! merge "$branch"; then
		out+=("$branch: conflicts in $(git diff --name-only --diff-filter=U | tr '\n' ' ')")
		git merge --abort 2>/dev/null
	elif ! bash "$tools/public-scan.sh" >"$tools/scan"; then
		out+=("$branch: $(head -1 "$tools/scan" | sed 's/::error:://')")
		git reset -q --hard "$before"
	else
		in+=("$branch")
	fi
done

if [ ${#in[@]} -gt 0 ] && ! bash "$tools/core-tests.sh" touched "$start" >"$tools/tests"; then
	echo "The tests fail with all of them in, so they go in one at a time."
	try=("${in[@]}") in=()
	git reset -q --hard "$start"
	for branch in "${try[@]}"; do
		before=$(git rev-parse HEAD)
		if ! merge "$branch"; then
			git merge --abort 2>/dev/null
			out+=("$branch: conflicts once another branch is left out")
		elif bash "$tools/core-tests.sh" touched "$start" >"$tools/tests"; then
			in+=("$branch")
		else
			out+=("$branch: $(grep '::error' "$tools/tests" | sed 's/::error file=//' | tr '\n' ' ')")
			git reset -q --hard "$before"
		fi
	done
fi
echo "In the batch ($(git rev-parse --short HEAD)):"; printf '  %s\n' "${in[@]:-nothing}"
version() { git show "$1:BoardSim/core/Together.h" | grep -oE 'int version = [0-9]+'; }
if ! git diff --quiet origin/ink-rider HEAD -- BoardSim/tests/rides.inc BoardSim/core/Together.h && [ "$(version origin/ink-rider)" = "$(version HEAD)" ]; then
	echo "Look: the ride or the messages between friends changed since ink-rider, and Together::version did not."
fi
echo "Left out:"; printf '  %s\n' "${out[@]:-nothing}"
[ ${#out[@]} -eq 0 ]
