# PlussII
Next-generation technical computing Ecosystem for C++.

## Download PlussII C++

For published versions, download the matching archive from the
[releases page](https://github.com/plussible/PlussII/releases), extract it,
and use `find_package(Pluss CONFIG REQUIRED)` with `Pluss::PlussII` in your
CMake project. See the [installation guide](docs/sphinx/installation.md) for
download and source build instructions.

## Quick Start

```cpp
#include <pluss/pluss.h>

int main() {
  using pluss::table::DataFrame;

  auto df = DataFrame::load_csv("path/to/data.csv");
  df.head();
  df.info();

  auto by_agency = df.features("Agency Name").freq();
  auto numeric_data = df.feataxis().series();

  auto df2 = df.assign("Lifecycle Cost x2", df.features("Lifecycle Cost") * 2.0);
  df2.save_csv("path/to/save/data.csv");
}
```

## Core Types

- `pluss::Series` (numeric/bool ND)
- `pluss::Note` (text ND)
- `pluss::Timeline` (time ND)
- `pluss::TimeIndex` (time 1D)
- `pluss::Duration` (elapsed time ND)

Doctrine:

- `Atlas -> DataFrame -> Shelf -> (Series/Note/Timeline/TimeIndex)`

## DataFrame API Style

- Feature axis terminology: `features(...)`
- Case axis terminology: `cases(...)`
- Preferred methods: `transform`, `arrange`, `assign`, `set`

## Loading and Saving

```cpp
using pluss::table::DataFrame;

auto csv = DataFrame::load_csv("data.csv");                // auto separator + auto engine
auto xlsx = DataFrame::load_excel("report.xlsx", "Prices");

csv.save_csv("out.csv");                                   // add_cases=false by default
xlsx.save_excel("out.xlsx", "Sheet1");
```

Workbook mode for Excel:

```cpp
auto wb = DataFrame::load_excel("report.xlsx", nullptr, true);
for (const auto& name : wb.sheet_names()) {
  wb.sheets(name).head();
}
```

## Documentation

- [Documentation home](docs/sphinx/index.md)
- [Installation and CMake](docs/sphinx/installation.md)
- [Quickstart](docs/sphinx/quickstart.md)
- [User guide](docs/sphinx/user_guide.md)
- API reference by space: [PlussQit](docs/sphinx/_local/PlussQit/api_reference.md), [PlussMic](docs/sphinx/_local/PlussMic/api_reference.md), [PlussMa](docs/sphinx/_local/PlussMa/api_reference.md), [PlussPl](docs/sphinx/_local/PlussPl/api_reference.md), [PlussAI](docs/sphinx/_local/PlussAI/api_reference.md), [PlussTils](docs/sphinx/_local/PlussTils/api_reference.md)
- [Development records](docs/development/README.md): proposals, audits, and measured benchmarks

## Build

### Preferred (preset)

```bash
cmake --preset cpp_env
cmake --workflow --preset cpp_env_build
```

### Manual

```bash
cmake -S . -B build
cmake --build build -j
```

## Requirements

- C++20 compiler
- CMake 3.28+
- LibTorch (for CodeM/CodeH paths)
- Optional: libzip for Excel I/O

## License

- `LICENSE`
- `NOTICE.md`
