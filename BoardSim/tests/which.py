#!/usr/bin/env python3
"""Which core tests to run, and what their failures mean.
  which.py touched [<commit>]   the few that a change touches, compared with where it left claude/next-clean
  which.py levels [<commit>]    one level of each kind, and those that the change touches: see some_levels.h
  which.py must                 the ones a version may never go out without: saves, best times and settings
  which.py part <n> <of>        this machine's share of all of them, shared out evenly by time
  which.py verdict <folder>     tells new failures from known ones, from the files check.sh and core-tests.sh leave:
                                1 if any is new or stops a version, 2 if all are known, 0 if there are none
A name may bring one argument, as in levels:gully.
"""
import collections, glob, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SLOW = 170      # seconds. Slower ones wait for the combined version, unless the test itself was changed
BUDGET = 480    # seconds of tests for one change, about two minutes on four cores
SAMPLE = ['mine-road', 'gully', 'goat-path', 'keyhole', 'park', 'impossible', 'boarder-cross', 'home-run']  # the one of its kind to try; of a kind without one, the first
MUST = ['found', 'marks', 'map', 'spots', 'names']  # what is kept in a player's saves and settings

tests = sorted(re.search(r'test_(\w+)\.cpp', f)[1] for f in glob.glob(HERE + '/test_*.cpp'))
seconds = collections.defaultdict(lambda: 60)
for line in open(HERE + '/seconds.txt'):
    if line.strip() and line[0] != '#':
        name, took = line.split()
        seconds[name] = int(took)


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


def git(*args):
    return subprocess.run(['git', '-C', ROOT, *args], capture_output=True, text=True).stdout.split('\n')


def changed(base):
    if not base:
        base = git('merge-base', 'HEAD', 'origin/claude/next-clean')[0]
    if not base or not git('rev-parse', '-q', '--verify', base + '^{commit}')[0]:
        sys.exit('No such commit to compare with. Try: git fetch origin claude/next-clean')
    return {f for f in git('diff', '--name-only', base) + git('ls-files', '--others', '--exclude-standard') if f}


def few_levels(base):
    kinds, keys = {}, {}
    for key, made, kind, more in re.findall(r'\{CourseId::\w+, "([\w-]+)".*?levels_::(\w+), Rating::(\w+)(.*?)\},', read(ROOT + '/BoardSim/core/Courses.h').split('resting[]')[0]):
        more = [m.strip() for m in more.split(',')[1:]] + [''] * 5  # story, remade, race, file, skills
        kind = 'skills' if more[4] == 'true' else 'race' if more[2] == 'true' else 'story' if more[0] == 'true' else kind
        kinds.setdefault(kind, []).append(key)
        keys[made.lower()] = key
    few = {next((k for k in of if k in SAMPLE), of[0]) for of in kinds.values()}
    for f in changed(base):
        name = os.path.basename(f).split('.')[0]
        if f.startswith('BoardSim/core/levels/') and name.lower() in keys:
            few.add(keys[name.lower()])
        elif f.startswith('Levels/') and name in keys.values():
            few.add(name)
    return sorted(few)


def touched(base):
    files = changed(base)
    core = {os.path.relpath(f, ROOT): read(f) for f in glob.glob(ROOT + '/BoardSim/core/**/*.h', recursive=True)}
    source = {t: read(f'{HERE}/test_{t}.cpp') for t in tests}
    # The names each file includes, without folders and endings.
    names = lambda text: {n.split('/')[-1].split('.')[0] for n in re.findall(r'#include "([^"]+)"', text)}
    uses, within = {t: names(s) for t, s in source.items()}, {f: names(s) for f, s in core.items()}
    keys = dict(re.findall(r'\{CourseId::\w+, "([\w-]+)".*?levels_::(\w+)', core.get('BoardSim/core/Courses.h', '')))
    keys = {level.lower(): key for key, level in keys.items()}
    score = {}  # the lower, the closer to the change

    def want(test, how_close):
        score[test] = min(score.get(test, 99), how_close)

    for f in files:
        name = os.path.basename(f).split('.')[0]
        if re.match(r'BoardSim/tests/test_\w+\.cpp$', f):
            if name[5:] in tests:
                want(name[5:], 0)
        elif re.match(r'BoardSim/tests/\w+\.(h|inc)$', f):
            for t in tests:
                if name in uses[t]:
                    want(t, 2)
        elif f.startswith('BoardSim/core/levels/'):
            if name.lower() in keys:
                want('levels:' + keys[name.lower()], 0)
            for t in ('landings', 'bits', 'flow', 'wild', 'shapes'):
                want(t, 1)
            for t in tests:
                if re.search(rf'CourseId::{name}\b', source[t]):
                    want(t, 2)
        elif f.startswith('BoardSim/core/'):
            snake = re.sub(r'(?<=[a-z])(?=[A-Z])', '_', name).lower()
            for t in tests:
                if t in (snake, snake + 's') or t + 's' == snake:
                    want(t, 0)
            # Tests that name it, or else that name what includes it, and so on outward.
            ring, seen = {name}, {name}
            while ring:
                near = [t for t in tests if uses[t] & ring]
                if near:
                    for t in near:
                        want(t, 1 + len(near) / 20)
                    break
                ring = {os.path.basename(h)[:-2] for h, inside in within.items() if inside & ring} - seen
                seen |= ring
            want('board', 1)  # one quick look at the ride itself
        elif f.startswith('BoardSim/data/scenes/'):
            want('voices', 1), want('duet', 1)
        elif f.startswith('BoardSim/data/'):
            want('mountain', 1), want('lines', 1), want('map', 1)
        elif f.startswith('Levels/'):
            want('own_levels', 1), want('hang', 1)
            if f.endswith('.json') and os.path.exists(ROOT + '/' + f) and '"replaces"' in read(ROOT + '/' + f):  # one of the game's own runs
                want('blasts' if f.endswith('/blasting.json') else 'levels:' + os.path.basename(f)[:-5], 1)  # test_levels leaves Fire in the Hole to test_blasts
    if files & {'BoardSim/core/GameUi.h', 'BoardSim/core/RunDesign.h', 'BoardSim/core/SavedSpot.h', 'BoardSim/core/Places.h'}:
        for t in MUST:
            want(t, 0.5)
    run, later, left = [], [], BUDGET
    for t in sorted(score, key=lambda t: (score[t], seconds[t.split(':')[0]])):
        cost = 30 if ':' in t else seconds[t]
        # A test that was changed itself always runs.
        if score[t] == 0 and (cost < SLOW or f'BoardSim/tests/test_{t}.cpp' in files) or cost < SLOW and cost <= left:
            run.append(t)
            left -= cost
        else:
            later.append(t)
    if later:
        print('Left for the combined version:', *sorted(later), file=sys.stderr)
    return run


