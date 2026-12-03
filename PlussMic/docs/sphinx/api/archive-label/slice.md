# ArchiveLabelAccessor::slice

[Back to ArchiveLabelAccessor API Reference](../../archive_label_accessor_api_reference)

## Signature

```cpp
Stream ArchiveLabelAccessor::slice(std::string_view start, std::string_view stop)
```

## What It Does

Returns a smaller preview cut from the current object so you can inspect rows or depth items without carrying the full payload forward.

## Parameters

**start**

Inclusive starting position of the slice.

**stop**

Exclusive ending position of the slice.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Inspect one contiguous positional slice from the current object.

```cpp
using namespace pluss::kindle::literals;
auto c0 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0})),
});
auto c1 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({30.0, 40.0})),
});
auto archive = pluss::kindle::Archive({c0, c1}, pluss::kindle::Stream(pluss::make_note({"train", "test"})));
auto label = archive.label();

auto out = label.slice("units", "units");
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="set.html">
    <span class="label">Previous</span>
    <span class="title">set</span>
  </a>
  <a class="next-link" href="sort.html">
    <span class="label">Next</span>
    <span class="title">sort</span>
  </a>
</div>
