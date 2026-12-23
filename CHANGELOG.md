# Changelog

## 1.1.0 (unreleased)

The file format did not change. Old files stay readable.

### Added

- Converters: `urqmd40_2mc` (UrQMD 4.0), `smash2mc` (SMASH), `jam2mc` (JAM2).
- Common command line for the converters:
  `INPUT [NEVENTS] [-o OUTPUT] [--config FILE] [--keep-elastic]`.
  The old call `urqmd2mc file.f14 1000` still works.
- Converters read `.gz` files.
- `McParticle::electricCharge()` (units of e), `isKnownToRoot()`,
  `hasParent()`, `hasChildren()`, `kNoIndex`.
- `McRun::Merge()`: `hadd` adds the numbers of events and warns if the runs
  differ.
- Tests (`ctest`), automatic tests on Ubuntu, Fedora and macOS, documentation.

### Fixed

- `hadd` of McDst files printed `read too many bytes` and wrote a spoiled run
  header.
- Particle table of UrQMD 3.4: K0\*(1430)0 was converted to phi (333), it is now
  10311; f0(980) is now 9010221 (was 9000221); K1(1270) and K1(1400) were
  swapped; charm hadrons were converted to 0; N(2190) was added; a wrong
  anti-Omega entry was removed.
- UrQMD ftn14 files with several time steps: particles of all steps were mixed.
- `McDstReader::run()` always returned `nullptr`.
- `McDstReader::loadEntry(i)` ignored `i`.
- `macros/spectraFromMcDst.cpp` did not compile (unfinished line).
- `macros/mcdstqa.C` needed a class that is not in the repository. It is
  rewritten and now works with the classes of McDst only.
- Documentation of `McParticle::mate()`: for UrQMD it is a tag of the last
  interaction, not the index of the collision partner.

### Changed

- Converters compress with level 5 instead of 9: about three times faster
  compression, files are 0.3-1% larger.
- Events without interaction in UrQMD are now found with the collision counter
  of UrQMD, not with "number of particles = A + A". The old rule could also
  drop early time steps of ftn14 files. `--keep-elastic` stores all events.
- `McParticle::charge()` is unchanged: units of &#124;e&#124;/3.
- The SMASH program `oscar2013ext` is deprecated and no longer built.
- CMake builds all converters; `pythia8gen` only with
  `-DMCDST_WITH_PYTHIA8=ON`.

### Files made with older versions

- All old files can be read.
- Files merged with `hadd` by an older version: the events are intact, but the
  run header is spoiled and cannot be recovered from the merged file. A new
  merge of the original files gives a correct header.
- Files converted from UrQMD 3.4 keep the old codes of K0\*(1430), f0(980),
  K1(1270), K1(1400), charm hadrons, N(2190) and anti-Omega.
- Files converted from ftn14 output with several time steps contain mixed
  particles of these steps.
- Files converted from UrQMD 4.0 with the old `urqmd2mc` contain no particles,
  because the old program could not read the 4.0 header.
