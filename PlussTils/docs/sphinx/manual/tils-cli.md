# The pluss command

```{raw} html
<meta name="pluss-doc-kind" content="guide">
```

[Back to PlussTils](../index.md) · [PlussTils Core Manual](core.md)

`pluss` is a command in the `bin` folder of a PlussII download. It builds and runs C++ programs against that download, starts a new project, checks the build environment, and manages notebook kernels. The `run` and `check` workflows need CMake and a C++20 compiler. Kernel commands also need Python 3 and the notebook files in the download.

## How it works

The command finds everything from where it sits, so it works wherever the download was unpacked. Put the `bin` folder on your path, or call it by its full path.

| Command | What it does |
|---|---|
| `pluss run program.cpp [more.cpp ...] [-- arguments]` | builds each program (a file with `int main()`) against this PlussII and runs them one after another; the implementation of each local header a program includes (beside it, or in the `src/` folder that mirrors `include/`) is built with it |
| `pluss run --parallel a.cpp b.cpp` | builds the programs, then runs them at the same time; each one's output is printed whole, in the order named, under its name and exit code |
| `pluss run --report file.cpp` | runs the program and also writes `file-report.html`: everything it printed, and every table and plot it showed, in order, with its source (`--report=page.html` names the page) |
| `pluss check file.cpp [--json]` | builds without running and lists the compiler's and linker's errors (`--json` as data; `-` reads the code from standard input) |
| `pluss new name` | creates a project folder with a `CMakeLists.txt`, a `main.cpp`, a CMake preset that points at this download, a `.gitignore` and a short README |
| `pluss doctor` | builds and runs a test program against this download, and says what is missing if it cannot |
| `pluss kernel install [name]` | registers a notebook kernel for Jupyter and VS Code, under a name of your own if you give one (the name is also what they show) (see "Notebooks (preview)") |
| `pluss kernel check [--name name] [--fix] [notebook ...]` | checks a kernel and VS Code, and the notebooks named |
| `pluss kernel list` | the installed kernels: each one's name and the path it runs from, marked `(missing)` when that path is gone |
| `pluss kernel rename old new` | gives a kernel another name, without building anything again |
| `pluss kernel remove name [name ...]` | unregisters the kernels named and deletes their shared libraries; nothing is removed if one is not installed |
| `pluss kernel clean [--yes]` | removes, after asking, the kernels whose download or library is gone and the library folders no kernel uses |
| `pluss kernel purge [--yes]` | removes every PlussII kernel, after asking |
| `pluss version` | prints the version and channel |

`run` and `check` accept the common build options below. `run` additionally accepts `--parallel` and `--report`; `check` additionally accepts `--json`.

| Option | Meaning |
|---|---|
| `--release` or `--debug` | the build type; the default is `RelWithDebInfo`, which keeps the stack traces that errors print readable |
| `--verbose` | show the build output instead of only showing it when the build fails |
| `--clean` | discard the cached build and start again |

`pluss help` lists the commands, and `pluss version` prints the version and release channel. A source file ends in `.cpp`, `.cc`, or `.cxx`. Files named before the first program argument are treated as separate programs, each with its own `main()`. Put `--` before program arguments when an argument looks like a command option or source filename.

What `run` does for you:

- **One build folder per download.** Every program you run is a target of one project kept in your cache folder, and they all share a precompiled header of `<pluss/pluss.h>`. The first program pays for reading PlussII's headers; the ones after it do not.
- **No work when nothing changed.** A program that has not changed since it was last built runs at once, without calling the build tool. A program that has changed is compiled again; the decision is made from the content of the files, not only their times, so a file you save and run again within the same second is never mistaken for an unchanged one.
- **The program is yours.** It runs in your current folder, receives the arguments after the file (or after `--`), and its exit code is `pluss`'s exit code.

The cache is keyed by the extracted download and build type. `--clean` discards the cached build for that selection. When you update a header or implementation discovered alongside your program, the next run rebuilds affected targets. `--verbose` shows the build commands when you need to diagnose a configuration or compiler problem.

