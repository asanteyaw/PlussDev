# Future

[Back to Parallel API Reference](parallel.md) · [Parallel guide](../manual/tils-parallel.md)

A `Future<T>` is the shared handle returned by `spawn`. Copies refer to the same task. A default-constructed future has no task; check `valid()` before using its other members. `get()` returns a copy of the stored result for a value-returning task, so the result type must support that use; for `Future<void>`, `get()` waits without returning a value.

## Methods

| Method | Result and behavior |
|---|---|
| `valid() const` | `true` if the future names a task. |
| `ready() const` | `true` if the task finished or was cancelled; it does not report success. |
| `wait_for(double seconds) const` | Waits up to the given duration; returns whether the task is finished or cancelled. |
| `get() const` | Waits, returns the value if any, and raises `pluss::Error` for cancellation or task failure. |
| `cancel() const` | Cancels only a task that is still queued; returns whether it changed the state. |

`ready()` and `wait_for()` are observations, not result retrieval. `wait_for()` may return `true` for a failed or cancelled task; use `get()` to distinguish these outcomes. A cancelled task cannot be restarted through the future. Cancellation cannot stop a task that is already running.

## Practical Examples

### Example 1

`wait_for` and `ready` observe a task without consuming its value. `get` remains available afterward.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto job = pluss::tils::spawn([] { return 18; });
  std::cout << "result: " << job.get() << '\n';
  std::cout << "ready after get: " << std::boolalpha << job.ready() << '\n';
  std::cout << "wait_for after get: " << job.wait_for(0.01) << '\n';
}
```

**Output**

```text
result: 18
ready after get: true
wait_for after get: true
```

### Example 2

Both future handles refer to one task, so `get` returns the same stored value through either handle.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto first = pluss::tils::spawn([] { return 9; });
  auto copy = first;
  std::cout << first.get() << ' ' << copy.get() << '\n';
}
```

**Output**

```text
9 9
```

### Example 3

The task's exception appears at `get`. Catch `pluss::Error` at the point where the result is required.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <pluss/exception.h>
#include <iostream>

int main() {
  auto job = pluss::tils::spawn([]() -> int { PLUSS_FAIL("invalid input"); });
  try {
    std::cout << job.get() << '\n';
  } catch (const pluss::Error& error) {
    std::cout << error.message() << '\n';
  }
}
```

**Output**

```text
spawn: the task failed: invalid input
```
