# Stream::fillnull_

[Back to Stream API Reference](../../stream_api_reference)

## Signatures

```cpp
Stream& Stream::fillnull_(const pluss::Duration& value)

Stream& Stream::fillnull_(const pluss::mic::FillValue& value)

Stream& Stream::fillnull_(const pluss::Timeline& value)

Stream& Stream::fillnull_(double value)

Stream& Stream::fillnull_(std::string_view value)
```

## What It Does

This is part of the missing-data cleanup path and is usually applied before summaries, grouping, or export.

## Parameters

**value**

Replacement, fill, or write value used by mutation-style methods such as `put(...)`, `fillnull(...)`, or `replace(...)`.

## Returns

`Stream&`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.fillnull_();
```

### Output

```text
Series([10.0, 20.0, 30.0])
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.fillnull_();
```

### Output

```text
Series([10.0, 20.0, 30.0])
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.fillnull_();
```

### Output

```text
Series([10.0, 20.0, 30.0])
```
Example 4. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.fillnull_();
```

### Output

```text
Series([10.0, 20.0, 30.0])
```
Example 5. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.fillnull_();
```

### Output

```text
Series([10.0, 20.0, 30.0])
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="fillnull.html">
    <span class="label">Previous</span>
    <span class="title">fillnull</span>
  </a>
  <a class="next-link" href="fillposinf.html">
    <span class="label">Next</span>
    <span class="title">fillposinf</span>
  </a>
</div>