On Windows `run` and `doctor` use the Visual Studio 2022 generator with the ClangCL toolset, which is what the download is built with. Set `PLUSS_CMAKE_ARGS` to add arguments to the CMake configure step on any system.

## Practical Examples

These examples were run with a macOS development distribution. Paths, compiler versions, and the release channel vary by installation. Output excerpts retain the lines needed to understand the result.

### Example 1

Run `doctor` after extracting the download. It checks the package, compiler, link step, and an executable built against the selected distribution. A failed step reports what to fix; this run completed every step.

```text
$ pluss doctor
```

**Output excerpt**

```text
pluss 0.0.6 (development)
  [ok]   CMake package files found
  [ok]   a C++ compiler was found and CMake can use this download
  [ok]   a test program compiled and linked against this download
  [ok]   the test program ran
sum:       6
Everything needed is in place.
```

The full result also names the detected package path, CMake and compiler versions, operating system, and compute platforms. This development build used a local dependency prefix; released archives may carry their own dependencies.

### Example 2

Save this as `hello.cpp`. `pluss run` builds it against the selected download, executes it in the current directory, and passes arguments after `--` to the program. The Series sum gives a small check that the code reached the Pluss library.

```cpp
#include <pluss/pluss.h>
#include <iostream>

int main(int argc, char** argv) {
  auto values = pluss::make_series({1.0, 2.0, 3.0});
  std::cout << "sum: " << values.sum().item<double>() << '\n';
  std::cout << "arguments:";
  for (int i = 1; i < argc; ++i) std::cout << ' ' << argv[i];
  std::cout << '\n';
}
```

```text
$ pluss run hello.cpp
$ pluss run hello.cpp -- --flag x
```

**Output from the two runs**

```text
sum: 6
arguments:
sum: 6
arguments: --flag x
```

The second run reuses the cached build because the source did not change. The first run of a new download can take longer while the shared precompiled header is built.

### Example 3

Local implementation files can be discovered from a program's headers. In this small project `app1.cpp` includes `stats.h`, so `stats.cpp` is built with it. `app2.cpp` is a second independent program.

```text
myproject/
  app1.cpp
  app2.cpp
  stats.h
  stats.cpp
```

`stats.h`:

```cpp
int spread();
```

`stats.cpp`:

```cpp
#include "stats.h"
int spread() { return 8; }
```

`app1.cpp`:

```cpp
#include "stats.h"
#include <iostream>
int main() { std::cout << "spread: " << spread() << '\n'; }
```

`app2.cpp`:

```cpp
#include <iostream>
int main() { std::cout << "second: " << 12 << '\n'; }
```

```text
$ pluss run app1.cpp app2.cpp
```

**Output**

```text
pluss: running app1.cpp
spread: 8
pluss: running app2.cpp
second: 12
```

Use `--parallel` when the programs can run independently. Their outputs remain grouped in source-file order even if execution overlaps.

```text
$ pluss run app1.cpp app2.cpp --parallel
```

**Output**

```text
== app1.cpp (exit code 0)
spread: 8
== app2.cpp (exit code 0)
second: 12
```

Only name files with `main()` on the command line. `stats.cpp` is an implementation dependency, not a program to run.

### Example 4

`check` compiles and links without starting the executable. With `--json`, it returns structured diagnostics for an editor or AI coding assistant. Save this intentionally invalid program as `bad.cpp`:

```cpp
#include <pluss/pluss.h>
int main() {
  auto s = pluss::make_series({1.0, 2.0});
  auto t = s.no_such_method();
  return undefined_name;
}
```

```text
$ pluss check bad.cpp --json
```

**Diagnostic messages from the JSON output**

```text
line 4, column 14: no member named 'no_such_method' in 'pluss::codem::Series'
line 5, column 10: use of undeclared identifier 'undefined_name'
```

