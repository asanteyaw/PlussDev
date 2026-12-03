# Generates Registry's time-series accessor (R10) from Catalog's: every public method of CatalogTimeSeriesAccessor
# becomes a Registry method taking Slot for Stream and Registry for Catalog, and runs on Catalog's own accessor over the
# registry's fields as a Catalog. Rewrites, between the "BEGIN/END generated: ts" markers,
# PlussMic/src/scribble/registry.h (the class) and PlussMic/src/scribble/ops/registry/RegistryTs.inc (the bodies).
# Run from the repository root:  python3 tools/gen_registry_ts.py
import pathlib, re

root = pathlib.Path(__file__).resolve().parent.parent / 'PlussMic' / 'src'
catalog_h = (root / 'kindle' / 'catalog.h').read_text()

start = catalog_h.index('class CatalogTimeSeriesAccessor {')
body = catalog_h[start:catalog_h.index('private:', start)]
body = body[body.index('public:') + len('public:'):]

def split_top(text, sep):
    out, depth, cur = [], 0, ''
    for c in text:
        if c in '(<{[': depth += 1
        elif c in ')>}]': depth -= 1
        if c == sep and depth == 0:
            out.append(cur); cur = ''
        else:
            cur += c
    if cur.strip(): out.append(cur)
    return out

methods = []
for stmt in split_top(re.sub(r'//[^\n]*', '', body), ';'):
    stmt = ' '.join(stmt.split())
    if not stmt or stmt.startswith('CatalogTimeSeriesAccessor('):
        continue
    m = re.match(r'^(.*?)\s+(\w+)\((.*)\)\s*const$', stmt)
    assert m, stmt
    ret, name, params = m.group(1), m.group(2), m.group(3)
    plist = []
    for p in split_top(params, ','):
        p = p.strip()
        if not p: continue
        decl, _, default = p.partition(' = ')
        pname = re.search(r'(\w+)$', decl.strip()).group(1)
        ptype = decl.strip()[:-len(pname)].strip()
        plist.append((ptype, pname, default.strip() if default else ''))
    methods.append((ret, name, plist))

def conv_type(t):
    t = t.replace('const Stream&', 'const Slot&').replace('const Catalog&', 'const Registry&')
    return t

def conv_ret(r):
    return (r.replace('CatalogTsWindowAccessor', 'RegistryTsWindowAccessor')
             .replace('CatalogTsResampler', 'RegistryTsResampler').replace('Catalog', 'Registry'))

decl, impl = [], []
for ret, name, plist in methods:
    params_decl = ', '.join(f'{conv_type(t)} {n}' + (f' = {d}' if d else '') for t, n, d in plist)
    params_def = ', '.join(f'{conv_type(t)} {n}' for t, n, d in plist)
    decl.append(f'  {conv_ret(ret)} {name}({params_decl}) const;')
    args = ', '.join(('slot_(%s)' % n if conv_type(t).startswith('const Slot&') else
                      'registry_(%s)' % n if conv_type(t).startswith('const Registry&') else n) for t, n, d in plist)
    qualified = f'RegistryTimeSeriesAccessor::{name}'
    if ret.strip() == 'Catalog':
        impl.append(f'{conv_ret(ret)} {qualified}({params_def}) const {{\n'
                    f'  return run_([&](const auto& t) {{ return t.{name}({args}); }});\n}}\n')
    elif ret.strip() == 'CatalogTsResampler':
        impl.append(f'{conv_ret(ret)} {qualified}({params_def}) const {{\n'
                    f'  return RegistryTsResampler(*this, [=, this](const pluss::kindle::CatalogTimeSeriesAccessor& t) {{ '
                    f'return t.{name}({args}); }});\n}}\n')
    elif ret.strip() == 'CatalogTsWindowAccessor':
        impl.append(f'{conv_ret(ret)} {qualified}({params_def}) const {{\n'
                    f'  return RegistryTsWindowAccessor(*this, std::string({plist[0][1]}), {plist[1][1]});\n}}\n')
    else:
        raise SystemExit('unexpected return type: ' + ret)

# the window accessor's default argument for the closure comes from Catalog's declaration; keep it
header = '\n'.join(decl) + '\n'
source = '\n'.join(impl)

def rewrite(path, text, comment):
    t = path.read_text()
    begin = f'{comment} BEGIN generated: ts (tools/gen_registry_ts.py)\n'
    end = f'{comment} END generated: ts\n'
    i, j = t.index(begin) + len(begin), t.index(end)
    path.write_text(t[:i] + text + t[j:])

rewrite(root / 'scribble' / 'registry.h', header, '  //')
rewrite(root / 'scribble' / 'ops' / 'registry' / 'RegistryTs.inc', source, '//')
print(len(methods), 'methods generated')
