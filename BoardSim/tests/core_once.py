#!/usr/bin/env python3
"""Compiles the whole core once, so that a test only compiles itself: 1 to 3 seconds instead of 30 to 70.
  core_once.py                       brings BoardSim/build/core up to date: about 90 s the first time, 35 s after a change
  core_once.py compile <x.cpp> <out> the same, then compiles one file against it. Exit 3: use the plain way instead
  core_once.py ready                 exit 0 if it is up to date already

The core is made of headers only, so a plain compile turns nearly all of it into machine code again for every test.
Here clang reads all the headers once (a precompiled header), writes their code down as text, and that text is cut into
parts by function name, with a copy of each small function for the parts that call it, so that it can be built in there
as in a plain compile. Only parts whose text changed are compiled again. All of them together make one library.
The code comes out about 1.4 times slower than g++ makes it, so a test that rides for minutes is better off compiled the
plain way: check.sh knows which. Needs clang, lld and llvm of one version. Without them, and on GitHub, tests are compiled the plain way, with g++.
"""
import concurrent.futures, fcntl, glob, hashlib, os, re, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = ROOT + '/BoardSim/build/core'
FLAGS = '-std=c++20 -pthread -w -fPIC -fno-math-errno -IBoardSim/core -IBoardSim/tests'.split()
PARTS = 64
SMALL = 150  # lines: a function up to this long goes along into the parts that call it, to be built in there
JOBS = os.cpu_count() or 4


def sha(text):
    return hashlib.sha256(text if isinstance(text, bytes) else text.encode()).hexdigest()[:24]


def run(*args, **more):
    done = subprocess.run(args, cwd=ROOT, stderr=subprocess.PIPE, text=True, **more)
    if done.returncode:
        raise RuntimeError(f'{args[0]}: {done.stderr[-1500:]}')
    return done.stdout


def key():
    h = hashlib.sha256(open(__file__, 'rb').read())
    for f in sorted(glob.glob(ROOT + '/BoardSim/core/**/*.h', recursive=True)):
        h.update(os.path.relpath(f, ROOT).encode() + open(f, 'rb').read())
    return h.hexdigest()


def type_of(text):
    """The type that a global's line goes on with, such as [3 x %"struct.a b"]."""
    depth = quoted = 0
    for i, c in enumerate(text):
        quoted ^= c == '"'
        if not quoted:
            depth += (c in '[{<(') - (c in ']}>)')
            if c == ' ' and not depth:
                return text[:i]
    return text


NAME = re.compile(r'@("[^"]+"|[\w.$]+)')


def parts(t):
    """The code as text, cut into parts that change only when what is in them does."""
    # Names that count upward would all change with one new word, so name them after what they hold.
    counted = r'(?:\.str|constinit|__cxx_global_array_dtor)(?:\.\d+)?'
    for _ in range(8):
        new = {m[1]: 'k_' + sha(m[2]) for m in re.finditer(rf'^@({counted}) = (.*)$', t, re.M) if not re.search(rf'@{counted}(?![\w.])', m[2])}
        new |= {m[1]: 'k_' + sha(m[2]) for m in re.finditer(rf'^define internal void @({counted})(\(.*?^}})', t, re.M | re.S)}
        if not new:
            break
        t = re.sub(rf'@({counted})(?![\w.])', lambda m: '@' + new.get(m[1], m[1]), t)
    shared, tail, functions, others, aliases, declared = [], [], {}, {}, {}, {}
    lines, i = t.split('\n'), 0
    while i < len(lines):
        l = lines[i]
        i += 1
        if l.startswith('define'):
            j = lines.index('}', i)
            functions[NAME.search(l)[1]] = (re.sub(r' comdat(\([^)]*\))?', '', l).replace('linkonce_odr', 'weak_odr'), '\n'.join(lines[i:j + 1]))
            i = j + 1
        elif l.startswith('@'):
            name, rest = NAME.match(l)[1], re.sub(r', comdat(\([^)]*\))?', '', l.split(' = ', 1)[1]).replace('linkonce_odr', 'weak_odr')
            (aliases if ' alias ' in rest.split('"')[0] else others)[name] = rest
        elif l.startswith('declare'):
            declared[NAME.search(l)[1]] = l
        elif l.startswith(('%', 'target', 'source_filename')):
            shared.append(l)
        elif l.startswith(('attributes', '!')):
            tail.append(l)
    # A class stays together, and so does each run: a part is linked again when one that it builds in has changed.
    about_it = re.compile(r'_ZN[KVRO]*5board(?:7levels_|8missions)?(\d+[A-Za-z_]\w{0,11})')
    own = lambda name: int(sha((about_it.match(name) or [name, name])[1]), 16) % PARTS
    made = [[] for _ in range(PARTS + 1)]  # the last has the data
    inside = {n for n, (head, _) in functions.items() if head.startswith('define internal') and '__cxx_global_var_init' not in n}
    for n in functions:
        if n not in inside:
            made[PARTS if '__cxx_global_var_init' in n else own(n)].append(n)
    target = {n: NAME.search(rest)[1] for n, rest in aliases.items()}
    for n, rest in aliases.items():
        made[own(target[n])].append(n)
    for n, rest in others.items():
        if not rest.startswith(('private', 'internal', 'external', 'available_externally')):
            made[PARTS].append(n)

    def elsewhere(n):
        """What a part needs to know of something that another part has."""
        if n in functions:
            head, code = functions[n]
            if head.startswith('define weak_odr') and code.count('\n') <= SMALL:
                return head.replace('weak_odr', 'available_externally', 1) + '\n' + code
            head = re.sub(r'^define (weak_odr|available_externally) ', 'declare ', head)
            return re.sub(r'( personality .*)? \{$', '', head)
        if n in aliases:
            result, takes = re.match(r'.*?alias (.*?) (\(.*?\)), ptr @', aliases[n]).groups()
            return f'declare {result} @{n}{takes}'
        rest = others[n]
        if rest.startswith(('private', 'internal', 'external', 'available_externally')):
            return f'@{n} = {rest}'
        if ' constant ' in rest and '@' not in rest:
            return f'@{n} = ' + rest.replace('weak_odr', 'available_externally', 1)
        how, kind, value = re.match(r'(.*?)\b(constant|global) (.*)', rest).groups()
        return f'@{n} = external {"thread_local " if "thread_local" in how else ""}{kind} {type_of(value)}'

    for which, names in enumerate(made):
        body, known, ask = [], set(names), []
        for n in sorted(names):
            text = functions[n][0] + '\n' + functions[n][1] if n in functions else f'@{n} = ' + (aliases.get(n) or others[n])
            body.append(text)
            ask += NAME.findall(text)
        about = []
        while ask:
            n = ask.pop()
            if n in known:
                continue
            known.add(n)
            if n in inside or n in functions and functions[n][0].startswith('define available_externally'):
                text = '\n'.join(functions[n])
            elif n in declared:
                text = declared[n]
            elif n in functions or n in aliases or n in others:
                text = elsewhere(n)
            else:
                continue
            about.append(text)
            ask += NAME.findall(text)
        yield '\n'.join(shared + sorted(about) + body + tail)


