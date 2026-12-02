# Generates Registry's reductions (R3) from one table and rewrites them in place, between the
# "BEGIN/END generated: reduce" markers of PlussMic/src/scribble/registry.h and
# PlussMic/src/scribble/ops/registry/RegistryReduce.inc. Run from the repository root:
#   python3 tools/gen_registry_reduce.py
import pathlib, re

KEY = 'pluss::kindle::Axis::Key'
decl, impl = [], []

def emit_impl(name, impl_params, call_args, state, across, numeric_across, skipnull, options_form):
    """One implementation function plus the public wrappers calling it."""
    impl.append('namespace {')
    impl.append(f'Slot {name}_impl(const Registry& self, {impl_params}) {{')
    impl.append(f'  return detail::RegistryAccess::reduce(self, {{"Registry::{name}", {call_args["axis"]}, {skipnull},')
    impl.append(f'      [=](const Slot& s, const Policy::Kinds& kk) {{ (void)kk; return {state}; }},')
    impl.append(f'      [=](const Catalog& c) {{ return {across}; }}, {"true" if numeric_across else "false"}, {call_args["ragged"]}, {call_args["kinds"]}}});')
    impl.append('}')
    impl.append('}  // namespace')

# The six that take options (as Catalog's): the options carry axis, skipnull, unbiased, ragged policy, kinds policy.
for name, state in (('sum', 's.sum(kk)'), ('mean', 's.mean(kk)'), ('min', 's.min(kk)'), ('max', 's.max(kk)'),
                    ('var', 's.var(unbiased, kk)'), ('std', 's.std(unbiased, kk)')):
    decl += [f'  Slot {name}() const;', f'  Slot {name}(Axis axis) const;', f'  Slot {name}(const RegistryReduceOptions& options) const;']
    impl += ['namespace {', f'Slot {name}_impl(const Registry& self, const RegistryReduceOptions& options) {{',
             '  const bool unbiased = options.unbiased;', '  pluss::kindle::CatalogReduceOptions across;',
             f'  across.axis = {KEY};', '  across.skipnull = options.skipnull;', '  across.unbiased = options.unbiased;',
             f'  return detail::RegistryAccess::reduce(self, {{"Registry::{name}", options.axis, options.skipnull,',
             f'      [=](const Slot& s, const Policy::Kinds& kk) {{ return {state}; }},',
             f'      [=](const Catalog& c) {{ return c.{name}(across); }}, true, options.ragged, options.kinds}});',
             '}', '}  // namespace',
             f'Slot Registry::{name}(const RegistryReduceOptions& options) const {{ return {name}_impl(*this, options); }}',
             f'Slot Registry::{name}() const {{ return {name}_impl(*this, {{}}); }}',
             f'Slot Registry::{name}(Axis axis) const {{ RegistryReduceOptions o; o.axis = axis; return {name}_impl(*this, o); }}', '']

def simple(name, params, state, across, numeric_across, skipnull='true', axis_param=True, extra_decl=None):
    """params: [(type, name, default)] after the axis."""
    defs = ', '.join(f'{t} {n}' for t, n, d in params)
    withdef = ', '.join(f'{t} {n}' + (f' = {d}' if d else '') for t, n, d in params)
    axis_sig = 'Axis axis = Axis::State' if axis_param else ''
    sig = ', '.join(x for x in (axis_sig, withdef) if x)
    sig_nodef = ', '.join(x for x in ('Axis axis' if axis_param else '', defs) if x)
    names = ', '.join(n for t, n, d in params)
    decl.append(f'  Slot {name}({sig}) const;')
    decl.append(f'  Slot {name}({sig_nodef + (", " if sig_nodef else "")}const Policy::Kinds& kinds) const;')
    ip = ', '.join(x for x in (('Axis axis' if axis_param else ''), defs, 'const std::optional<Policy::Kinds>& kinds') if x)
    impl.append('namespace {')
    impl.append(f'Slot {name}_impl(const Registry& self, {ip}) {{')
    impl.append(f'  return detail::RegistryAccess::reduce(self, {{"Registry::{name}", {"axis" if axis_param else "Axis::State"}, {skipnull},')
    impl.append(f'      [=](const Slot& s, const Policy::Kinds& kk) {{ (void)kk; return {state}; }},')
    impl.append(f'      [=](const Catalog& c) {{ return {across}; }}, {"true" if numeric_across else "false"}, std::nullopt, kinds}});')
    impl.append('}')
    impl.append('}  // namespace')
    call = ', '.join(x for x in (('axis' if axis_param else ''), names) if x)
    nodef = ', '.join(x for x in (('Axis axis' if axis_param else ''), defs) if x)
    impl.append(f'Slot Registry::{name}({nodef}) const {{ return {name}_impl(*this, {call + ", " if call else ""}std::nullopt); }}')
    impl.append(f'Slot Registry::{name}({nodef + ", " if nodef else ""}const Policy::Kinds& kinds) const {{ return {name}_impl(*this, {call + ", " if call else ""}kinds); }}')
    impl.append('')

