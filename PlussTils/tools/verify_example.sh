#!/bin/bash
# Compiles one PlussBI documentation example into an executable. Usage: verify_example.sh SOURCE.cpp OUTPUT
# Set PLUSSDEV_EXTRA_SRCS to a space-separated list of library .cpp files to compile into the program (for checking a source change
# before the library is rebuilt). Set PLUSSDEV_BUILD and PLUSS_DEP_PREFIX for your build.
set -euo pipefail
SRC="$1"
OUT="$2"
DEV="${PLUSSDEV_ROOT:-$(cd "$(dirname "$0")/../.." && pwd)}"
BUILD="${PLUSSDEV_BUILD:-$DEV/build_cpp_env}"
DEPS="${PLUSS_DEP_PREFIX:-${CONDA_PREFIX:-}}"
if [[ -z "$DEPS" ]]; then
  echo "Set PLUSS_DEP_PREFIX to the dependency prefix (or activate the build environment)." >&2
  exit 2
fi
SDKROOT="${SDKROOT:-$(xcrun --sdk macosx --show-sdk-path)}"
/usr/bin/clang++ \
  -DACCELERATE_NEW_LAPACK=1 -DCODEH_ENABLE_DURATION_SURFACE -DCODEH_ENABLE_INDEX_ACCESSOR_SURFACE \
  -DCODEH_ENABLE_TIMELINE_SURFACE \
  -DPLUSSTILS_VIEW_HAVE_GTK_WEBKIT=0 -DPLUSSTILS_VIEW_HAVE_MAC_WEBKIT=1 \
  -DPLUSSTILS_VIEW_HAVE_WIN_WEBVIEW2=0 -DPLUSSTILS_VIEW_HAVE_X11_SHELL=0 \
  -DPLUSS_HAS_ACCELERATE=1 -DPLUSS_HAS_CUDA=0 -DPLUSS_HAS_MPS=1 \
  -I"$DEV/PlussMic/include" -I"$DEV/PlussMic/src" \
  -I"$DEV/PlussAI/include" -I"$DEV/PlussAI" \
  -I"$DEV/PlussPl/include" -I"$DEV/PlussTils/include" \
  -I"$DEV/PlussMa/include" -I"$DEV/PlussMa/Math/Numerical/optimization" \
  -I"$BUILD/generated" \
  -I"$DEV/PlussQit/include" -I"$DEV/PlussQit/src" \
  -I"$DEV/PlussMic" \
  -I"$DEV/PlussTils/src/PlussBI/../../include" -I"$DEV/PlussTils/src/PlussBI/../../third_party/httplib" \
  -isystem "$DEPS/include" \
  -O1 -std=c++20 \
  -isysroot "$SDKROOT" \
  -o "$OUT" "$SRC" ${PLUSSDEV_EXTRA_SRCS:-} \
  -Wl,-search_paths_first -Wl,-headerpad_max_install_names \
  -L"$DEPS/lib" -Wl,-rpath,"$DEPS/lib" \
  "$BUILD/libpluss.a" "$BUILD/PlussMic/libPlussMic.a" \
  -lparquet -larrow -lcurl \
  "$BUILD/PlussPl/libPlussPl.a" "$BUILD/libpluss.a" \
  "$BUILD/PlussQit/libplussqit_codeh.a" "$BUILD/PlussQit/libplussqit_codem.a" \
  -framework Accelerate -framework MetalPerformanceShaders -framework Foundation -framework MetalPerformanceShadersGraph \
  "$BUILD/PlussQit/libplussqit_coden.a" -lunistring \
  "$BUILD/PlussTils/libPlussTilsCore.a" "$BUILD/PlussTils/view/libPlussTilsView.a" \
  -lzip \
  -framework Cocoa -framework UniformTypeIdentifiers -framework WebKit -framework QuartzCore \
  -framework CoreText -framework CoreFoundation -framework CoreGraphics -framework CoreVideo -framework Metal \
  "$BUILD/PlussTils/src/PlussBI/libPlussBI.a" \
  -lsqlite3
