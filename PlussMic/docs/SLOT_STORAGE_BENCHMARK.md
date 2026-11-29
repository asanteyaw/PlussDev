# Slot storage benchmark

Measured on 2026-11-29, macOS arm64, Release build, Clang 19.1.7. The benchmark
source is `PlussMic/test/slot_storage_benchmark.cpp`; the complete five-repeat
100,000-cell CSV output is in `slot_storage_benchmark_darwin_arm64_2026-11-29.txt`.

Run from the repository root after configuring a Release build:

```sh
cmake --build build_cpp_env --target plussmic_slot_storage_benchmark --parallel 4
build_cpp_env/PlussMic/test/plussmic_slot_storage_benchmark 100000 5 all
build_cpp_env/PlussMic/test/plussmic_slot_storage_benchmark 31 11 mixed
build_cpp_env/PlussMic/test/plussmic_slot_storage_benchmark 32 11 mixed
```

The first argument is the number of cells, the second is the number of repeats,
and the optional third argument selects one mix instead of `all`. Each timing
and byte count below is the median of five repeats. The source vector is built
outside each timed comparison. `variant_vector` copies that vector; `slot_packed`
constructs a Slot from the same input. `slot_materialized` constructs a Slot and
calls `values()`, which replaces its packed buffers with a direct value vector.
Cold access probes 4,096 distinct positions, warm access repeats those positions,
and the scan reads every position. `owned_retained_bytes` is measured separately
with freshly created cells moved into each representation, so their payload is
included. Other retained-memory columns measure the *additional* live bytes
while the common source vector remains alive. macOS uses the default malloc
zone's `size_in_use`; Linux uses `mallinfo2`, and Windows reports process private
bytes. These are process-level estimates, not exact deep sizes.

## 100,000-cell result

| Cell mix | Owned memory, direct / packed | Construction, direct / packed | Cold reads, direct / packed | Warm reads, direct / packed | Full scan, direct / packed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Numeric | 70.19 / 1.77 MiB | 6.60 / 25.36 ms | 0.040 / 1.475 ms | 0.005 / 0.037 ms | 0.68 / 24.50 ms |
| Text | 59.51 / 3.77 MiB | 2.10 / 11.99 ms | 0.030 / 1.442 ms | 0.005 / 0.032 ms | 0.54 / 25.12 ms |
| Numeric with nulls | 67.29 / 1.77 MiB | 6.51 / 24.15 ms | 0.039 / 1.256 ms | 0.005 / 0.033 ms | 0.75 / 21.68 ms |
| Numeric and text | 64.85 / 2.77 MiB | 5.08 / 17.44 ms | 0.038 / 1.697 ms | 0.006 / 0.034 ms | 0.77 / 26.01 ms |
| Mostly numeric | 69.13 / 2.14 MiB | 6.56 / 22.08 ms | 0.038 / 1.419 ms | 0.006 / 0.033 ms | 0.68 / 24.41 ms |
| Numeric, text, time, duration, null | 62.26 / 3.02 MiB | 5.32 / 18.64 ms | 0.037 / 2.201 ms | 0.006 / 0.035 ms | 0.73 / 41.41 ms |

For the mixed case, packed Slot owns about 3.02 MiB before reads, versus
62.26 MiB for a direct vector. The first 4,096 scattered
reads take about 2.20 ms on packed Slot versus 0.037 ms on the vector. After
those reads, the packed Slot's additional live allocation grows from 3.02 to
6.02 MiB. Repeated reads still pay the hash cache lookup: 0.035 versus 0.006
ms. After all cells have been read, the packed Slot's live-memory delta beyond
the common source is 75.53 MiB; the direct copy's delta is 41.20 MiB. The
packed representation therefore loses its memory advantage for full scalar
traversal. Materializing
`values()` up front also costs more than starting with a direct vector: for the
mixed case its construction plus materialization takes 54.86 ms and retains
64.09 MiB as an owned value.

## Current decision

Keep both representations. Packed storage is useful when large Slots undergo
bulk operations without scalar traversal; existing 100,000-cell fill and cast
measurements in `PARITY_AUDIT.md` improved under that path. Direct values are
better for repeated per-cell inspection. The current 32-cell switch remains a
provisional policy, not a measured universal crossover: at 31 mixed cells the
direct Slot and vector each retain about 20 KiB; at 32 the packed Slot retains
about 1.5 KiB but requires extra construction and first-read work. The absolute
times there are only microseconds, so this boundary needs workload-based tuning
before changing it. No public `Slot::Value` type or storage policy changed as
a result of this benchmark.
