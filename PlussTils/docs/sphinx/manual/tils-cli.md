# The pluss command

```{raw} html
<meta name="pluss-doc-kind" content="guide">
```

[Back to PlussTils](../index.md) · [PlussTils Core Manual](core.md)

`pluss` is a small command in the `bin` folder of the PlussII download. It builds and runs a single C++ file against that download with one command, starts a new project, and checks that your machine can build against PlussII. It needs only CMake and a C++20 compiler, which the download needs anyway.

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

`run` accepts these options before the program's own arguments.

| Option | Meaning |
|---|---|
| `--release` or `--debug` | the build type; the default is `RelWithDebInfo`, which keeps the stack traces that errors print readable |
| `--verbose` | show the build output instead of only showing it when the build fails |
| `--clean` | discard the cached build and start again |

What `run` does for you:

- **One build folder per download.** Every program you run is a target of one project kept in your cache folder, and they all share a precompiled header of `<pluss/pluss.h>`. The first program pays for reading PlussII's headers; the ones after it do not.
- **No work when nothing changed.** A program that has not changed since it was last built runs at once, without calling the build tool. A program that has changed is compiled again; the decision is made from the content of the files, not only their times, so a file you save and run again within the same second is never mistaken for an unchanged one.
- **The program is yours.** It runs in your current folder, receives the arguments after the file (or after `--`), and its exit code is `pluss`'s exit code.

On Windows `run` and `doctor` use the Visual Studio 2022 generator with the ClangCL toolset, which is what the download is built with. Set `PLUSS_CMAKE_ARGS` to add arguments to the CMake configure step on any system.

## Worked tour

The transcripts below are from a Mac. Lines that begin with `$` are what you type.

## Example 1: Check the setup

```text
$ pluss doctor
pluss 0.0.6 (transient)

  [ok]   PlussII download: /path/to/plussii
  [ok]   CMake package files found
  [ok]   cmake version 3.31.5
  [ok]   a C++ compiler was found and CMake can use this download
  [ok]   a test program compiled and linked against this download
  [ok]   the test program ran

PlussII 0.0.6 (transient, Release)
compiler:  AppleClang 21.0.0.21000401
system:    macOS arm64
platforms: cpu
sum:       6

Everything needed is in place.
```

Each line is a check: the download is where `pluss` expects, CMake is new enough, a compiler was found, a program compiled and linked against this download, and it ran. The last lines are that program's own output, which is the version, compiler, system and compute platforms. If a step fails, the line says what to fix and shows the tool's own message.

## Example 2: Run a file

```cpp
#include <pluss/pluss.h>
#include <pluss/tils/kit/datastore.h>

#include <iostream>

int main(int argc, char** argv) {
  auto sales = pluss::loader::datastore("sales").frame();
  std::cout << sales.head(3) << '\n';

  std::cout << "arguments:";
  for (int i = 1; i < argc; ++i) std::cout << ' ' << argv[i];
  std::cout << '\n';
}
```

```text
$ pluss run hello.cpp
===============================================
     | city    month    units  revenue  returns
-----------------------------------------------
0    | Accra   2024-01  116    27.84    3      
1    | Tema    2024-01  90     19.8     2      
2    | Kumasi  2024-01  144    33.84    4      
-----------------------------------------------
[3 cs x 5 feat]
arguments:

$ pluss run hello.cpp -- --flag x
arguments: --flag x
```

The program printed the first rows of an example table and the arguments it received. Run it again unchanged and it starts immediately.

## Example 3: Two programs sharing an implementation

A program's own file is the only one to name. Its local headers bring their implementation files with them, however deep. A header is looked for beside the file that includes it, in the program's folder and in the project's `include/` folder: the one beside the program, or in the nearest folder above it, so `src/audit/audits.cpp` finds the `include/` at the top of the project. Its implementation is the file with the same name beside it or in the project's `src/` folder, at the header's path under `include/` or with its leading folders left off (`include/banking/io/data_loader.h` and `src/io/data_loader.cpp`, the layout used in the [notebook guide](tils-notebook.md)), or the only file of that name under `src/`. Here here `app2.cpp` includes `stats.h`, whose `stats.cpp` includes `util/geo.h`, so `util/geo.cpp` is built into `app2` as well.

