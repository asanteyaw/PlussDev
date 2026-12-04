# Reproducible benchmarks

Keep measured results beside the workload, environment, source, and commands
that produced them. A performance target in a proposal is not a measurement.

| Measurement | Inputs and reproduction | Limit |
| --- | --- | --- |
| [Slot storage](../../PlussMic/docs/SLOT_STORAGE_BENCHMARK.md) | [Benchmark source](../../PlussMic/test/slot_storage_benchmark.cpp) and [five-repeat raw output](../../PlussMic/docs/slot_storage_benchmark_darwin_arm64_2026-11-29.txt); commands and machine details are in the report. | Measured on one macOS arm64 configuration; the storage crossover remains provisional. |
| [DataFrame operations](../../PlussMic/docs/sphinx/dataframe_benchmarks.md) | [Comparison runner](../../PlussMic/benchmarks/compare_dataframe_ops.py) and [result data](../../PlussMic/benchmarks/latest_dataframe_ops.json); commands are in the report. | Workloads and runtime conditions are specific to that run; the report does not claim general performance parity. |

For a new result, record the source revision, build type, compiler, platform,
input shape, repeat count, raw output, and exact command before comparing it
with another run.
