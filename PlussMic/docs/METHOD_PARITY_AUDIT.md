# Method parity audit (by behavior, not by name)

Date: 2026-12-02. Scope: `DataFrame`, `Catalog`, `Registry` (the three 2D tiers) and `Shelf`, `Stream`, `Slot` (the
1D tiers). Parity means two methods *do the same thing*, whatever they are called, and that one thing has one name per
tier family and one contract.

## How this was found

1. Every public method name was extracted from the six headers (`DataFrame` 408 names, `Catalog` 379, `Registry` 277,
   `Shelf` 304, `Stream` 283, `Slot` 248; the counts include private helpers, which are ignored below).
2. **Aliases by construction**: every method whose whole body is one call to another method of the same class (script over
   all `.inc`/`.cpp`; section A). These are the same behavior under two names by definition.
3. **Same behavior across tiers under different names** (section B) and **same name, different behavior** (section C):
   read from the header comments and the bodies. Where only the names were compared, the row says so.
4. Callers: `grep` of the whole repository for each candidate (section D).

Nothing was renamed or removed by this audit. Section D lists the decisions it needs from the owner.

## A. Duplicates inside one type (same job, two names)

Verified from one-line bodies.

| Type | Pair (second is the alias of the first) | Note |
|---|---|---|
| DataFrame | `cast` / `astype` | |
| DataFrame | `ne` / `compare` | |
| DataFrame | `filter` / `where` / `query(Series)` / `query(fn)` | three names for the row filter; `query(fn)` only adds "call fn first" |
| DataFrame | `window` / `rolling` | |
| DataFrame | `rename` / `set_axis` | `set_axis` is `rename(feature_names)` |
| DataFrame | `reshuffle(Axis::Case)` / `shuffle` | shorthand for one axis; not a duplicate |
| DataFrame | `ncases` / `height`; `nfeatures` / `width` | two vocabularies for the same two numbers; `length` = `width * height` |
| DataFrame | `with_cases` / `caselbl(labels)` | |
| DataFrame | `fillnull` / `replace(null, v)` | `replace` also replaces values; the null form is the same call |
| DataFrame | `summarize` / `summarize_specs` | public wrapper over an internal one |
| Catalog | `nstreams` / `nkeys` / `size` / `width` | four names for the number of keys |
| Catalog | `slice` / `eloc` | `eloc(a, b)` is `slice(a, b)`; `eloc(i)` is `slice(i, i + 1)` |
| Catalog | `filter` / `where` | |
| Catalog | `ne` / `compare` | |
| Catalog | `set_stream` / `set` | |
| Catalog | `maxentries` / `height` | |
| Registry | `nslots` / `nfields` / `size` / `width` | four names for the number of fields (`nslots` is private) |
| Registry | `slice` / `sloc` | `sloc(i)` is `slice(i, i + 1)` |
| Registry | `maxstate` / `height` | |
| Registry | `slot_sizes` / `sizes` | |
| Registry | `keys` / `field_names` / `fields()` | same vector; `keys`, `field_names`, `slot`, `get_slot`, `slots`, `set_slot(s)` are private |
| Shelf | `fillnull` / `replace(null, v)`; `eq` / `has(v)`; `ncases` / `size`; `clear_labels` / `clear_caselbl`; `with_labels` / `caselbl`; `has_labels` / `has_caselbl` | |
| Stream | `arrange` / `sort`; `slice` / `view`; `size` / `ncases` / `nrecords`; `has_meta("name")` / `named`; `to_shelf` / `extract`... | |
| Slot | `concat` / `append`; `arrange` / `sort`; `slice` / `view`; `size` / `ncases`; `tabelize` / `as_series` / `as_note` / `as_timeline` / `as_duration` (typed views of one call) | |

## B. Same behavior across tiers, different names (the vocabularies)

