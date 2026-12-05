# Parallel API Reference

[Back to PlussTils API Reference](../api_reference.md) · [Parallel guide](../manual/tils-parallel.md)

The parallel utilities run independent work on a shared thread pool. Their public surface is in `pluss::tils` and is available through `<pluss/tils/kit/parallel.h>` or the broader `<pluss/tils.h>`. Use the [guide](../manual/tils-parallel.md) for end-to-end examples and the pages below for contracts, return types, and failure behavior.

| Operation | Choose it when | Reference |
|---|---|---|
| `parfor` | Every index performs work and writes to its own destination. | [parfor](parallel-parfor.md) |
| `parmap` | Every index produces one collected result. | [parmap](parallel-parmap.md) |
| `spawn` | A separate job can overlap the caller's work. | [spawn](parallel-spawn.md) |
| `Future<T>` | You need a result, readiness check, timeout, or queued-task cancellation. | [Future](parallel-future.md) |
| `wait`, `next`, `threads`, `ParforOptions` | You need a barrier, ready-result collection, or execution controls. | [Coordination](parallel-coordination.md) |

All loop indices are `std::int64_t`. Loop bounds are half-open. Loop bodies may accept an index alone or an index plus a deterministic per-index seed. Iteration order is unspecified. Unless noted otherwise, invalid runtime arguments and task failures surface as `pluss::Error`.

```{toctree}
:maxdepth: 1
:hidden:

parallel-parfor
parallel-parmap
parallel-spawn
parallel-future
parallel-coordination
```
