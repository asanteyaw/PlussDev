# Compiles and runs the examples of hand-authored API pages and compares what they print with the "### Output" block under
# each one. It is the check that catches a behaviour change a header signature cannot show: the example still compiles, but
# prints something else.
#
#   python3 tools/docs_examples.py PlussMic/docs/sphinx/api/registry/begin.md     one or more pages
#   python3 tools/docs_examples.py --class Registry                               every hand-authored page of a class
#   python3 tools/docs_examples.py --class Registry --check                       exit 1 on any mismatch, failure to build or run
#   python3 tools/docs_examples.py --class Registry --write                       paste the real output into the pages
#   python3 tools/docs_examples.py --all                                          every hand-authored page (slow)
#
# An example is the ```cpp block after an "Example N." line; the code runs as the body of main() after
# `#include <pluss/pluss.h>` and `<iostream>`. Output is compared line by line ignoring trailing spaces and blank lines at the
# ends. An example with no Output block is still built and run (it must not fail). Builds reuse the compile flags and link line
# of an existing CMake test target (--build-dir, --target), so they match what the tests use, and run in parallel.
import argparse, concurrent.futures, difflib, hashlib, pathlib, re, shlex, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))

EXAMPLE = re.compile(
    r'(?P<head>^(?:#+\s*)?Example\s+(?P<n>\d+)\.[^\n]*\n\s*)```cpp\n(?P<code>.*?)```\n'
    r'(?P<tail>\s*### Output\s*\n\s*```text\n(?P<out>.*?)```)?', re.M | re.S)

def build_command(build_dir, target):
    cmake_dir = build_dir / 'PlussMic' / 'test' / 'CMakeFiles' / f'{target}.dir'
    flags = {}
    for line in (cmake_dir / 'flags.make').read_text().splitlines():
        if ' = ' in line:
            k, v = line.split(' = ', 1)
            flags[k.strip()] = v
    link = shlex.split((cmake_dir / 'link.txt').read_text().strip())
    compiler = link[0]
    # drop the object file and "-o out"; keep the library and framework arguments, made absolute
    test_dir = build_dir / 'PlussMic' / 'test'
    tail = []
    skip = False
    for arg in link[1:]:
        if skip:
            skip = False
            continue
        if arg == '-o':
            skip = True
            continue
        if arg.endswith('.o'):
            continue
        if arg.startswith('..') and arg.endswith(('.a', '.dylib')):
            arg = str((test_dir / arg).resolve())
        tail.append(arg)
    compile_flags = shlex.split(flags['CXX_DEFINES']) + shlex.split(flags['CXX_INCLUDES']) + shlex.split(flags['CXX_FLAGS'])
    compile_flags = [f for f in compile_flags if f not in ('-O3',)] + ['-O0']
    return compiler, compile_flags, tail

def examples_of(path):
    text = path.read_text()
    start = text.find('## Examples')
    if start < 0:
        return text, []
    return text, [m for m in EXAMPLE.finditer(text, start)]

def normalize(s):
    lines = [l.rstrip() for l in s.strip('\n').splitlines()]
    while lines and not lines[-1]:
        lines.pop()
    return '\n'.join(lines)

def run_one(job, compiler, compile_flags, tail, work):
    page, n, code = job
    stem = hashlib.sha1(f'{page}:{n}'.encode()).hexdigest()[:12]
    src, exe = work / f'{stem}.cpp', work / stem
    src.write_text('#include <pluss/pluss.h>\n#include <iostream>\nint main() {\n' + code + '\n  return 0;\n}\n')
    built = subprocess.run([compiler, *compile_flags, str(src), '-o', str(exe), *tail], capture_output=True, text=True)
    if built.returncode != 0:
        errors = [l for l in built.stderr.splitlines() if 'error' in l][:6]
        return job, 'build', '\n'.join(errors) or built.stderr[-800:]
    try:
        ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
    except subprocess.TimeoutExpired:
        return job, 'timeout', ''
    if ran.returncode != 0:
        return job, 'run', (ran.stderr or ran.stdout)[-800:]
    return job, 'ok', ran.stdout

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('pages', nargs='*')
    ap.add_argument('--class', dest='classes', action='append', default=[])
    ap.add_argument('--all', action='store_true')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--build-dir', default=str(ROOT / 'build-cppenv-tests'))
    ap.add_argument('--target', default='plussmic_scribble_registry_tests')
    ap.add_argument('-j', type=int, default=8)
    args = ap.parse_args(argv)

    import docs_status
    gen = docs_status.load_generator()
    pages = [pathlib.Path(p).resolve() for p in args.pages]
    wanted = args.classes or (list(gen.CLASS_CONFIG) if args.all else [])
    for class_name in wanted:
        root = gen.method_page_root(class_name)
        pages += [p for p in sorted(root.glob('*.md')) if gen.is_hand_authored(p)]
    if not pages:
        ap.error('name pages, --class or --all')

    compiler, compile_flags, tail = build_command(pathlib.Path(args.build_dir), args.target)
    work = pathlib.Path(args.build_dir) / 'docs_examples'
    work.mkdir(exist_ok=True)

    parsed, jobs = {}, []
    for page in pages:
        text, found = examples_of(page)
        parsed[page] = (text, found)
        for m in found:
            jobs.append((page, int(m.group('n')), m.group('code')))
    print(f'{len(jobs)} example(s) in {len(pages)} page(s)', flush=True)

    results = {}
    with concurrent.futures.ThreadPoolExecutor(args.j) as pool:
        for job, state, payload in pool.map(lambda j: run_one(j, compiler, compile_flags, tail, work), jobs):
            results[(job[0], job[1])] = (state, payload)

    bad = 0
    for page in pages:
        text, found = parsed[page]
        rel = page.relative_to(ROOT)
        rewritten = text
        for m in reversed(found):
            n = int(m.group('n'))
            state, payload = results[(page, n)]
            if state != 'ok':
                bad += 1
                print(f'FAIL {rel} example {n}: {state}\n    ' + payload.replace('\n', '\n    '))
                continue
            if m.group('tail') is None:
                continue
            expected, actual = normalize(m.group('out')), normalize(payload)
            if expected == actual:
                continue
            bad += 1
            print(f'DIFF {rel} example {n}:')
            for line in difflib.unified_diff(expected.splitlines(), actual.splitlines(), 'documented', 'actual', lineterm='', n=1):
                print('    ' + line)
            if args.write:
                a, b = m.span('out')
                rewritten = rewritten[:a] + actual + '\n' + rewritten[b:]
        if args.write and rewritten != text:
            page.write_text(rewritten)
            print(f'wrote {rel}')
    print('all examples match' if not bad else f'{bad} example(s) differ or failed')
    return 1 if (bad and args.check) else 0

if __name__ == '__main__':
    raise SystemExit(main())