| Behavior | DataFrame | Catalog | Registry | Shelf / Stream / Slot |
|---|---|---|---|---|
| number of columns | `nfeatures`, `width` | `nkeys`, `nstreams`, `size`, `width` | `nfields`, `size`, `width` | n/a |
| number of rows | `ncases`, `height` | `nentries` (raises if ragged), `maxentries`, `height` | `nstate` (raises if ragged), `maxstate`, `height` | `size`, `ncases`, `nrecords` |
| column names | `features()`, `names()` | `keys()` | `fields()` | n/a |
| one column | `features(name)` | `keys(name)`, `at(name)` | `fields(name)` | n/a |
| a list of columns | `pick`, `select_like`, `match_features` | `keys({...})` | `fields({...})` | n/a |
| row labels | `caselbl`, `caselbls`, `labels()` | `labels()` | `labels()` | `labels`, `caselbl` (Shelf) |
| row selection by position | `slice`, `iloc`-less | `slice`, `eloc` | `slice`, `sloc` | `slice`, `view` |
| row selection by label | `loc`-less (`filter`) | `loc` | not yet (R11) | n/a |
| row filter by flags | `filter`, `where`, `query` | `filter`, `where`, `query` | `filter`, `where`, `query` | `filter` |
| rename all columns | `rename`, `set_axis`, `add_prefix`, `add_suffix` | `rename` | `rename` | n/a |
| append | `extend` (rows) | `extend` (rows) | `push`, `concat` (one field) | `append` (Shelf, Stream), `push`, `concat`, `append` (Slot) |

Reading the table: the *concepts* are one; the vocabulary differs by tier on purpose (feature/key/field, case/entry/state).
That is the family naming and is not a defect. The defects are the rows where one tier has several words for one concept
(section A) or has a behavior the other tiers have under no name (section E).

## C. Same name, different behavior (traps)

| Name | Behavior in each tier | Verdict |
|---|---|---|
| `dropnull`, `dropnan`, `dropinf`... | DataFrame: drops *cases* with a null in the listed features (or all features), with `all`. Catalog: drops *rows* with a null in any key. **Registry: drops each field's own null states** (R2). | Behavior differs. Decision DR7 (below). |
| `has` | Slot: a Slot of per-cell flags ("is this value"). Catalog/Registry/DataFrame: `bool`, is this field/feature present. Registry also has `fields().has(...)`-style accessors. | Three meanings of `has`; Slot's is the odd one. |
| `size()` | Shelf/Stream/Slot: number of cells. Catalog: number of **keys**. Registry: number of **fields**. DataFrame: no `size()` (it has `ncases`, `nfeatures`, `length`). | Same word, two units. Decision DR8. |
| `sample` | DataFrame: `n` or `frac`, with `replace` and `axis`, seeded. Catalog and Registry: `n` and an optional seed only. | A real capability gap by behavior, listed in E. |
| `take(indices)` | Row selection in every tier. Registry also has `take(field, indices)`, which selects states of **one field only** (the others unchanged): a different operation under the same name. | Decision DR9. |
| `sort` | DataFrame/Catalog: a builder over fields (`sort().by(...).desc()`), or `sort(field)`; `labels().sort` by state label. Registry: only `labels().sort(...)` today (the builder is R9). The R5 note in the plan that said "`Registry::sort(bool, bool)` stays the per-field sort" was wrong: that method belongs to the label accessor. | Corrected in the plan. |
| `count` | Reduction (valid cells) in every tier; `count_kinds` is a different thing in all three. | Same behavior. |
| `unique` | A `bool` (are all cells different) in every tier. | Same behavior. |
| `distinct` | Values (Shelf/Stream/Slot), a Catalog/Registry of distinct values per field. | Same behavior across the tier family. |
| `reshuffle` / `shuffle` | Shuffle every row together (`shuffle`), or each key/column independently (`reshuffle`) on DataFrame's two axes. | Same behavior as DataFrame; Registry follows Catalog (R5 tests). |
| `observe` | A text description of one row (dtype and value per feature). Catalog raised on ragged catalogs; fixed in R5. | Same behavior now. |

## D. Registry-only methods (no equivalent name anywhere) and who calls them

Each is an operation on **one field** (a Slot) that Registry offers as a Registry method. None has a Catalog or
DataFrame counterpart by name; by behavior each is `set(field, slot-op(field))`, i.e. the Slot method plus `set`.