The JSON contains the source file path, `ok: false`, `stage: "build"`, and each diagnostic's line, column, severity, and message. After correcting the code, a successful check reports that it compiled and linked:

```text
$ pluss check good.cpp
ok: good.cpp compiles and links against PlussII 0.0.6
```

### Example 5

`--report` runs a program and saves its printed output and visual results in an HTML page. Here `show()` places a table and chart into that report. Save the program as `summary.cpp`:

```cpp
#include <pluss/pluss.h>
#include <pluss/tils/kit/datastore.h>
#include <iostream>

int main() {
  auto frame = pluss::loader::datastore("sales").frame();
  std::cout << "rows: " << frame.ncases() << '\n';
  frame.head().show();
  frame.plot().line("month", "revenue").show();
}
```

```text
$ pluss run --report summary.cpp
```

**Output**

```text
rows: 24
pluss: wrote the report to /private/tmp/pluss-cli-doc/summary-report.html (2 tables and plots, exit code 0)
```

The report path follows the current directory; this example was run in a temporary one. To choose the report name, use `pluss run --report=analysis.html summary.cpp`. A named report applies to one program; with several programs use bare `--report` so each gets a separate page.

### Example 6

`pluss new` creates a normal CMake project. The generated preset names the distribution that created it. Build and run the project using these commands:

```text
$ pluss new research_app
$ cd research_app
$ cmake --preset default
$ cmake --build --preset default
$ ./build/research_app
```

**Output excerpts**

```text
created /private/tmp/pluss-cli-doc/research_app
-- Configuring done
-- Generating done
[100%] Built target research_app
0    | Accra     2024-01  116    27.84    3
[6 cs x 5 feat]
[8 cs x 3 feat]
```

This development build required an extra CMake dependency prefix at configuration time. The generated `main.cpp` reads the built-in sales data and prints its first rows and summary statistics. Once the project grows, add sources and targets to its `CMakeLists.txt` as in any other CMake project.

### Example 7

Build options belong to `pluss`; values after `--` belong to the executable. A release build has its own cache, separate from the default and debug builds.

```text
$ pluss run --release hello.cpp -- --input sample.csv
```

**Output**

```text
sum: 6
arguments: --input sample.csv
```

Use `--debug` for a debug build, `--verbose` for the compiler output, and `--clean` to discard the selected build cache when diagnosing a stale build. Ordinary source edits are detected without `--clean`.

### Example 8

Check several independent programs before a long run. Each named file must have its own `main()`; a nonzero command exit means at least one check failed.

```text
$ pluss check app1.cpp app2.cpp
```

**Output**

```text
ok: app1.cpp compiles and links against PlussII 0.0.6
ok: app2.cpp compiles and links against PlussII 0.0.6
```

For machine-readable results use `--json`. To check code from standard input rather than a named file, pass `-` as the source argument.

### Example 9

`version` identifies the download and channel selected by this executable. `help` lists its commands and build options. These two checks do not create a build.

```text
$ pluss version
$ pluss help
```

**Output excerpt**

```text
0.0.6 development
pluss 0.0.6 (development)
  pluss run program.cpp [more.cpp ...] [-- args]
  pluss check file.cpp [--json]
  pluss new name
  pluss kernel install [options]
  pluss doctor
  pluss version
```

Use `pluss kernel check` to diagnose notebook and VS Code integration before installing a kernel. It can report missing Python packages or an outdated editor extension independently of the C++ build. The [notebook guide](tils-notebook.md) covers installation, naming, checking, and removal in detail.

## Pitfalls

- **Keep `pluss` inside the download's `bin` folder.** It locates the adjacent headers and CMake package relative to its own executable. Put that folder on `PATH` instead of copying the executable alone.
- **Name programs, not implementation files.** Each source named on `run` has its own `main()`; a local `.cpp` implementing an included header is built with its program.
- **Use the selected distribution's dependencies.** If `doctor` reports a missing package, install it or provide its CMake prefix with `PLUSS_CMAKE_ARGS` as directed by the diagnostic.
