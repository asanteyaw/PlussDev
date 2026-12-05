# spawn

[Back to Parallel API Reference](parallel.md) · [Parallel guide](../manual/tils-parallel.md)

## Signature

```pluss-reference
template<class Fn> Future<std::invoke_result_t<Fn&>> spawn(Fn fn);
```

`spawn` places one no-argument callable on the shared pool and returns a [Future](parallel-future.md) immediately. The future's type follows the callable's return type, including `void`. Scheduling does not promise that the task has started when `spawn` returns. The callable owns the values it captures; if it captures by reference, the referenced object must remain alive until the task finishes. Capturing by value is usually the simpler rule.

The task's exception is stored. It becomes a `pluss::Error` when `get()` is called; simply dropping the future does not report a failure. If the task remains queued, a waiting `get()` can execute it on the calling thread so one task can safely wait on another queued task.

## Practical Examples

### Example 1

Start two independent calculations and combine their results only when needed. In a real application these callables can perform model fitting, file loading, or numerical simulations.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto a = pluss::tils::spawn([] { return 20 * 2; });
  auto b = pluss::tils::spawn([] { return 3 + 4; });
  std::cout << a.get() + b.get() << '\n';
}
```

**Output**

```text
47
```

### Example 2

A `void` task can perform a side effect. `get()` waits for it and surfaces any failure before the result is read.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <atomic>
#include <iostream>

int main() {
  std::atomic<int> completed{0};
  auto job = pluss::tils::spawn([&] { completed.fetch_add(1); });
  job.get();  // Future<void>::get() waits and reports a task error.
  std::cout << "completed: " << completed.load() << '\n';
}
```

**Output**

```text
completed: 1
```

### Example 3

Capturing a value gives the task its own copy. Reassigning the caller's variable afterward does not change the task's input.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <string>

int main() {
  std::string prefix = "case";
  auto job = pluss::tils::spawn([prefix] { return prefix + "-1"; });
  prefix = "changed";
  std::cout << job.get() << '\n';
}
```

**Output**

```text
case-1
```
