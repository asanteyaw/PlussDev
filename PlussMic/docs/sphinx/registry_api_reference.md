# Registry API Reference

This page documents the full public `Registry` surface for named scribble slots.

## Using This Reference

- Use the left sidebar to open one method page at a time.
- Each method page contains its own signatures, parameter details, notes, verified outputs, and working previous/next navigation.
- This landing page stays intentionally short so the content panel is not one giant scroll of every method.

## Method Pages

The sidebar lists methods alphabetically. You can also use the search box to jump directly to a method name.

## Accessors

`Registry` exposes:

- `fields(keys)` -> `Registry` projection
- `fieldaxis()` -> [`fieldaxis`](registry_fieldaxis_accessor_api_reference.md)
- `cast()`, `nt()`, `tl()` -> nested accessors over the current registry

```{toctree}
:hidden:
:maxdepth: 1

registry_fieldaxis_accessor_api_reference
registry_cast_accessor_api_reference
registry_note_accessor_api_reference
registry_timeline_accessor_api_reference
api/registry/abs
api/registry/add
api/registry/aggregate
api/registry/align
api/registry/all
api/registry/any
api/registry/arrange
api/registry/assign
api/registry/begin
api/registry/bfill
api/registry/bottom
api/registry/cast
api/registry/clip
api/registry/combine
api/registry/compare
api/registry/conform
api/registry/contains
api/registry/contains_all
api/registry/contains_any
api/registry/contingency
api/registry/corr
api/registry/count
api/registry/count_kinds
api/registry/covar
api/registry/csmax
api/registry/csmin
api/registry/cummax
api/registry/cummin
api/registry/cumprod
api/registry/cumsum
api/registry/defined
api/registry/describe
api/registry/distinct
api/registry/div
api/registry/drop
api/registry/drop_duplicates
api/registry/dropinf
api/registry/dropinvalid
api/registry/dropnan
api/registry/dropneginf
api/registry/dropnull
api/registry/dropposinf
api/registry/dtypes
api/registry/duplicated
api/registry/empty
api/registry/end
api/registry/eq
api/registry/equals
api/registry/exp
api/registry/extend
api/registry/factor
api/registry/ffill
api/registry/fieldaxis
api/registry/fields
api/registry/fillinf
api/registry/fillinvalid
api/registry/fillnan
api/registry/fillneginf
api/registry/fillnull
api/registry/fillnull_
api/registry/fillposinf
api/registry/filter
api/registry/floordiv
api/registry/flow
api/registry/fold
api/registry/freq
api/registry/ge
api/registry/get
api/registry/gt
api/registry/has
api/registry/head
api/registry/height
api/registry/info
api/registry/info_string
api/registry/insert
api/registry/interp
api/registry/invalid
api/registry/isinf
api/registry/isnan
api/registry/isneginf
api/registry/isnull
api/registry/isposinf
api/registry/kindelize
api/registry/kinds
api/registry/kurtosis
api/registry/labels
api/registry/land
api/registry/le
api/registry/length
api/registry/lengthen
api/registry/load
api/registry/load_csv
api/registry/load_excel
api/registry/load_json
api/registry/load_parquet
api/registry/load_txt
api/registry/log
api/registry/lor
api/registry/lt
api/registry/lxor
api/registry/map
api/registry/map_
api/registry/mask
api/registry/matmul
api/registry/max
api/registry/maxstate
api/registry/mean
api/registry/median
api/registry/min
api/registry/minstate
api/registry/mod
api/registry/mode
api/registry/mul
api/registry/ndistinct
api/registry/ne
api/registry/nfields
api/registry/notinf
api/registry/notnan
api/registry/notnull
api/registry/nstate
api/registry/nt
api/registry/observe
api/registry/payloads
api/registry/percentiles
api/registry/pivot
api/registry/pivot_table
api/registry/place
api/registry/pow
api/registry/prod
api/registry/profiles
api/registry/ptypes
api/registry/put
api/registry/put_
api/registry/query
api/registry/radd
api/registry/ragged
api/registry/rand
api/registry/rank
api/registry/rdiv
api/registry/rename
api/registry/rename_
api/registry/reorder
api/registry/repeated
api/registry/replace
api/registry/reshuffle
api/registry/rfloordiv
api/registry/rmod
api/registry/rmul
api/registry/ror
api/registry/round
api/registry/rpow
api/registry/rsub
api/registry/rtruediv
api/registry/rxor
api/registry/sample
api/registry/save_as
api/registry/save_csv
api/registry/save_excel
api/registry/save_json
api/registry/save_parquet
api/registry/save_txt
api/registry/scan
api/registry/scribbelize
api/registry/se
api/registry/set
api/registry/shape
api/registry/shift
api/registry/show
api/registry/shownull
api/registry/shuffle
api/registry/sizes
api/registry/skew
api/registry/slice
api/registry/sloc
api/registry/split
api/registry/stack
api/registry/std
api/registry/sub
api/registry/sum
api/registry/tabelize
api/registry/tail
api/registry/take
api/registry/tally
api/registry/title
api/registry/title_
api/registry/tl
api/registry/to_json
api/registry/to_string
api/registry/top
api/registry/transpose
api/registry/truediv
api/registry/unify
api/registry/unique
api/registry/unsqueeze
api/registry/update
api/registry/var
api/registry/view
api/registry/where
api/registry/zoom
```
