# Axel API Reference

This page documents the full public `Axel` surface for depth-stacked registries.

## Using This Reference

- Use the left sidebar to open one method page at a time.
- Each method page contains its own signatures, parameter details, notes, verified outputs, and working previous/next navigation.
- This landing page stays intentionally short so the content panel is not one giant scroll of every method.

## Method Pages

The sidebar lists methods alphabetically. You can also use the search box to jump directly to a method name.

## Accessors

`Axel` exposes:

- `fields(keys)` -> `Axel` projection
- `fieldaxis()` -> [`fieldaxis`](axel_fieldaxis_accessor_api_reference.md)
- `cast()`, `nt()`, `tl()` -> nested accessors over the current axel
- `label()` -> inspect, assign, clear, sort, or align the depth labels

Depth selection uses `dloc(i)` for a position and `loc(label)` for a text,
integer, or timestamp label. `sort_depth()` and `align_depth(labels)` move
whole Registries with their labels. `shape()` reports the ragged envelope;
`nfields()` and `nstates()` require equal extents, while their `min*` and
`max*` counterparts report the observed bounds. `ffill()` and `bfill()`
delegate to each Registry independently.

`save(path)` and `Axel::load(path)` write and read a native versioned snapshot.
Unlike `to_json()`, the snapshot keeps cell values and kinds, nulls, different
field lengths across and within registries, labels, and carried Registry
policies. Plotting remains a Table and Kindle feature for now.

```{toctree}
:hidden:
:maxdepth: 1

axel_fieldaxis_accessor_api_reference
axel_cast_accessor_api_reference
axel_note_accessor_api_reference
axel_timeline_accessor_api_reference
api/axel/aggregate_depth
api/axel/cast
api/axel/concat_depth
api/axel/defined
api/axel/depth
api/axel/distinct
api/axel/dloc
api/axel/drop
api/axel/dropinf
api/axel/dropinvalid
api/axel/dropnan
api/axel/dropneginf
api/axel/dropnull
api/axel/dropposinf
api/axel/empty
api/axel/fieldaxis
api/axel/fields
api/axel/fillinf
api/axel/fillinvalid
api/axel/fillnan
api/axel/fillneginf
api/axel/fillnull
api/axel/fillposinf
api/axel/flow
api/axel/freq
api/axel/has
api/axel/head
api/axel/invalid
api/axel/isinf
api/axel/isnan
api/axel/isneginf
api/axel/isnull
api/axel/isposinf
api/axel/kindelize
api/axel/load
api/axel/labels
api/axel/map
api/axel/map_registries
api/axel/max_depth
api/axel/mean_depth
api/axel/min_depth
api/axel/ndistinct
api/axel/notinf
api/axel/notnan
api/axel/notnull
api/axel/nt
api/axel/registries
api/axel/registry
api/axel/rename
api/axel/save
api/axel/show
api/axel/size
api/axel/slice
api/axel/squeeze
api/axel/std_depth
api/axel/sum_depth
api/axel/tabelize
api/axel/tail
api/axel/tl
api/axel/to_json
api/axel/to_string
api/axel/unique
api/axel/var_depth
```
