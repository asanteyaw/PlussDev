# Stream::rank

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::rank(pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average, pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep, bool ascending = true, bool percentage = false)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**ties**

Tie policy for equal values: `Average`, `Lowest`, `Highest`, `First`, or `Dense`.

**nulls**

Null ranking policy: `Keep` leaves null ranks missing, `Top` ranks them first, and `Bottom` ranks them last.

**ascending**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**percentage**

When `true`, divide each rank by the number of ranked observations.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.rank();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="rand.html">
    <span class="label">Previous</span>
    <span class="title">rand</span>
  </a>
  <a class="next-link" href="rdiv.html">
    <span class="label">Next</span>
    <span class="title">rdiv</span>
  </a>
</div>
