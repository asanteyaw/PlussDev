# Which public methods of PlussMic's documented classes still need teaching, and which taught pages have gone stale.
# It reuses PlussMic/docs/sphinx/generate_api_reference.py (header parser, hand-authored marker, signature hashes), so it
# agrees with what that generator preserves and regenerates.
#
# For each class it reports, per method name (all overloads together):
#   new      - the method is in the header but has no page yet (the generator creates a stub on its next run)
#   stub     - the page is still the generated template (no hand-authored marker): needs teaching
#   drift    - a hand-authored page whose header signatures changed since the prose was last verified
#   thin     - a hand-authored page with fewer examples than the method has overloads (every overload needs its own)
# Run from anywhere:
#   python3 tools/docs_status.py                 summary per class
#   python3 tools/docs_status.py Registry        the methods that need work in one class (or several names)
#   python3 tools/docs_status.py --check         exit 1 on drift or thin pages (stubs allowed): for CI / pre-commit
#   python3 tools/docs_status.py --strict        exit 1 on anything that needs work, stubs included
#   python3 tools/docs_status.py --json          the same, machine-readable
import argparse, importlib.util, json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GEN = ROOT / 'PlussMic' / 'docs' / 'sphinx' / 'generate_api_reference.py'

def load_generator():
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location('generate_api_reference', GEN)
    module = importlib.util.module_from_spec(spec)
    sys.modules['generate_api_reference'] = module
    spec.loader.exec_module(module)
    return module

EXAMPLE = re.compile(r'^\s*(?:#+\s*)?Example\s+\d+\b', re.M)

def examples_in(text):
    return len(EXAMPLE.findall(text))

def classify(gen, class_name, cfg):
    try:
        methods = gen.extract_methods(class_name, cfg['header'])
    except (FileNotFoundError, RuntimeError) as exc:
        return None, str(exc)
    methods = [m for m in methods if m.name not in {'begin', 'end'} or class_name in {'Catalog', 'Registry'}]
    if class_name in gen.PER_METHOD_CLASSES:
        methods = gen.methods_for_index({class_name: methods}, class_name)
    by_name = gen.group_methods_by_name(methods)
    rows = []
    for name in gen.ordered_method_names(methods):
        overloads = by_name[name]
        path = gen.method_page_doc_path(class_name, name)
        row = {'class': class_name, 'method': name, 'overloads': len(overloads), 'state': 'ok', 'examples': 0}
        if not path.exists():
            row['state'] = 'new'
        elif not gen.is_hand_authored(path):
            row['state'] = 'stub'
        else:
            text = path.read_text()
            row['examples'] = examples_in(text)
            stored = gen.read_stored_signature_hash(path)
            if stored is not None and stored != gen.compute_signature_hash(overloads):
                row['state'] = 'drift'
            elif row['examples'] < len(overloads):
                row['state'] = 'thin'
        rows.append(row)
    return rows, None

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('classes', nargs='*', help='class names to list in detail')
    ap.add_argument('--check', action='store_true', help='fail on drift or thin pages')
    ap.add_argument('--strict', action='store_true', help='fail on stubs too')
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args(argv)
    gen = load_generator()
    every = []
    for class_name, cfg in gen.CLASS_CONFIG.items():
        if class_name not in gen.PER_METHOD_CLASSES or class_name in gen.MANUAL_API_NAV:
            continue
        rows, error = classify(gen, class_name, cfg)
        if rows is None:
            print(f'skipping {class_name}: {error}', file=sys.stderr)
            continue
        every.extend(rows)
    if args.json:
        print(json.dumps(every, indent=1))
    elif args.classes:
        for row in every:
            if row['class'] in args.classes and row['state'] != 'ok':
                print(f"{row['class']}::{row['method']:<24} {row['state']:<6} {row['overloads']} overload(s), {row['examples']} example(s)")
    else:
        classes = sorted({r['class'] for r in every})
        print(f"{'class':<34}{'methods':>8}{'taught':>8}{'stub':>6}{'drift':>7}{'thin':>6}")
        for c in classes:
            rs = [r for r in every if r['class'] == c]
            n = lambda s: sum(1 for r in rs if r['state'] in ((s, 'new') if s == 'stub' else (s,)))
            if n('stub') or n('drift') or n('thin'):
                print(f"{c:<34}{len(rs):>8}{n('ok'):>8}{n('stub'):>6}{n('drift'):>7}{n('thin'):>6}")
        total = lambda s: sum(1 for r in every if r['state'] in ((s, 'new') if s == 'stub' else (s,)))
        print(f"\nall classes: {len(every)} methods, {total('ok')} taught, {total('stub')} stub, {total('drift')} drift, {total('thin')} thin")
    drift = [r for r in every if r['state'] in ('drift', 'thin')]
    stubs = [r for r in every if r['state'] in ('stub', 'new')]
    if (args.check or args.strict) and drift:
        print(f'{len(drift)} taught page(s) need attention (drift or thin)', file=sys.stderr)
        return 1
    if args.strict and stubs:
        print(f'{len(stubs)} method(s) still stubs', file=sys.stderr)
        return 1
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
