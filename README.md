# Forscape
## A language and editor for scientific computation

![Forscape](doc/readme/limerick.png?raw=true "Forscape")

### Focus on the problem, not the implementation details

**Forscape** is a small scripting language and editor for scientific computation, built around low-cost abstraction, static checking, and 2D math rendering so that equations, matrices, fractions, and calculus can be written close to how they appear in papers and notes.

![Editor interaction](doc/readme/EditorInteraction.gif?raw=true "Editor interaction")

Forscape has particular emphasis on matrices and calculus: standard matrix operations (multiplication, norms, determinants, matrix exponentials, cross products, slicing, transpose), exact symbolic and arbitrary-precision arithmetic (via KiCAS), symbolic and forward-mode automatic differentiation, and adaptive numerical integration are supported directly with mathematical syntax.

![Forscape is designed around matrices](doc/readme/root_finding.png?raw=true "Forscape is designed around matrices")

The editor and compiler work together in real time: matrix identifiers are bolded, types and dimensions are inferred and checked while typing, and hovering over an identifier or expression shows its inferred type, dimensions, and compile-time folded value.

![The editor code-model interaction has various matrix features](doc/readme/EditorMatrixFeatures.png?raw=true "The editor code-model interaction has various matrix features")

## Installation

*But first, a warning*. Forscape is in early alpha. Feedback and bug reports are welcome, but backward compatibility will be broken. The language syntax will be broken. The file encoding will be broken. Crashes are likely.

#### Windows

Download and run `ForscapeInstaller_Win64.exe` from the [Releases](https://github.com/JohnDTill/Forscape/releases) page, or compile from source below.

#### Linux

Download the `.deb` package (`amd64` or `arm64`) from the [Releases](https://github.com/JohnDTill/Forscape/releases) page and install with:

```bash
sudo apt install ./forscape_*.deb
```

Alternatively, compile from source below.

## Building from Source

#### Prerequisites
* A C++20 compiler (GCC, Clang, or MSVC)
* [CMake](https://cmake.org/) (3.21+)
* [Qt 6](https://www.qt.io/download) (`Qt6Widgets`, `Qt6Svg`, `Qt6SvgWidgets`)
* [Python 3](https://www.python.org/) on `PATH`
* [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` set (or equivalent system packages; see below)
* *Linux/macOS build tools when building GMP/MPFR/FLINT via vcpkg:* `autoconf`, `autoconf-archive`, `automake`, `libtool` (plus `m4` on macOS)

#### Optional
* [Graphviz](https://graphviz.org/) on `PATH` for inspecting AST/module DOT graphs

#### Configure, Build, and Test

```bash
cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

*(On Linux/macOS with vcpkg, pass `-DVCPKG_TARGET_TRIPLET=x64-linux` / `arm64-linux` / `arm64-osx`; on macOS with Homebrew Qt6, pass `-DCMAKE_PREFIX_PATH="$(brew --prefix qt)"`.)*

If you are building without vcpkg (e.g. using system packages on Linux/BSD/NixOS), omit `-DCMAKE_TOOLCHAIN_FILE` and provide the libraries listed below via standard CMake/pkg-config paths (and `-DFETCHCONTENT_SOURCE_DIR_KICAS=/path/to/KiCAS` for offline builds).

## Credits

Forscape builds on the following open-source libraries and fonts:

* **[KiCAS](https://github.com/JohnDTill/KiCAS)** — Symbolic and arbitrary-precision numeric kernel
* **[GMP](https://gmplib.org/)**, **[MPFR](https://www.mpfr.org/)**, and **[FLINT](https://flintlib.org/)** — Arbitrary-precision arithmetic and algebraic routines (dynamically linked under LGPL)
* **[Qt 6](https://www.qt.io/)** — Cross-platform GUI framework (dynamically linked under LGPL)
* **[Eigen](https://eigen.tuxfamily.org/)** — Dense linear algebra
* **[parallel-hashmap](https://github.com/greg7mdp/parallel-hashmap)** — Fast, memory-friendly hash maps and B-trees
* **[rapidfuzz-cpp](https://github.com/rapidfuzz/rapidfuzz-cpp)** — Fuzzy string matching for autocomplete
* **[readerwriterqueue](https://github.com/cameron314/readerwriterqueue)** — Lock-free single-producer/single-consumer queue
* **[mimalloc](https://github.com/microsoft/mimalloc)** — High-performance allocator
* **[Catch2](https://github.com/catchorg/Catch2)** — C++ test framework
* **Fonts:** [Computer Modern](https://www.fontsquirrel.com/fonts/computer-modern), [JuliaMono](https://github.com/cormullion/juliamono), and [Quivira](http://quivira-font.com/)

## License

Forscape is licensed under the [MIT License](./LICENSE). LGPL dependencies (GMP, MPFR, FLINT, and Qt) are dynamically linked.

[![C++ & Qt CI](https://github.com/JohnDTill/Forscape/actions/workflows/ci.yml/badge.svg)](https://github.com/JohnDTill/Forscape/actions/workflows/ci.yml)
[![Finished work](https://github.com/JohnDTill/Forscape/actions/workflows/to-do_check.yml/badge.svg)](https://github.com/JohnDTill/Forscape/actions/workflows/to-do_check.yml)
[![Publish Windows Installer](https://github.com/JohnDTill/Forscape/actions/workflows/promote_windows_installer.yml/badge.svg)](https://github.com/JohnDTill/Forscape/actions/workflows/promote_windows_installer.yml)
[![Publish Linux .deb Package](https://github.com/JohnDTill/Forscape/actions/workflows/promote_linux_deb.yml/badge.svg)](https://github.com/JohnDTill/Forscape/actions/workflows/promote_linux_deb.yml)
