# Scribble Model Guide

## When To Use Scribble Types

The scribble model is the heterogeneous record layer:

- `Slot`: sequence of heterogeneous Pluss values
- `Registry`: named set of slots
- `Axel`: depth stack of registries

Use it when one field can hold different domain types, or when you want a lighter record/batch abstraction than `DataFrame`.

## Slot

```cpp
auto ids = pluss::scribble::Slot({
    pluss::make_series(1, pluss::codem::ScalarType::Int64),
    pluss::make_series(2, pluss::codem::ScalarType::Int64),
    pluss::make_series(3, pluss::codem::ScalarType::Int64),
});

ids.push_(pluss::make_series(4, pluss::codem::ScalarType::Int64));
auto even = ids.filter([](const pluss::scribble::Slot::Value& v) {
  return std::get<pluss::Series>(v).host<std::int64_t>()[0] % 2 == 0;
});
```

## Registry

```cpp
auto cities = pluss::scribble::Slot({
    pluss::make_note("Accra"),
    pluss::make_note("Tema"),
    pluss::make_note("Kumasi"),
});

auto registry = pluss::scribble::Registry({
    {"id", ids},
    {"city", cities},
});

auto selected = registry.fields({"id"});
auto renamed = registry.rename({{"city", "location"}});
auto profiled = registry.profiles();
```

## Axel

```cpp
auto train = registry;
auto test = registry.rename({{"city", "city_test"}});
auto labels = pluss::scribble::Slot({pluss::make_note("train"), pluss::make_note("test")});

auto axel = pluss::scribble::Axel({train, test}, labels);

auto first = axel.head(1);
auto combined = axel.concat_depth(first);
auto selected = axel.loc("test");              // one Registry
auto ordered = axel.label().sort();              // labels and registries move together
auto aligned = axel.label().align(pluss::scribble::Slot({
    pluss::make_note("test"), pluss::make_note("train")}));
```

`Axel::shape()` reports `(depth, maximum states, maximum fields)` for ragged
registries. Use `minstates()`/`maxstates()` and `minfields()`/`maxfields()` to
inspect their bounds; `nstates()` and `nfields()` require equal extents across
depth. Depth labels may be text, integers, or timestamps for `loc()`.
`label().sort()` requires one comparable label kind; mixed label kinds need an
explicit conversion before ordering. `ffill()` and `bfill()` work within each
Registry, preserving the depth labels.

## Kindle Bridge

```cpp
auto stream = ids.kindelize();
auto catalog = registry.kindelize();
auto archive = axel.kindelize();

auto back_slot = stream.scribbelize();
auto back_registry = catalog.scribbelize();
auto back_axel = archive.scribbelize();
```
