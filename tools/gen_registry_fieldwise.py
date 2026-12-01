# Generates Registry's per-field operations (R2) from one table and rewrites them in place, between the
# "BEGIN/END generated: fieldwise" markers of PlussMic/src/scribble/registry.h and
# PlussMic/src/scribble/ops/registry/RegistryElementwise.inc. Run from the repository root:
#   python3 tools/gen_registry_fieldwise.py
import re
RANK = ("pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average, "
        "pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep, bool ascending = true, bool percentage = false")
# (name, params-with-defaults, catalog-expr, slot-expr, reads_kinds, doc)
ops = []
def op(name, params, cat, slot, reads=True, doc='', only=None):
    ops.append(dict(name=name, params=params, cat=cat, slot=slot, reads=reads, doc=doc, only=only))
for n in 'add radd sub rsub mul rmul div rdiv truediv rtruediv floordiv rfloordiv mod rmod pow rpow'.split():
    op(n, 'double other', f'c.{n}(other)', f's.{n}(other, kk)')
op('round', 'std::int64_t decimals = 0', 'c.round(decimals)', 's.round(decimals, kk)')
for n in 'abs log exp'.split():
    op(n, '', f'c.{n}()', f's.{n}(kk)')
op('clip', 'double min_value, double max_value', 'c.clip(min_value, max_value)', 's.clip(min_value, max_value, kk)')
for n in 'cumsum cumprod cummin cummax'.split():
    op(n, 'bool skip_nulls = true', f'c.{n}(skip_nulls)', f's.{n}(skip_nulls, kk)')
op('scan', 'pluss::table::ScanStatistic statistic, bool skip_nulls = true', 'c.scan(statistic, skip_nulls)', 's.scan(statistic, skip_nulls, kk)')
op('rank', RANK, 'c.rank(ties, nulls, ascending, percentage)', 's.rank(ties, nulls, ascending, percentage, kk)')
for n in 'eq ne'.split():
    op(n, 'double other', f'c.{n}(other)', f's.{n}(other)', reads=False)
    op(n, 'std::string_view other', f'c.{n}(other)', f's.{n}(other)', reads=False)
for n in 'ge le'.split():
    op(n, 'double other', f'c.{n}(other)', f's.{n}(other, kk)')
    op(n, 'std::string_view other', f'c.{n}(other)', f's.{n}(other, kk)')
for n, loose in (('lt', 'le'), ('gt', 'ge')):
    op(n, 'double other, bool strict = true', f'c.{n}(other, strict)', f'strict ? s.{n}(other, kk) : s.{loose}(other, kk)')
    op(n, 'std::string_view other, bool strict = true', f'c.{n}(other, strict)', f'strict ? s.{n}(other, kk) : s.{loose}(other, kk)')
op('shift', 'std::int64_t periods = 1', 'c.shift(periods)', 's.shift(periods)', reads=False)
op('ffill', '', 'c.ffill()', 's.ffill()', reads=False)
op('bfill', '', 'c.bfill()', 's.bfill()', reads=False)
FIELDS = 'pluss::msharp::RangeView::Of<std::string_view> fields = {}'
op('interp', FIELDS + ', std::int64_t limit = -1', 'c.interp({}, limit)', 's.interp(limit, kk)', only='fields')
op('replace', 'double from, double to, ' + FIELDS, 'c.replace(from, to)', 's.replace(from, to, kk)', only='fields')
op('replace', 'double from, pluss::null_t to, ' + FIELDS, 'c.replace(from, to)', 's.replace(from, to, kk)', only='fields')
op('replace', 'pluss::null_t from, double to, ' + FIELDS, 'c.replace(from, to)', 's.replace(from, to, kk)', only='fields')

def strip_defaults(params):
    # drop " = ..." defaults at top-level commas
    parts, depth, cur = [], 0, ''
    for ch in params:
        if ch in '<(': depth += 1
        if ch in '>)': depth -= 1
        if ch == ',' and depth == 0: parts.append(cur); cur = ''
        else: cur += ch
    parts.append(cur)
    out = [re.sub(r'\s*=\s*.*$', '', p.strip()) for p in parts if p.strip()]
    return ', '.join(out)
def arg_names(params):
    return [p.split()[-1].lstrip('&*') for p in strip_defaults(params).split(', ') if p]

decl, impl = [], []
helper_ids = {}
for index, o in enumerate(ops):
    name = o['name']; params = o['params']; defs = strip_defaults(params); names = arg_names(params)
    key = (name, defs)
    ident = f"{name}_{index}"
    only = ''
    if o['only']:
        only = 'std::vector<std::string> only; for (const auto name : fields) only.emplace_back(name);'
    # public declarations
    decl.append(f"  Registry {name}({params}) const;")
    if o['reads']:
        decl.append(f"  Registry {name}({defs + (', ' if defs else '')}const Policy::Kinds& kinds) const;")
    # implementation
    caps = ', '.join(names) if names else ''
    lam_cap = '[=]' if not o['only'] else '[=]'
    body = (f"Registry {ident}(const Registry& self{', ' + defs if defs else ''}, const std::optional<Policy::Kinds>& kinds) {{\n"
            f"  {only}\n"
            f"  return detail::RegistryAccess::fieldwise(\n"
            f"      self,\n"
            f"      {{\"Registry::{name}\",\n"
            f"       [=](const Catalog& c) {{ return {o['cat']}; }},\n"
            f"       [=](const Slot& s, const Policy::Kinds& kk) {{ (void)kk; return {o['slot']}; }},\n"
            f"       {'true' if o['reads'] else 'false'}, {'std::move(only)' if o['only'] else '{}'}}},\n"
            f"      kinds);\n}}\n")
    impl.append('namespace {\n' + body + '}  // namespace\n')
    impl.append(f"Registry Registry::{name}({defs}) const {{ return {ident}(*this{', ' + ', '.join(names) if names else ''}, std::nullopt); }}")
    if o['reads']:
        impl.append(f"Registry Registry::{name}({defs + (', ' if defs else '')}const Policy::Kinds& kinds) const {{ return {ident}(*this{', ' + ', '.join(names) if names else ''}, kinds); }}")
    impl.append('')

import pathlib
root = pathlib.Path(__file__).resolve().parent.parent / 'PlussMic' / 'src' / 'scribble'
def rewrite(path, text, comment):
    p = root / path
    t = p.read_text()
    begin = f'{comment} BEGIN generated: fieldwise (tools/gen_registry_fieldwise.py)\n'
    end = f'{comment} END generated: fieldwise\n'
    i, j = t.index(begin) + len(begin), t.index(end)
    p.write_text(t[:i] + text + t[j:])
rewrite('registry.h', '\n'.join(decl) + '\n', '  //')
rewrite('ops/registry/RegistryElementwise.inc', '\n'.join(impl) + '\n', '//')
print(len(ops), 'operations,', len(decl), 'declarations rewritten')