def compiled(text):
    made = f'{OUT}/parts/{sha(text)}.o'
    if not os.path.exists(made):
        draft = f'{made}.{os.getpid()}'
        run('clang++', '-O2', '-fPIC', '-fno-math-errno', '-c', '-x', 'ir', '-', '-o', draft, input=text)
        os.replace(draft, made)
    os.utime(made)
    return made


def build():
    now = key()
    if ready(now):
        return
    os.makedirs(OUT + '/parts', exist_ok=True)
    with open(OUT + '/lock', 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if ready(now):
            return
        if os.path.exists(OUT + '/key'):
            os.remove(OUT + '/key')
        names = ['algorithm', 'array', 'cmath', 'cstdio', 'cstdlib', 'cstring', 'deque', 'functional', 'map', 'memory', 'random', 'set', 'string', 'vector']
        with open(OUT + '/core.h', 'w') as f:
            f.write('#pragma once\n' + ''.join(f'#include <{n}>\n' for n in names) + ''.join(f'#include "{os.path.basename(h)}"\n' for h in sorted(glob.glob(ROOT + '/BoardSim/core/*.h'))))
        with open(OUT + '/words.cpp', 'w') as f:  # the one thing that only the standard library's own copy has
            f.write('#include <string>\ntemplate class std::allocator<char>;\ntemplate class std::allocator<wchar_t>;\n')
        run('clang++', *FLAGS, '-O2', '-x', 'c++-header', OUT + '/core.h', '-o', OUT + '/core.pch', '-Xclang', '-fmodules-codegen', '-Xclang', '-fpch-codegen', '-Xclang', '-fpch-instantiate-templates')
        text = run('clang++', *FLAGS, '-O2', '-Xclang', '-disable-llvm-passes', '-emit-llvm', '-S', '-c', OUT + '/core.pch', '-o', '-', stdout=subprocess.PIPE)
        with concurrent.futures.ThreadPoolExecutor(JOBS) as pool:
            words = pool.submit(run, 'clang++', *FLAGS, '-O1', '-c', OUT + '/words.cpp', '-o', OUT + '/words.o')
            objects = list(pool.map(compiled, parts(text)))
            words.result()
        run('clang++', '-shared', '-fuse-ld=lld', '-Wl,-Bsymbolic', *objects, OUT + '/words.o', '-pthread', '-o', OUT + '/libcore.new')
        os.replace(OUT + '/libcore.new', OUT + '/libcore.so')
        kept = sorted(glob.glob(OUT + '/parts/*.o'), key=os.path.getmtime, reverse=True)
        for old in kept[PARTS * 8:]:
            os.remove(old)
        with open(OUT + '/key', 'w') as f:
            f.write(now)


def ready(now):
    return os.path.exists(OUT + '/key') and open(OUT + '/key').read() == now


def main():
    what = sys.argv[1] if len(sys.argv) > 1 else ''
    if what == 'ready':
        return 0 if ready(key()) else 1
    if not all(shutil.which(p) for p in ('clang++', 'ld.lld')):
        return 3
    try:
        build()
        if what == 'compile':
            run('clang++', *FLAGS, '-O0', '-U__OPTIMIZE__', '-Xclang', '-fno-validate-pch', '-include-pch', OUT + '/core.pch', sys.argv[2], OUT + '/libcore.so', f'-Wl,-rpath,{OUT}', '-fuse-ld=lld', '-o', sys.argv[3])
    except RuntimeError as why:
        print(why, file=sys.stderr)
        return 3
    return 0


if __name__ == '__main__':
    sys.exit(main())