def part(n, of):
    shares = [[0, []] for _ in range(of)]
    for t in sorted(tests, key=lambda t: -seconds[t]):
        least = min(shares, key=lambda s: s[0])
        # The longest ones can't be shared out, so give each a machine with little else.
        least[0] += seconds[t] * (3 if seconds[t] > 600 or t == 'trials' else 1)  # that one uses all the processors
        least[1].append(t)
    return shares[n - 1][1]


plain = lambda s: re.sub(r'[-+]?\d+(\.\d+)?', '#', re.sub(r'\s+', ' ', s)).strip()


def verdict(folder):
    known = {}
    for line in read(HERE + '/known-failures.txt').split('\n'):
        if line.strip() and line[0] != '#':
            test, text = line.split(' | ', 1)
            known[test.strip(), plain(text)] = line
    new, old, stops, seen = [], [], [], set()
    for f in sorted(glob.glob(folder + '/**/*.failed', recursive=True)):
        t, text = re.split(r'[.+]', os.path.basename(f))[0], read(f)  # levels+gully.failed is a part of levels
        lines = list(dict.fromkeys(l.strip()[4:].strip() for l in text.split('\n') if re.match(r'\s*FAIL\b', l))) or [text.strip().split('\n')[0] or 'stopped early']
        for l in lines:
            seen.add((t, plain(l)))
            (stops if t in MUST else old if (t, plain(l)) in known else new).append(f'{t} | {l}')
    ran = {os.path.basename(f).rsplit('.', 1)[0] for f in glob.glob(folder + '/**/*.*', recursive=True) if f.endswith(('.ok', '.failed'))}
    # With only some of the levels ridden, a failure that didn't show may still be there on another.
    fixed = [line for k, line in known.items() if k not in seen and k[0] in ran and not os.environ.get('LEVELS')]
    page = []
    for title, lines in (('Stops a version: a player\'s saves could be harmed', stops), ('New failures', new), ('Known failures, still there', old), ('Known failures that are gone: take them out of BoardSim/tests/known-failures.txt', fixed)):
        if lines:
            page += [f'{title} ({len(lines)})', *('  ' + l for l in lines), '']
    page.append(f'{len(ran)} tests ran. ' + ('Nothing new broke.' if not new and not stops else 'Something new broke.'))
    print('\n'.join(page))
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a') as o:
            o.write('```\n' + '\n'.join(page) + '\n```\n')
        for l in (stops + new)[:9]:
            print('::error::' + l)
    if os.environ.get('GITHUB_OUTPUT'):
        with open(os.environ['GITHUB_OUTPUT'], 'a') as o:
            o.write(f'known={len(old)}\n')
    return 1 if new or stops else 2 if old else 0


if __name__ == '__main__':
    what, rest = (sys.argv[1] if len(sys.argv) > 1 else ''), sys.argv[2:]
    if what == 'touched':
        print('\n'.join(touched(rest[0] if rest else None)))
    elif what == 'levels':
        print(' '.join(few_levels(rest[0] if rest else None)))
    elif what == 'must':
        print('\n'.join(MUST))
    elif what == 'part':
        print('\n'.join(part(int(rest[0]), int(rest[1]))))
    elif what == 'verdict':
        sys.exit(verdict(rest[0]))
    else:
        sys.exit(__doc__)