simple('count', [], 's.count(true, kk)', f'c.count({KEY})', False, skipnull='true')
simple('median', [('bool', 'skipnull', 'true')], 's.median(kk)', f'c.median({KEY}, skipnull)', True, skipnull='skipnull')
simple('prod', [('bool', 'skipnull', 'true')], 's.prod(kk)', f'c.prod({KEY}, skipnull)', True, skipnull='skipnull')
simple('csmin', [('bool', 'skipnull', 'true')], 's.csmin(kk)', f'c.csmin({KEY}, skipnull)', True, skipnull='skipnull')
simple('csmax', [('bool', 'skipnull', 'true')], 's.csmax(kk)', f'c.csmax({KEY}, skipnull)', True, skipnull='skipnull')
simple('skew', [('std::int64_t', 'min_count', '3')], 's.skew(min_count, kk)', f'c.skew({KEY}, min_count)', True)
simple('kurtosis', [('std::int64_t', 'min_count', '4')], 's.kurtosis(min_count, kk)', f'c.kurtosis({KEY}, min_count)', True)
simple('se', [('pluss::table::ErrorTarget', 'target', 'pluss::table::ErrorTarget::Mean'),
              ('const pluss::table::StatisticOptions&', 'options', '{}')],
       's.se(target, options, kk)', f'c.se({KEY}, target, options)', True)
# any / all: Catalog's two forms (bool only, or axis and bool); whole-slot booleans need no kinds policy.
for name in ('any', 'all'):
    decl += [f'  Slot {name}(bool skipnull = true) const;', f'  Slot {name}(Axis axis, bool skipnull = true) const;']
    impl += ['namespace {', f'Slot {name}_impl(const Registry& self, Axis axis, bool skipnull) {{',
             f'  return detail::RegistryAccess::reduce(self, {{"Registry::{name}", axis, skipnull,',
             f'      [=](const Slot& s, const Policy::Kinds&) {{ return s.{name}(skipnull); }},',
             f'      [=](const Catalog& c) {{ return c.{name}({KEY}, skipnull); }}, true, std::nullopt, std::nullopt}});',
             '}', '}  // namespace',
             f'Slot Registry::{name}(bool skipnull) const {{ return {name}_impl(*this, Axis::State, skipnull); }}',
             f'Slot Registry::{name}(Axis axis, bool skipnull) const {{ return {name}_impl(*this, axis, skipnull); }}', '']

root = pathlib.Path(__file__).resolve().parent.parent / 'PlussMic' / 'src' / 'scribble'
def rewrite(path, text, comment):
    p = root / path
    t = p.read_text()
    begin = f'{comment} BEGIN generated: reduce (tools/gen_registry_reduce.py)\n'
    end = f'{comment} END generated: reduce\n'
    i, j = t.index(begin) + len(begin), t.index(end)
    p.write_text(t[:i] + text + t[j:])
rewrite('registry.h', '\n'.join(decl) + '\n', '  //')
rewrite('ops/registry/RegistryReduce.inc', '\n'.join(impl) + '\n', '//')
print(len(decl), 'declarations rewritten')