| Method | By behavior | External callers (library, tests, docs, examples) |
|---|---|---|
| `keep(field, predicate)` / `keep_` | select one field's states by a per-cell callback | only the API-reference generator's example |
| `morph(field, fn)` / `morph_` | transform one field's cells by a per-cell callback = `set(field, slot.transform(fn))` | only the API-reference generator's example |
| `take(field, indices)` / `take_` | select one field's states by position = `set(field, slot.take(indices))` | only the API-reference generator's example |
| `push(field, value)`, `push(value)`, `concat(field, slot)` and `_` forms | append a cell/slot to one field (or to all) = `set(field, slot.concat(...))` | the API-reference generator's examples; `push_` once in `manual/part12_scribble.md` (a Slot there) |
| `clear()` / `clear_()` | an empty registry (keeps policies) | only the API-reference generator's example |
| `prune()` / `prune_()` | drop fields that have no states = `drop` of the empty fields | only the API-reference generator's example |
| `profiles()` | per-field counts of cell kinds (a nested map) | used: `guide/scribble.md`, `manual/part12_scribble.md`, `manual/part13_recipes.md`; `count_kinds()` is the Registry-shaped form of the same counts |
| `sizes()` | field name to state count (a map) | none (the other `sizes` hits are PlussAI's Tensor); `shape`, `minstate`, `maxstate` and `nstate` give the numbers |
| `has_all` / `has_any` | field presence for a list | `has_all`: `guide/scribble.md` and `examples/guide/scribble_layered_config.cpp`; `has_any`: none |
| `combine(other, suffix)` | DataFrame and Catalog have it too (same name, same job) | not a duplicate |

(Caller search: `git grep` over every library, the tests, the examples and the docs, excluding Registry's own sources and
the generated API pages. A method whose only caller is the API-reference generator has no real user; it is a candidate
to remove under the "verify public API is actually used" rule, not a bug. Methods used by the guide or an example
(`profiles`, `has_all`, `sloc`) stay unless the owner says otherwise.)

## E. Real gaps by behavior (feeds R6 and later)

Behavior a lower tier has and Registry has under no name:

- Structure and reshape: `assign insert place reorder extend unify align aggregate factor flow fold stack lengthen pivot
  pivot_table tally contingency transpose unsqueeze update conform matmul` (R6).
- `sample` with a fraction, with replacement, and by axis (DataFrame has it; Catalog does not either: a Catalog gap
  first, then Registry).
- `add_prefix` / `add_suffix` (DataFrame only; Catalog has `rename` and key-axis selection by prefix but nothing that
  *adds* one): a DataFrame/Catalog/Registry gap in the same family, small.
- `move` / `swap` / `unstack` / `summarize` (DataFrame only). `summarize` is Catalog's `aggregate`/`stats` by behavior
  (check before adding); `move`/`swap` are `place`/`reorder` by behavior (R6, Catalog has both).
- SQL, grouping, sort builder, time series: R7 to R10, as planned.
- `loc` by label, `copy`, `nt().extract`, `tl().span`, the `SplitOptions` form of `split`: R11.
- `Catalog::stats(field, type)`, `clean`, `grep`, `featurize`, `tfidf`, `similarity`: text-mining helpers on one field
  that exist on Catalog only (and `grep`/`similarity` have no DataFrame form). Not in the parity plan; flagged for the
  owner (they are single-field Shelf/Stream/Slot operations wrapped in a Catalog call, not Catalog behavior).

## Decisions needed from the owner

- **DR7** `dropnull`/`dropnan`/`dropinf` family: keep Registry's per-field drop, or make it drop whole rows like Catalog
  and DataFrame (and keep the per-field drop under a name that says so)?
- **DR8** `size()` on Catalog and Registry counts fields while on every 1D type it counts cells: keep, or remove
  `size()`/`width()` aliases from the 2D types in favor of `nkeys` / `nfields`?
- **DR9** Registry's field-local `take(field, ...)`, `keep`, `morph`, `push`, `concat`, `prune`, `clear`: no callers but the docs generator, each equals Slot's
  method plus `set`. Remove them, or keep them under names that say they act on one field?
- **DR10** Remove the in-type aliases of section A (`nstreams`, `eloc`, `where`, `compare`, `sloc`, `sizes`, `view` on
  1D types ...) or keep one documented synonym per type? Recommended: one name per behavior, the DataFrame word where the
  tiers agree on one, and no aliases whose only job is a second spelling.

## Applied (2026-12-02), under the rule "a Catalog or Registry method with a DataFrame name does what DataFrame's does"

1. **`has`.** Field presence is `contains(key)` on Catalog and Registry (DataFrame's word; `contains_all`/`contains_any` on
   Registry). `has(value)` on Catalog and Registry is DataFrame's: a Bool entry per cell, true where the cell is the value
   (or one of several), an absent entry staying absent.
2. **`set`.** `set(name)` is DataFrame's assignment proxy (`catalog.set("x") = stream`, `registry.set("x") = slot`, and
   `set(names)` for several). The copying form is `assign` (Registry gained it; Catalog gained its brace-list forms). The
   pure `set(key, value)` forms are gone; `set_(...)` stays as the in-place call form, like `put_` and `rename_`.
