# Live docs for PlussMic: serves the Sphinx site in the browser (sphinx-autobuild, rebuilding as pages change) and watches the
# public headers. When a header changes it re-runs the API generator (new methods and overloads get stub pages and a nav
# entry, hand-authored pages are never touched) and prints what changed in docs_status terms: new stubs to teach, taught
# pages that drifted, taught pages with fewer examples than overloads.
#   python3 tools/docs_watch.py              watch and serve on http://127.0.0.1:8000
#   python3 tools/docs_watch.py --port 8123
#   python3 tools/docs_watch.py --once       regenerate and report once, no server
#   python3 tools/docs_watch.py --no-serve   watch and report only
# Needs sphinx-autobuild (the cpp_env environment has it).
import argparse, pathlib, shutil, subprocess, sys, time

ROOT = pathlib.Path(__file__).resolve().parent.parent
SPHINX = ROOT / 'PlussMic' / 'docs' / 'sphinx'
GEN = SPHINX / 'generate_api_reference.py'
sys.path.insert(0, str(ROOT / 'tools'))
import docs_status  # noqa: E402

def header_stamp():
    return {str(p): p.stat().st_mtime_ns for p in (ROOT / 'PlussMic' / 'src').rglob('*.h')}

def snapshot():
    gen = docs_status.load_generator()
    out = {}
    for class_name, cfg in gen.CLASS_CONFIG.items():
        if class_name not in gen.PER_METHOD_CLASSES or class_name in gen.MANUAL_API_NAV:
            continue
        rows, _ = docs_status.classify(gen, class_name, cfg)
        for r in rows or []:
            out[(r['class'], r['method'])] = r['state']
    return out

def regenerate():
    result = subprocess.run([sys.executable, '-B', str(GEN)], cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        print(result.stdout[-2000:], result.stderr[-2000:], file=sys.stderr)

def report(before, after):
    changed = False
    for key in sorted(after):
        old, new = before.get(key), after[key]
        if old == new or new == 'ok':
            continue
        changed = True
        what = {'new': 'new method, no page yet', 'stub': 'new, needs teaching', 'drift': 'signature changed, prose may be stale',
                'thin': 'fewer examples than overloads'}[new]
        print(f'  {key[0]}::{key[1]}: {what}')
    for key in sorted(set(before) - set(after)):
        changed = True
        print(f'  {key[0]}::{key[1]}: no longer in the header')
    if not changed:
        print('  nothing new to teach')

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', type=int, default=8000)
    ap.add_argument('--once', action='store_true')
    ap.add_argument('--no-serve', action='store_true')
    args = ap.parse_args()
    before = snapshot()
    regenerate()
    after = snapshot()
    print('docs status after regenerating:')
    report(before, after)
    if args.once:
        return 0
    server = None
    if not args.no_serve:
        exe = shutil.which('sphinx-autobuild')
        if not exe:
            print('sphinx-autobuild not found; run from the cpp_env environment or use --no-serve', file=sys.stderr)
            return 1
        out = SPHINX / '_build' / 'live'
        server = subprocess.Popen([exe, str(SPHINX), str(out), '--port', str(args.port), '--ignore', '*/_build/*',
                                   '--ignore', '*/__pycache__/*', '--re-ignore', r'.*\.pyc$'])
        print(f'serving http://127.0.0.1:{args.port}  (Ctrl-C to stop)')
    stamp = header_stamp()
    state = after
    try:
        while True:
            time.sleep(2)
            now = header_stamp()
            if now != stamp:
                stamp = now
                print('header changed; regenerating...')
                regenerate()
                new_state = snapshot()
                report(state, new_state)
                state = new_state
    except KeyboardInterrupt:
        pass
    finally:
        if server:
            server.terminate()
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
