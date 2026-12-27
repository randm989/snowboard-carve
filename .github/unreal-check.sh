#!/usr/bin/env bash
# Builds the game with Epic's Linux engine and runs its automated tests without graphics, from the repository root.
# Epic's engine is not ours to show, so its output stays on this machine: only lines about our own files and the
# names and results of our tests are printed. Needs EPIC_GHCR_TOKEN in the environment.
set -euo pipefail
image=ghcr.io/epicgames/unreal-engine:dev-slim-5.9
engine=${ENGINE_DIR:-$HOME/ue}
work=$(mktemp -d)
root=$PWD

curl -fsSL -o "$work/crane.tgz" https://github.com/google/go-containerregistry/releases/download/v0.20.6/go-containerregistry_Linux_x86_64.tar.gz
echo "c1d593d01551f2c9a3df5ca0a0be4385a839bd9b86d4a76e18d7b17d16559127  $work/crane.tgz" | sha256sum -c --quiet
tar -xzf "$work/crane.tgz" -C "$work" crane
export DOCKER_CONFIG=$work/docker
if ! echo "$EPIC_GHCR_TOKEN" | "$work/crane" auth login ghcr.io -u "${GITHUB_REPOSITORY_OWNER:-randm989}" --password-stdin >/dev/null 2>&1 ||
	! "$work/crane" digest --platform linux/amd64 "$image" >/dev/null 2>"$work/digest"; then
	echo "::error::Epic's engine can't be fetched. Is GitHub linked to Epic, the invitation to EpicGames accepted, and the token still valid?"
	exit 1
fi
mkdir -p "$engine"
# Straight from the network into files, because the disk can't hold the engine twice.
"$work/crane" export --platform linux/amd64 "$image" - | tar -xf - -C "$engine" --strip-components=3 \
	--exclude='home/ue4/UnrealEngine/Templates' --exclude='home/ue4/UnrealEngine/Samples' \
	--exclude='home/ue4/UnrealEngine/FeaturePacks' home/ue4/UnrealEngine
rm -rf "$DOCKER_CONFIG"
echo "Engine ready: $(du -sh "$engine" | cut -f1), $(df -h --output=avail "$engine" | tail -1 | tr -d ' ') free, ${SECONDS}s"

ours='(Source/SnowboardCarve|Source/HeelsideWindow|BoardSim)/[^ ]*'
if ! "$engine/Engine/Build/BatchFiles/Linux/Build.sh" SnowboardCarveEditor Linux Development \
	"-Project=$root/SnowboardCarve.uproject" -NoUBA >"$work/build.log" 2>&1; then
	{ grep -E "$ours.*[Ee]rror" "$work/build.log" || true; } | sed "s|$root/||g" | sort -u | head -40 | tee "$work/errors"
	# An error in the engine's or a generated file still says which of our lines led there.
	[ -s "$work/errors" ] || { grep -oE "$ours.*(requested here|note: in )" "$work/build.log" || true; grep -oE 'Intermediate/[^ ]*gen\.cpp' "$work/build.log" || true; } | sort -u | head -20
	[ -s "$work/errors" ] || echo "It failed outside our own files; the last kind of message was: $(grep -oE 'Result: .*' "$work/build.log" | tail -1 || true)"
	echo "::error::Does not compile in Unreal: $(head -1 "$work/errors")"
	exit 1
fi
echo "Compiled, ${SECONDS}s"

"$engine/Engine/Binaries/Linux/UnrealEditor-Cmd" "$root/SnowboardCarve.uproject" -nullrhi -unattended -nosplash -nosound \
	-ExecCmds="Automation RunTests SnowboardCarve;Quit" "-ReportExportPath=$work/report" >"$work/run.log" 2>&1 || true
python3 - "$work/report/index.json" <<'P'
import json, os, sys
if not os.path.exists(sys.argv[1]):
    sys.exit("::error::Unreal stopped before the tests ended")
tests = json.load(open(sys.argv[1], encoding="utf-8-sig"))["tests"]
bad = 0
for test in tests:
    name = test["fullTestPath"]
    # The rider's model is not in this repository.
    skip = name.endswith("RiderModelMatchesPose") and not os.path.isdir("Content/Models")
    ok = test["state"] == "Success"
    print("skip " if skip else "pass " if ok else "FAIL ", name)
    if not ok and not skip:
        bad += 1
        for entry in test.get("entries", []):
            if entry["event"]["type"] == "Error":
                print("      ", entry["event"]["message"])
if not tests or bad:
    sys.exit(f"::error::{bad} of {len(tests)} Unreal tests failed")
P
echo "Tests done, ${SECONDS}s"