3. **The drop family (DR7).** `dropnull dropnan dropinf dropposinf dropneginf dropinvalid` take DataFrame's
   `(fields = {}, all = false)`, and `dropnull` also its `DropOptions` (axis, threshold). Catalog's version only worked on
   equal-length data (it ANDed per-key flags positionally and raised on ragged ones); it now runs on the row engine, an absent
   entry never counting as flagged. Registry drops whole states across fields, a mixed field read cell by cell. One shared
   function (`kindle/RowDrop.h`, `detail::drop_flagged`) serves both. A field's own compaction is `map(dropnan)`.
   A typed field that lost every state stays numeric (an empty Series Slot used to tabelize as text).

Other collection types name field presence the same old way (`Archive::has(key)`, `Nexus::has(key)`, `Locus::has(key)`);
they are outside this rule's reach (not Catalog or Registry) and are left as they are.

4. **DR8, DR9 (applied).** `size()` and `width()` are gone from Catalog and Registry (`nkeys`/`nentries`, `nfields`/`nstate`).
   The field-local Registry methods `keep`, `morph`, `take(field, ...)`, `prune`, `clear`, `push`, `concat` are deleted
   (`extend` is the row append). `set_` is private on both types; `set(name) = ...` delegates to it.

5. **DR10 (applied to Catalog and Registry).** `height()`, `length()` (and `size()`/`width()` before them) are gone from both
   types, as are `eloc` (Catalog), `sloc` and `sizes` (Registry). Use `slice(start, stop)` for a position range, `slice(i,
   i + 1)` for one position, `shape()`, `nentries`/`maxentries`/`minentries`/`nkeys` and `nstate`/`maxstate`/`minstate`/
   `nfields` for the counts, and `fields(name).size()` for one field's length. Aliases that are DataFrame's own names
   (`where`, `compare`, `view`, `sort` on the 1D types) stay.

## Accessors: DataFrame against Catalog and Registry (2026-12-03)

Method sets of each accessor class (public names only; compared by what each does, since the accessor classes are the same
families under different prefixes). Catalog and Registry accessors are checked against DataFrame's.

