# PlussHpc blueprint (a future seventh space)

Status: a plan, not code. Nothing here exists as a space yet. Written 2026-12-01 from what the repository has today and from
a survey of how other systems organise parallel and high-performance computing (sources at the end). Claims taken from
the survey are marked **(to verify)** when a single source or a vendor page is all there is.

## 1. What the space is for

PlussHpc is for **running work**, not for holding data: running many pieces at once, on many cores, processes, devices and
machines, and surviving, measuring and reproducing that. The data types stay where they are.

| It owns | It does not own |
|---|---|
| pools, tasks, futures, channels, schedulers | what a `Series`, `DataFrame` or `Catalog` is (PlussQit, PlussMic) |
| process and machine level work: workers, job submission, MPI | how one `Series` operation runs on a device (PlussQit's platforms: CPU, MPS, CUDA) |
| checkpoint and restart, retries, failure handling | model training loops and their distributed variants (PlussAI) |
| reproducible parallel randomness and reductions | numerical algorithms (PlussMa) |
| timing, scaling and efficiency reports | plots and tables of results (PlussPl, PlussMic) |

It calls the other spaces and they do not call it, with one exception: the lowest-level thread pool has to sit under
everything (see section 3).

## 2. Why a space, and when

A new space is justified when one of these holds:

1. **Dependencies** that PlussTils must not force on everyone: an MPI installation, a scheduler client, NCCL.
2. **Surface** large enough to need its own manual and API reference. A rough count by tier is in section 5; it
   reaches about 200 functions only once the process, cluster and MPI tiers exist.
3. **Its own release rhythm** (cluster tooling changes with sites, not with the data types).

Today none holds: thread loops need no dependency and are about a dozen functions. So the first space-sized step is the
first optional dependency (MPI or a scheduler), not more thread utilities. Until then the small parts stay in PlussTils.

**Decision recorded 2026-12-01:** `parfor`, `parmap`, `spawn`, `Future`, `wait`, `next` and `threads` stay in PlussTils as
`pluss::tils::…`. PlussHpc calls them (or builds on them) when it exists. No rename, no alias.

## 3. What exists today

| Piece | Where | Note |
|---|---|---|
| kernel thread pool (`parallel_for`, one job at a time, workers marked) | `PlussQit/src/MSharp/Parallel.h` | lowest layer; used by every Series kernel and by PlussMic |
| `parfor`, `parmap`, `spawn`, `Future`, `wait`, `next`, `threads` | `PlussTils/include/pluss/tils/kit/parallel.h` | its own pool; iteration seeds from `derive_seed` |
| `derive_seed(base, index)`, `rng_seed()` | `PlussTils/include/pluss/tils/kit/rng_seed.h` | the base of reproducible parallel randomness |
| `pluss run a.cpp b.cpp [--parallel]`, `pluss check`, `--report` | `PlussTils/tools/pluss_cli` | program-level parallelism on one machine |
| device platforms for a Series | PlussQit (`Platform::CPU/MPS/CUDA`) | single-device; CUDA cluster test runner in `docs/CODEM_CUDA_CLUSTER_HARDWARE_TESTS.md` |
| ad hoc pools | `PlussMa/.../multigrid.h` (own `std::thread` pool), `PlussMic` Nexus store and `parallel_csv_reader.cpp` (`std::async`), `PlussMa/.../lp/solve.h` (one thread that races the interior-point method against simplex, each stopping the other with a flag) | each decides its own thread count |
| MPI, NCCL, scheduler submission | nothing | no references anywhere in the sources |

**Design debt to settle first (before anything new):**

1. **Two pools.** `pluss::tils::threads(n)` sizes the PlussTils pool only. The Series kernels use the MSharp pool, which is
   fixed at the core count. "One setting for the number of threads" is therefore not yet true. The fix is to make the
   thread count one value, owned at the lowest layer (MSharp), read by both pools, and settable from `threads(n)`.
2. **Scattered pools.** The ad hoc pools above (the LP race is a different case, a deliberate two-way race, and can stay as it is) should use the shared pool and the same setting. They are in PlussMa and
   PlussMic, so the shared pool must live in PlussQit (MSharp), below them. PlussHpc then sits above it, not under it.
3. **Kernel pool serialization.** The MSharp pool runs one job at a time across the whole program, so several user
   threads doing Series work wait on each other in kernels. Tasks inside `parfor`/`spawn` avoid this by running kernels
   on their own thread; plain `std::thread` user code does not.

## 4. Principles (taken from what works elsewhere)

1. **The same code, local or remote.** `submitit` gives a `concurrent.futures`-like interface that switches between local
   execution and Slurm, including `map_array` for job arrays and checkpointing hooks. A PlussHpc `submit(fn)` should
   return the same `Future` as `spawn(fn)`, so moving from threads to a cluster is a change of where, not of how.
2. **Randomness follows identity, not threads.** Counter-based generators (Philox, Threefry, from Random123) are stateless
   functions of a key and a counter, so a number depends on the item it is for (a path id, a block id), never on which
   thread produced it. PlussTils already derives a seed per iteration; PlussHpc should offer counter-based streams for
   the finer cases (per element, per block) and keep results identical at any thread, process or rank count.
3. **A portable job interface.** PSI/J exists because every site's scheduler differs; its idea is one job description
   (resources, executable, environment) and one set of verbs (submit, status, cancel) over many schedulers. Copy the shape,
   not the code.
4. **Resources are explicit.** MATLAB's parallel pool and Ray's per-task resources both let a call say how many CPUs,
   GPUs or how much memory it needs. Tasks and jobs take a resource request; nothing is implied.
5. **Failures name their cause.** An error in an iteration, task, job or rank says which one and why (as `parfor` does now:
   "iteration 17 failed: …"). Retries are explicit and bounded.
6. **Checkpoint cheaply and often, durably and rarely.** VeloC and SCR (multilevel checkpointing) write frequent small
   checkpoints to node-local storage and rarer ones to the parallel file system; this is the design that scaled to large
   machines. Offer that shape, not a single "save everything" call.
7. **No dependency by default.** The core of the space builds with the standard library. MPI, CUDA, schedulers and
   profilers are found at configure time (as PlussTils finds PlussView and PlussBI) and each feature says plainly when it
   is unavailable.
8. **Standard C++ first.** C++17 parallel algorithms exist; `std::execution` (senders and receivers, P2300) was adopted
   for C++26 with NVIDIA's `stdexec` as the reference implementation, and `std::linalg` (P1673) is listed for C++26
   **(to verify the final status of each in the current working draft)**. Where a standard facility does a job, PlussHpc
   should interoperate with it (a PlussHpc pool usable as a `std::execution` scheduler), not compete with it.
9. **Do not wrap the big portability layers.** Kokkos and RAJA (performance portability across OpenMP, CUDA, HIP) and
   HPX (a distributed C++ standard library) are large projects with their own communities. PlussHpc should let their code
   run on Series memory (raw pointers and views), not re-implement them.

## 5. Candidate contents, by tier

Counts are rough planning estimates for the number of public functions and types, to show whether the space reaches the
size that justifies it. They are not commitments.

### Tier 0: exists (stays in PlussTils)

`parfor`, `parmap`, `spawn`, `Future` (`get`, `ready`, `wait_for`, `cancel`), `wait`, `next`, `threads`, `derive_seed`,
`rng_seed`. About 12.

### Tier 1: threads on one machine, no dependencies (about 40)

- **Reductions.** `parfor` with a reduction (MATLAB's reduction variables): `parsum`, `parmin`, `parmax`, `reduce(fn)`,
  with a fixed combination order option so results do not depend on thread count.
- **Scheduling options.** static, dynamic and guided iteration scheduling; a `chunk` policy; affinity and pinning.
- **Progress and cancellation.** a `Channel` for workers to send messages to the caller while a loop runs (MATLAB's
  `DataQueue` with `afterEach`); a cancellation token and early stop (MATLAB's `cancel`, `fetchNext` then stop);
  timeouts on tasks.
- **Per-worker state.** worker-local values created once per thread (MATLAB's `parallel.pool.Constant`): scratch buffers,
  a file handle, a model copy.
- **Task graphs.** `then`, `when_all`, `when_any`: continuations on futures, so a pipeline is declared, not hand-waited.
- **Scoped pools.** a `Pool` object with its own threads and limits (a library inside a program must not take every core).
- **Background batch.** `batch(fn)` for long work with results fetched later (MATLAB's `batch`).
- **Data-parallel helpers** that other spaces call: group-apply for DataFrame and Catalog (`apply` over groups, keys,
  catalogs of an Archive), `blocks` for chunked processing of data larger than memory (Dask's block idea).
- **Reproducible randomness.** counter-based streams (`Stream(seed, id)`), skip-ahead, per-element and per-block draws.
- **Deterministic reductions.** pairwise and fixed-order summation, so a parallel sum is bit-identical across runs.
- **Memory.** arena and pool allocation; pinned host memory for transfers to a device.

### Tier 2: processes on one machine (about 20)

Worker **processes** for isolation and for code that is not thread-safe: a process pool; Series in shared memory
(memory-mapped) so workers read the same data; a small job server behind `pluss run`; task serialization (function
name and arguments, not closures) over a local socket. First step toward Tier 3, and no new dependency.

### Tier 3: clusters through schedulers (about 35)

- **`Job` description:** resources (CPUs, GPUs, memory, time), program, environment, working directory, log paths.
- **`Cluster`:** submit, status, cancel, wait, logs. Backends: local, Slurm, PBS, LSF; a fake backend for tests.
- **`submit(fn, args)`** returning the same `Future` as `spawn`; **`map_array`** for job arrays with a concurrency limit.
- **`pluss hpc` command:** `pluss hpc submit program.cpp --array 100 --cpus 4 --time 2h`, generating and submitting the
  site's batch script; `pluss hpc status`, `cancel`, `logs`.
- **Requeue and resume hooks** tied to checkpoints (Tier 6).

### Tier 4: distributed memory with MPI (about 70; optional dependency)

- **`Comm`:** rank, size, split, barrier; point-to-point send and receive of Series and Notes.
- **Collectives on Series:** broadcast, scatter, gather, allgather, reduce, allreduce, alltoall, with the usual reduction
  operations and a deterministic option.
- **Distributed Series and DataFrame:** block distribution, halo exchange for stencils (PlussMa's PDE and fluids code),
  distributed group-by.
- **MPI-aware loops:** `parfor` over ranks, rank-level seeds from the same `derive_seed` scheme.
- **Later:** one-sided communication, GPU-aware transfers, NCCL for CUDA collectives.

### Tier 5: several devices at once (about 15)

PlussQit decides where one Series lives and runs. PlussHpc decides how many Series operations run on how many devices:
a device list, `parmap` over devices, streams or command queues and events for overlap, multi-device data-parallel
helpers. Needs the CUDA and MPS hardware test runners that already exist.

### Tier 6: resilience (about 20)

- **Checkpoint:** save and restore Series, DataFrame, Catalog and loop state through PlussII's own file formats;
  multilevel policy (node-local often, durable rarely).
- **Resumable loops:** `parfor` and job arrays that skip the iterations already done.
- **Retries:** bounded, with back-off and a reason recorded per attempt.
- **Fault injection** for tests: kill a worker, drop a message, fill a disk.

### Tier 7: measurement (about 15)

- **Regions:** `region("name")` annotations with a summary table, off by default and costing nothing when off (the
  approach of Caliper: annotate in code, enable at run time).
- **Scaling reports:** strong and weak scaling over thread, process or rank counts, with efficiency; `pluss hpc bench`.
- **Run reports:** extend `pluss run --report` with per-region time and the number of workers used.

Rough total: 12 + 40 + 20 + 35 + 70 + 15 + 20 + 15, about 227, of which about 12 exist.

## 6. Naming and layout

- Namespace `pluss::hpc` (method and function names of one or two words, as elsewhere). Likely names: `Pool`, `Channel`,
  `Local`, `Job`, `Cluster`, `Comm`, `Stream`, `checkpoint`, `region`, `reduce`, `then`, `batch`.
- Layout when created: `PlussHpc/include/pluss/hpc/`, `PlussHpc/src/`, `PlussHpc/test/`, `PlussHpc/docs/sphinx/` (manual and
  API reference in the same standard as the other spaces), a CMake target `Pluss::Hpc`, an umbrella header `pluss/hpc.h`,
  and an optional-dependency section modelled on PlussTils' handling of PlussView and PlussBI.
- Tier 0 stays in PlussTils; `pluss/hpc.h` includes it so one include gives the whole picture.

## 7. How to verify it

- **Determinism:** every parallel feature has a test that its results are identical at 1, 2 and all threads (and, for
  MPI, at 1, 2 and 4 ranks). This is the property users test first.
- **Fault tests:** each failure path (task error, cancelled task, killed worker, failed job) is exercised on purpose.
- **Scheduler tests without a cluster:** a fake `sbatch`, `squeue` and `scancel` on the PATH that behave like Slurm for the
  cases the code handles.
- **MPI tests:** `mpirun -n 2` and `-n 4` on Linux CI when MPI is installed; skipped, and reported as skipped, otherwise.
- **Scaling benchmarks** kept as an opt-in target (like `plussmic_stack_benchmark`), never part of the default test run.
- **Assistant check:** a few HPC tasks added to `plugins/plussii-code/evals` (parallel Monte Carlo, a sweep as a job
  array) so the AI-facing docs are measured against real requests.

## 8. Phases

| Phase | Content | Done when |
|---|---|---|
| A | settle the design debt in section 3: one thread count owned by MSharp, the ad hoc pools moved onto it | `threads(n)` changes the kernel pool and every pool in PlussMa and PlussMic; tests pass at 1, 2, N threads |
| B | Tier 1 in PlussTils beside the existing utilities: reductions, `Channel`, per-worker state, `then`/`when_all`, scoped `Pool`, counter-based streams | each has a guide example with real output and a determinism test |
| C | Tier 3 and the `pluss hpc` command with the fake scheduler tests | a job array runs end to end against the fake Slurm, and the same code runs locally |
| D | **create the space** (first optional dependency: MPI) and move Tier 1 and 3 into it | `Pluss::Hpc` builds with and without MPI; the API reference exists |
| E | Tier 4 MPI, then Tiers 5 to 7 as hardware and demand allow | each tier ships with its tests and reference pages |

Phases A to C do not need the new space and can happen in PlussTils and PlussQit now.

## 9. Open questions for the owner

1. Should `threads(n)` also limit the Series kernels, or only the utilities? (This blueprint assumes both.)
2. Which schedulers matter first: Slurm only, or PBS and LSF too?
3. MPI or a lighter socket-based process layer first? MPI is the standard on clusters but is a real dependency; a socket
   layer (Tier 2) works anywhere but reinvents transport.
4. Is multi-device GPU work expected to come from PlussAI first (training) or from here?
5. Is there a cluster to test on, or should all cluster code be built against the fake scheduler until one exists?

## Sources

- Kokkos and RAJA: performance portability layers, and their share of ECP C++ projects: [Exascale Computing Project, Kokkos/RAJA](https://www.exascaleproject.org/research-project/kokkos-raja/); [ALCF programming models slides](https://www.alcf.anl.gov/sites/default/files/2023-10/Programming_Models_Kokkos_RAJA_0.pdf).
- HPX, a C++ standard library for parallelism and concurrency: [arXiv 2401.03353](https://arxiv.org/pdf/2401.03353).
- MATLAB's parallel language (parfor, parfeval, spmd, batch, distributed and GPU arrays): [parallel language decision tables](https://www.mathworks.com/help/parallel-computing/parallel-language-decision-tables.html); and MATLAB's own `parfeval`, `parforOptions`, `Future` and `DataQueue` sources, read from the local installation.
- Dask and Ray, futures and task graphs, cluster deployment: [Ray paper, arXiv 1712.05889](https://arxiv.org/pdf/1712.05889); [Dask related work](https://distributed.dask.org/en/stable/related-work.html); [executorlib comparison](https://executorlib.readthedocs.io/en/latest/comparison.html) (a tool vendor's own page).
- `submitit` and Slurm job arrays: [Meta's announcement](https://ai.meta.com/blog/open-sourcing-submitit-a-lightweight-tool-for-slurm-cluster-computation).
- PSI/J, a portable job interface: [arXiv 2307.07895](https://arxiv.org/pdf/2307.07895).
- Checkpoint and restart: [VeloC](https://veloc.readthedocs.io/); [SCR](https://github.com/llnl/scr); [VELOC paper, arXiv 2103.02131](https://arxiv.org/pdf/2103.02131).
- Counter-based random numbers: [Random123](https://github.com/DEShawResearch/random123); [Philox in NumPy](https://numpy.org/devdocs/reference/random/bit_generators/philox.html).
- Performance instrumentation: [Caliper](https://software.llnl.gov/Caliper/).
- Standard C++: [C++26 std::execution on GPUs, arXiv 2510.14050](https://arxiv.org/pdf/2510.14050); [FAU HPC slides, "C++ is nearly all you need"](https://hpc.fau.de/files/2025/07/25_07_15_cpp_is_nearly_all_you_need.pdf).
- Not confirmed by this survey, to check before relying on them: the final status of `std::simd` and `std::linalg` in C++26; whether Snakemake now supports Slurm job arrays; floating-point reproducibility techniques for parallel sums (no source was found; the pairwise and fixed-order summation in Tier 1 is standard practice but is not cited here).
