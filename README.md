# McDst

McDst is a small data format (DST) for the output of Monte Carlo event
generators of heavy-ion collisions. It is based on [CERN ROOT](https://root.cern).

- Converters read the text output of a generator and write `name.mcDst.root`.
- A small library (`libMcDst`) reads these files: single files or lists of files.
- One analysis code then works for all generators.

## Documentation

| Document | Content |
|---|---|
| [docs/FORMAT.md](docs/FORMAT.md) | what is stored in a file, units, special values, backward compatibility |
| [docs/CONVERTERS.md](docs/CONVERTERS.md) | how to prepare and convert the output of each generator |
| [docs/EXAMPLES.md](docs/EXAMPLES.md) | commented analysis examples |
| [CHANGELOG.md](CHANGELOG.md) | what changed, and what to do with old files |

## Five-minute start

### 1. Requirements

- CERN ROOT 6 (the command `root-config --version` must work)
- a C++ compiler for C++17 or newer (the same standard as used to build ROOT)
- CMake 3.16 or newer (or `make`)
- zlib (the converters read `.gz` files)

macOS (Homebrew; first install the Xcode command line tools):

```sh
xcode-select --install
brew install root cmake
```

Fedora:

```sh
sudo dnf install gcc-c++ cmake make zlib-devel root root-hist root-physics root-genvector root-montecarlo-eg
```

Ubuntu: get ROOT from [root.cern/install](https://root.cern/install/) (for
example with conda-forge, as our automatic tests do):

```sh
conda create -n mcdst -c conda-forge root compilers cmake make zlib
conda activate mcdst
```

### 2. Build

Run these commands in the McDst directory:

```sh
cmake -S . -B build
cmake --build build -j
source mcdst_environment.sh    # sets MCDST, PATH and library paths (bash or zsh)
```

Run the `source` command again in each new terminal.

Without CMake: `make`, then `make converters`.

### 3. Convert

```sh
urqmd2mc test.f13              # UrQMD 3.4; creates test.mcDst.root
urqmd2mc test.f13 1000         # only the first 1000 events
```

All converters have the same options:

```
PROGRAM INPUT [NEVENTS] [-o OUTPUT] [--config FILE] [--keep-elastic]
```

`INPUT` may be compressed (`.gz`). `-h` prints all options.

| Program | Generator | Input | Built |
|---|---|---|---|
| `urqmd2mc` | UrQMD 3.x (3.4) | ftn13 or ftn14 | always |
| `urqmd40_2mc` | UrQMD 4.x (4.0) | ftn13 or ftn14 | always |
| `smash2mc` | SMASH | OSCAR2013 (Extended) particle list | always |
| `jam2mc` | JAM2 | `phase.dat` or `phase.dat.gz` | always |
| `pythia8gen` | PYTHIA 8 (generates events) | PYTHIA settings | `cmake -DMCDST_WITH_PYTHIA8=ON` |
| `hijing2mc` | HIJING | | not built: needs STAR software |

Details: [docs/CONVERTERS.md](docs/CONVERTERS.md).

### 4. Merge files

```sh
hadd all.mcDst.root part1.mcDst.root part2.mcDst.root
```

`hadd` must find the McDst library (run `source mcdst_environment.sh` first).
The numbers of events are added. If the runs differ (for example, other nuclei
or energy), you get a warning and the description of the first file is kept.

Instead of merging, you can write the file names into a list file
(`files.list` or `files.lis`, one name per line). Note that `run()` then
describes only the first file, including its number of events.

### 5. Analyse

```sh
./build/processMcDstStandalone test.mcDst.root histograms.root
```

or, with a ROOT macro:

```sh
cd macros
root -l -b -q 'analyseMcDst.C("../test.mcDst.root","histograms.root")'
```

The macro `macros/analyseWithBranches.C` reads a file without the McDst
library. More examples: [docs/EXAMPLES.md](docs/EXAMPLES.md).

Careful: `particle->charge()` is in units of |e|/3 (the ROOT convention).
Use `particle->electricCharge()` for units of e.

## Tests

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

With the Makefile: `make test`. The tests use small hand-written samples from
`tests/data`. The automatic tests on GitHub are in `.github/workflows/ci.yml`.

No event generator is needed to build or to test McDst.

## Troubleshooting

| Problem | What to do |
|---|---|
| `hadd` prints `object of class TNamed read too many bytes` | You use an old McDst library. Rebuild McDst, then merge the **original** files again. A file merged with the old library has a spoiled run header (its events are fine). |
| `hadd` prints `Merging DIFFERENT runs!` | The files were made with different settings. Check that you really want to mix them. |
| `hadd` cannot merge `McRun` or does not know the class | Run `source mcdst_environment.sh` in this terminal. |
| `cannot find the particle table` | Set the variable: `export MCDST=/path/to/McDst`, or use `--table FILE`. |
| macOS: `Library not loaded` or `libMcDst` not found | Run `source mcdst_environment.sh` (it sets `DYLD_LIBRARY_PATH`). macOS removes `DYLD_*` variables when a system program such as `/bin/bash` starts, so set them inside your scripts. |
| ROOT cannot find `McRun.h` or other headers | `export ROOT_INCLUDE_PATH=$MCDST/include` |
| `this file was written by UrQMD ...` | Use `urqmd2mc` for UrQMD 3.x and `urqmd40_2mc` for UrQMD 4.x. |
| Warning about unknown particle codes, PDG = 0 | The code is not in the table. The warning lists `ityp` and charge. Add a line to the table in `input/` or report it. |
| `pdgMass()` returns -999 | ROOT does not know this PDG code. Check with `isKnownToRoot()`. `electricCharge()` still works. |
| CMake does not find ROOT | `source /path/to/root/bin/thisroot.sh` |

## Contact

For any questions or with any suggestions please contact the package
maintainer. If you have errors during the compilation, either try to fix them
yourself or contact the McDst maintainer.

## Licence

GNU General Public License, version 3. See [LICENSE](LICENSE). Some files have
their own licence note at the top (MIT).
