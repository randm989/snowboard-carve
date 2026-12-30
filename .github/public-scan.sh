#!/usr/bin/env bash
# This repository is public. Stops anything that would show a person's computer, a key, or files that may not be
# shared here. Run from the repository root; looks at every file git keeps.
set -u
bad=0
say() { echo "::error::$1"; echo "$2" | cut -c1-160 | head -10; bad=1; }
self=':!.github/public-scan.sh'
found=$(git grep -nIiE '[a-z]:[\\/]+users[\\/]+[a-z]|/(home|Users)/[a-z]+/' -- . "$self" | grep -v 'home/ue4/') && say "A path on somebody's computer" "$found"
found=$(git grep -nIE 'gh[pousr]_[A-Za-z0-9]{30}|github_pat_|sk-[A-Za-z0-9_-]{24}|BEGIN [A-Z ]*PRIVATE KEY|SecurityToken *=' -- . "$self") && say "A key or security token" "$found"
found=$(git ls-files -ci --exclude-standard) && [ -n "$found" ] && say "Files that .gitignore keeps out" "$found"
found=$(git ls-files | grep -iE '\.(fbx|glb|gltf|blend|psd|mp4|mov|exe|dll|lib|pdb|zip|7z|whl|tar|gz)$') && say "Models, film, programs or packages" "$found"
# Whatever its name, a big new file stays in the history for good. The mountain and the look's own files are smaller than this.
found=$(git ls-files -s | awk '{print $2}' | git cat-file --batch-check='%(objectsize) %(objectname)' | awk '$1 > 6000000 {print $2}' | while read -r blob; do git ls-files -s | grep "$blob" | cut -f2; done | sort -u) && [ -n "$found" ] && say "Files over 6 MB" "$found"
exit $bad
