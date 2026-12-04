project = 'PlussII'
author = 'PlussII Contributors'

extensions = [
    'myst_parser',
]


def _plain_role(name, rawtext, text, lineno, inliner, options=None, content=None):
    """PlussMa pages link to their guide / reference through roles that its own extension resolves; the aggregate
    hub renders the topic name as plain code instead."""
    from docutils import nodes
    return [nodes.literal(text, text)], []


def setup(app):
    for role in ('guide', 'reference', 'sym'):
        app.add_role(role, _plain_role)

source_suffix = {
    '.md': 'markdown',
}

master_doc = 'index'
templates_path = ['_templates']
exclude_patterns = ['_build', 'Thumbs.db', '.DS_Store', '_local/*/snippets/**']

# The unified reader site contains guides, tutorials, and API references.
# These source files remain in the repository for contributors, but are not
# built as documentation pages, even when mirrored under _local/.
_internal_pages = (
    'README.md', 'api_indexes.md', 'build_outputs.md',
    'autodiff_architecture.md', 'optimization_diff_contract.md',
    'dl_torch_maturity_blueprint.md', 'dataframe_benchmarks.md',
    'API_Doc_Authoring_Standard.md', 'Series_Doc_Authoring_Standard.md',
    'USER_GUIDE_STANDARD.md', 'CodeM_MethodRoutingPlan.md',
    'derivative_coverage.md', 'PATCHES.md', 'plusspl_blueprint.md',
    'Torch90_TrancheCycle.md', 'ParityRoadmap.md',
    'Codegen.md', 'Codegen_MethodSurface.md',
    'NOTE_CLOSED_TYPE_CONTRACT.md', 'ROADMAP.md',
    'TEMPORAL_CORE_MIGRATION.md',
    'optima_clone_parity_benchmarks.md',
    'optima_structured_clone_parity_benchmarks.md',
    'optima_pathology_clone_parity_benchmarks.md',
    'optima_parity_matrix.md',
)
for _page in _internal_pages:
    exclude_patterns.extend((_page, f'_local/**/{_page}'))
exclude_patterns.extend(('_local/**/optima_*parity*.md', '_local/**/*_todo.md'))

html_theme = 'alabaster'
html_static_path = ['_static']
html_css_files = ['api_ref.css']
html_js_files = ['layout.js']

myst_enable_extensions = [
    'colon_fence',
    'deflist',
    'fieldlist',
]
myst_heading_anchors = 3

myst_url_schemes = ("http", "https", "mailto", "ftp", "file")

latex_engine = 'pdflatex'
latex_documents = [
    ('index', 'pluss_documentation.tex', 'PlussII Documentation', 'PlussII Contributors', 'manual'),
]
