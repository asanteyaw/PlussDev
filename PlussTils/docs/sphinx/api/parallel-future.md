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

## Example 1: Poll without losing the value

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto job = pluss::tils::spawn([] { return 18; });
  if (!job.ready()) std::cout << "pending\n";
  if (job.wait_for(0.01)) std::cout << "finished within budget\n";
  std::cout << job.get() << '\n';
}
```

## Example 2: A copied handle names the same task

```cpp
#include <pluss/tils/kit/parallel.h>

int main() {
  auto first = pluss::tils::spawn([] { return 9; });
  auto copy = first;
  return first.get() == copy.get() ? 0 : 1;
}
```

## Example 3: Handle failure where the value is used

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