```text
myproject/
  app1.cpp        int main(): uses spread() from stats.h
  app2.cpp        int main(): uses disc() from stats.h
  stats.h         declares spread() and disc()
  stats.cpp       defines them; includes "util/geo.h"
  util/geo.h      declares circle_area()
  util/geo.cpp    defines it
```

```text
$ pluss run app1.cpp app2.cpp
pluss: running app1.cpp
app1 spread: 8 args:0
pluss: running app2.cpp
app2 disc: 12

$ pluss run stats.cpp
pluss: stats.cpp has no int main(), so it is not a program. pluss run builds and runs programs; a file that implements a header is built with every program that includes that header.
```

Editing any of these files, `util/geo.cpp` included, rebuilds the programs that use it on their next run.

With `--parallel` the programs are built first and then run at the same time. Their output is kept apart and printed whole, in the order they were named, so lines of two programs never mix; `pluss` ends with the exit code of the first program that failed, after all of them have run.

```text
$ pluss run app1.cpp app2.cpp --parallel
== app1.cpp (exit code 0)
app1 spread: 8 args:0
== app2.cpp (exit code 0)
app2 disc: 12
```

## Example 4: Check a program and report a run

`pluss check` builds a program the way `pluss run` does and stops before running it, so it answers one question: does this compile and link against this PlussII? With `--json` the answer is data, one entry per error, which an editor or an AI assistant can act on; `-` takes the code from standard input.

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
{"ok": false, "stage": "build", "diagnostics": [{"file": "/home/you/bad.cpp", "line": 4, "column": 14, "severity": "error", "message": "no member named 'no_such_method' in 'pluss::codem::Series'"}, {"file": "/home/you/bad.cpp", "line": 5, "column": 10, "severity": "error", "message": "use of undeclared identifier 'undefined_name'"}]}

$ pluss check good.cpp
ok: good.cpp compiles and links against PlussII 0.0.6
```

`pluss run --report` runs a program and keeps a record of the run that can be read without the code: one page with what it printed, every table and plot it showed (`show()` hands them to the page instead of opening a window), how it ended, and its source.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <iostream>
int main() {
  auto df = pluss::loader::datastore("sales").frame();
  std::cout << "rows: " << df.ncases() << "\n";
  df.head().show();
  df.plot().line("month", "revenue").show();
}
```

```text
$ pluss run --report good.cpp
rows: 24
pluss: wrote the report to /home/you/good-report.html (2 tables and plots, exit code 0)
```

## Example 5: Start a project

```text
$ pluss new myproject
created /home/you/myproject

  cd myproject
  cmake --preset default
  cmake --build --preset default
  ./build/myproject
```

The preset names the download that made the project, so `cmake --preset default` finds PlussII with no further arguments. Move the project to another download by changing `CMAKE_PREFIX_PATH` in `CMakePresets.json`.

## Pitfalls

- **`pluss` must stay in `bin`.** It looks for `include/pluss/pluss.h` beside its own folder. Copying only the executable elsewhere stops it from finding PlussII.
- **Name programs, not implementation files.** Each file named is a program and must have `int main()`; `pluss run a.cpp b.cpp` runs `a`, then `b`. A file that implements a header (`helpers.cpp` beside `helpers.h`, or `src/bs.cpp` for `include/.../bs.h`) is never named: it is built with every program that includes `"helpers.h"`. Naming it says it has no `main()`. The first word that is not a `.cpp` file (or everything after `--`) is passed to each program as its arguments.
- **Local headers.** A header beside your source, or under its `include/` folder, is tracked for changes, and so is every implementation file found with it. A header elsewhere is tracked by the build tool; use `--clean` if you ever suspect a stale build.
