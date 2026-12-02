# Generates Registry's operations between two registries (R4) from one table and rewrites them in place, between the
# "BEGIN/END generated: binary" markers of PlussMic/src/scribble/registry.h and
# PlussMic/src/scribble/ops/registry/RegistryBinary.inc. Run from the repository root:
#   python3 tools/gen_registry_binary.py
import pathlib

POLICY = 'pluss::mic::Policy::Ragged'
decl, impl = [], []

def emit(name, family):
    """family: 'plain' (policy + kinds forms), 'strict' (lt, gt: + strict), 'nokinds' (eq, ne), 'logic' (no policy form)."""
    strict = family == 'strict'
    sp = ', bool strict = true' if strict else ''
    sd = ', bool strict' if strict else ''
    # declarations
    decl.append(f'  Registry {name}(const Registry& other{sp}) const;')
    if family != 'logic':
        decl.append(f'  Registry {name}(const Registry& other, const {POLICY}& policy{sp}) const;')
    if family in ('plain', 'strict'):
        decl.append(f'  Registry {name}(const Registry& other, const {POLICY}& policy{sd}, const Policy::Kinds& kinds) const;')
    if family == 'logic':
        decl.append(f'  Registry {name}(const Registry& other, const Policy::Kinds& kinds) const;')
    # the implementation, once
    cat_call = (f'p ? l.{name}(r, *p, strict) : l.{name}(r, strict)' if strict else
                f'l.{name}(r)' if family == 'logic' else  # Catalog's logic family takes no policy; neither does Registry's
                f'p ? l.{name}(r, *p) : l.{name}(r)')
    slot_call = {'plain': f'a.{name}(b, kk)', 'logic': f'a.{name}(b, kk)', 'nokinds': f'a.{name}(b)',
                 'strict': f'strict ? a.{name}(b, kk) : a.{"le" if name == "lt" else "ge"}(b, kk)'}[family]
    reads = 'false' if family == 'nokinds' else 'true'
    extra = ', bool strict' if strict else ''
    impl.append('namespace {')
    impl.append(f'Registry {name}_impl(const Registry& self, const Registry& other, const std::optional<{POLICY}>& policy, '
                f'const std::optional<Policy::Kinds>& kinds{extra}) {{')
    impl.append(f'  return detail::RegistryAccess::binary(self, other, {{"Registry::{name}",')
    impl.append(f'      [=](const Catalog& l, const Catalog& r, const std::optional<{POLICY}>& p) {{ return {cat_call}; }},')
    impl.append(f'      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) {{ (void)kk; return {slot_call}; }}, {reads}}},')
    impl.append('      policy, kinds);')
    impl.append('}')
    impl.append('}  // namespace')
    sa = ', strict' if strict else ''
    default_strict = ', true' if strict else ''
    impl.append(f'Registry Registry::{name}(const Registry& other{sd}) const {{ return {name}_impl(*this, other, std::nullopt, std::nullopt{sa}); }}')
    if family != 'logic':
        impl.append(f'Registry Registry::{name}(const Registry& other, const {POLICY}& policy{sd}) const {{ return {name}_impl(*this, other, policy, std::nullopt{sa}); }}')
    if family in ('plain', 'strict'):
        impl.append(f'Registry Registry::{name}(const Registry& other, const {POLICY}& policy{sd}, const Policy::Kinds& kinds) const {{ return {name}_impl(*this, other, policy, kinds{sa}); }}')
    if family == 'logic':
        impl.append(f'Registry Registry::{name}(const Registry& other, const Policy::Kinds& kinds) const {{ return {name}_impl(*this, other, std::nullopt, kinds); }}')
    impl.append('')

for n in 'add sub mul div truediv floordiv mod pow le ge'.split(): emit(n, 'plain')
for n in ('lt', 'gt'): emit(n, 'strict')
for n in ('eq', 'ne'): emit(n, 'nokinds')
for n in 'land rand lor ror lxor rxor'.split(): emit(n, 'logic')
# compare is "not equal", as Catalog's.
decl += ['  Registry compare(const Registry& other) const { return ne(other); }',
         f'  Registry compare(const Registry& other, const {POLICY}& policy) const {{ return ne(other, policy); }}']

root = pathlib.Path(__file__).resolve().parent.parent / 'PlussMic' / 'src' / 'scribble'
def rewrite(path, text, comment):
    p = root / path
    t = p.read_text()
    begin = f'{comment} BEGIN generated: binary (tools/gen_registry_binary.py)\n'
    end = f'{comment} END generated: binary\n'
    i, j = t.index(begin) + len(begin), t.index(end)
    p.write_text(t[:i] + text + t[j:])
rewrite('registry.h', '\n'.join(decl) + '\n', '  //')
rewrite('ops/registry/RegistryBinary.inc', '\n'.join(impl) + '\n', '//')
print(len(decl), 'declarations rewritten')
