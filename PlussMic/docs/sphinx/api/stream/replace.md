# Stream::replace

[Back to Stream API Reference](../../stream_api_reference)

## Signatures

```cpp
Stream Stream::replace(const pluss::Duration& from, const pluss::Duration& to)

Stream Stream::replace(const pluss::Duration& from, pluss::null_t to)

Stream Stream::replace(const pluss::Note& from, const pluss::Note& to)

Stream Stream::replace(const pluss::Note& from, pluss::null_t to)

Stream Stream::replace(const pluss::Series& from, const pluss::Series& to)

Stream Stream::replace(const pluss::Series& from, pluss::null_t to)

Stream Stream::replace(const pluss::Timeline& from, const pluss::Timeline& to)

Stream Stream::replace(const pluss::Timeline& from, pluss::null_t to)

Stream Stream::replace(double from, double to)

Stream Stream::replace(double from, pluss::null_t to)

Stream Stream::replace(pluss::null_t from, const pluss::Duration& to)

Stream Stream::replace(pluss::null_t from, const pluss::Note& to)

Stream Stream::replace(pluss::null_t from, const pluss::Series& to)

Stream Stream::replace(pluss::null_t from, const pluss::Timeline& to)

Stream Stream::replace(pluss::null_t from, double to)
```

## What It Does

This is part of the text-processing surface for note-backed or text-oriented data.

## Parameters

**from**

Boundary or replacement value used by this overload. Its type determines which payload family participates.

**to**

Boundary or replacement value used by this overload. Its type determines which payload family participates.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 5. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 6. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 7. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 8. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 9. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 10. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 11. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 12. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 13. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 14. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 15. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.replace();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="repeated.html">
    <span class="label">Previous</span>
    <span class="title">repeated</span>
  </a>
  <a class="next-link" href="rfloordiv.html">
    <span class="label">Next</span>
    <span class="title">rfloordiv</span>
  </a>
</div>