| Accessor | DataFrame | Catalog | Registry | By behavior |
|---|---|---|---|---|
| labels() | 32 | 32+ | 32+ | **Parity (2026-12-03).** The nine level methods (`depth names part levels swap order rename drop map`), `duplicated`/`repeated` by level names, the brace-list `set({...})` and the `set`/`reset`/`sort` option-struct overloads are on both. Catalog and Registry carry the level names and separator next to the joined label text; the level methods rebuild DataFrame's own level structure on the row frame and call DataFrame's methods, so the results are DataFrame's. A carried level set only applies while every label still splits into that many parts. |
| feataxis() / keyaxis() / fieldaxis() | 8 | 8 | 12 | Parity. Registry adds `kind mixed nulls empty` (selecting fields by payload kind: mixed-kind bookkeeping, allowed). |
| cast() | 4 | 4 | 4 | Parity. |
| nt() | 24 | 24 | 19 | Catalog parity. **Registry lacks** `extract findall indicate partition split` (each makes new fields from one text field: Catalog's, per Note field; R11). |
| tl() | 32 | 32 | 31 | Catalog parity. **Registry lacks** `span` (R11). |
| ts(), its window and resampler | 33 / 5 / 11 | 33 / 5 / 11 | none | Catalog parity. Registry has no time-series accessor (R10). |
| case_study() | 7 | none | none | DataFrame's row-selection accessor: `at slice take labels span where pick`. Catalog has the same jobs under other names: `slice`, `take`, `where`/`filter`, `loc` (labels and `span` between two labels) and `at(row)` is `slice(i, i + 1)`; `pick(CasePick)` (a composite selection) has no counterpart in either. Registry has `slice take where filter` but **no `loc`** (R11). |
| plot(), plot3d() | yes | yes | none | By decision (DR5): a registry is `kindelize`d first. |
| sql() | yes | yes | yes | Parity (R7); no `prep_sql` on any. |
| group() / sort() builders | yes | yes | group yes, sort none | Group parity (R8); the sort builder is R9. |

What remains from the accessor audit: `nt()` expansions, `tl().span` and `loc` on Registry (R11), and the time-series
accessor on Registry (R10). `case_study()` stays DataFrame's (decision 2026-12-03): Catalog and Registry cover its jobs
with `slice`, `take`, `where`/`filter` and `loc`, and neither gets a `pick(CasePick)` accessor.

Not compared here: the parameter lists of the shared method names (signatures), which the earlier return-type scan
covered only for the three types' own methods.

## R12: the final audit (2026-12-03)

Re-run over the headers as committed after R11 (`46249183b`): the public method sets of DataFrame (195), Catalog (224) and
Registry (196), every accessor pair, and the return shape of every name the three share.

### Accessors: full parity

`labels` (32/32/32), `cast` (4/4/4), `nt` (24/24/24), `tl` (32/32/32), `ts` with its window and resampler (33/33/33, 5/5/5,
11/11/11), the sort builder (11/11/11), the group builder and the grouped methods, and `sql`. `feataxis`/`keyaxis`/`fieldaxis`
is 8/8/12 (Registry adds `kind mixed nulls empty`: mixed-kind bookkeeping). DataFrame's `case_study()` (7) is
`search()` on Catalog (9) and Registry (10): the seven, plus `present`/`absent` for ragged keys and, on Registry, `kind` for
mixed fields. The grouped terminals (`count sum mean ...`) are generated by macros and are on all three.

### Same name, same behavior

No shared name returns a different kind of thing than DataFrame's, apart from the recorded per-tier shapes: results stay in
family (a reduction of columns gives a Stream or Slot, a per-column result a Catalog or Registry), `dtypes`/`ptypes` are a
Stream or Slot beside DataFrame's `DTypes` object, `contingency` and `factor` give a Catalog or Registry where DataFrame
gives its own result structs, and `unsqueeze` gives an Archive or an Axel where DataFrame gives an Atlas. The earlier
violations (`has`, `set`, the drop family, `take(field, ...)`, `size`/`width`) are fixed.

### What is left, by behavior

**DataFrame methods Catalog and Registry do not have** (a decision for each; none is a parity break by name):
- `bucketize` (bin numeric columns), `encode` (DataFrame's categorical encode), `match` (record matching between frames:
  Catalog's `match_keys` is the nearest thing), `unstack`.
- `features`, `feataxis`, `ncases`, `nfeatures`, `height`, `width`, `length`, `matrix`, `case_study`: by design (the type's own
  word, a count the tiers say with `nkeys`/`nentries`/`nfields`/`nstate`, `payloads()`, `search()`).

**Catalog methods Registry does not have:**
- `astype`, `transform`, `select` (static conditional select), `corr_with`: DataFrame has these too, so by the same-name rule
  Registry is behind both.
- `join`, `merge`, `join_detailed`, `match_keys`, `audit_keys`: Catalog's relational joins. Registry has `unify` (a join on
  field values) and `extend`/`update`, not the relational family.
- `isabsent`, `fillabsent` (report and pad absent entries on request), `reduce` (several cross-key reductions in one
  pass), `stats`.
- Text-mining helpers on one field: `clean grep featurize keywords similarity stats tfidf`. Catalog-only (not DataFrame's).
- Persistence and cache plumbing: `load_streams save_streams load_labeled from_json to_json fingerprint identity stamp
  cache_stats display`. (Registry has its own `load`/`to_json`.)
- `plot`/`plot3d`: Registry has none by decision (`kindelize` first).

**Registry-only names, all explained:** `contains_all contains_any` (field presence for a list), `fieldaxis fields kinds
maxstate minstate nfields nstate` (the tier's vocabulary and the kinds policy), `profiles` (cell-kind counts per field, used by
the guide).

### Checklist C1 to C12 (the plan's)

C1 and C2 (bookkeeping first, then delegate; no public round trip): every pass delegates through the router or Catalog's own
accessor. C3 (results stay scribble): reductions give a Slot, `unsqueeze` an Axel, only `tabelize` a DataFrame. C4 and C6 (value,
null, absent distinct; row identity is Catalog's): `present`/`absent`, the drop family and the row operations treat an absent
state as neither null nor flagged. C5 (declared contracts): each pass's notes in `REGISTRY_PARITY_PLAN.md`. C7 and C8 (one policy
system; kinds policy resolved passed > carried > default): the ragged policy and `Policy::Kinds` everywhere that reads values.
C9 (family checks): the drop family, the label levels, grouping with kind-aware keys. C10 (same names): this audit. C11 (tests):
each pass compares with Catalog by fingerprint and has mixed-field cases. C12 (`pluss::Error` only; one- or two-word names;
reuse first): upheld; generators carry the repeated families (`gen_registry_*`).

Not yet true: C11's "copy-on-write isolation" is exercised for `set`/`set_`/level edits but not across every operation, and the
docs (C12, "docs after all upgrades") are still to be rewritten.

