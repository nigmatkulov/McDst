# Examples

Before you start: build McDst and run `source mcdst_environment.sh` (see the
[README](../README.md)). The file format is described in [FORMAT.md](FORMAT.md).

## 1. A minimal ROOT macro

Save it as `macros/countCharged.C` and run it from the `macros` directory:

```sh
cd macros
root -l -b -q 'countCharged.C("../test.mcDst.root")'
```

```cpp
// Tell ROOT where the headers and the library are (relative to macros/).
// CMake puts the library into ../build, make into ..
#ifndef __ACLIC__   // these lines are for the interpreter, not for the compiler
R__ADD_INCLUDE_PATH(../include)
R__ADD_LIBRARY_PATH(../build)
R__ADD_LIBRARY_PATH(..)
R__LOAD_LIBRARY(libEG)       // table of particles
R__LOAD_LIBRARY(libMcDst)
#endif

#include <iostream>
#include "McDstReader.h"
#include "McDst.h"
#include "McEvent.h"
#include "McParticle.h"

void countCharged(const char* inFile = "../test.mcDst.root") {
  McDstReader reader(inFile);   // a .root file or a .list / .lis file
  reader.Init();                // always call Init() first
  if (!reader.chain()) return;

  const Long64_t nEntries = reader.chain()->GetEntries();
  for (Long64_t iEntry = 0; iEntry < nEntries; ++iEntry) {
    if (!reader.loadEntry(iEntry)) break;   // read one entry

    McDst* dst = reader.mcDst();
    McEvent* event = dst->event();

    int nCharged = 0;
    for (UInt_t i = 0; i < dst->numberOfParticles(); ++i) {
      McParticle* particle = dst->particle(i);
      if (particle->electricCharge() != 0) ++nCharged;
    }
    std::cout << "event " << event->eventNr() << ", b = " << event->b()
              << " fm, charged particles: " << nCharged << std::endl;
  }
}
```

## 2. A standalone program with CMake

Make a new directory with two files. First, `countPions.cpp`:

```cpp
#include <iostream>
#include "McDstReader.h"
#include "McDst.h"
#include "McEvent.h"
#include "McParticle.h"

int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cout << "usage: countPions FILE.mcDst.root" << std::endl;
    return 1;
  }
  McDstReader reader(argv[1]);
  reader.Init();
  if (!reader.chain()) return 1;

  long nPions = 0;
  long nEvents = 0;
  for (Long64_t i = 0; i < reader.chain()->GetEntries(); ++i) {
    if (!reader.loadEntry(i)) break;
    McDst* dst = reader.mcDst();
    // This program assumes one entry per event (ftn13, JAM).
    // For files with time steps read section 4 first
    ++nEvents;
    for (UInt_t j = 0; j < dst->numberOfParticles(); ++j) {
      if (dst->particle(j)->pdg() == 211) ++nPions;   // 211 is pi+
    }
  }
  if (nEvents > 0) {
    std::cout << "pi+ per stored event: " << double(nPions) / nEvents << std::endl;
  }
  return 0;
}
```

Second, `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(countPions LANGUAGES CXX)

find_package(ROOT REQUIRED COMPONENTS Core RIO Tree Hist MathCore Physics EG)

# Use the same C++ standard as ROOT
if(ROOT_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD ${ROOT_CXX_STANDARD})
else()
  set(CMAKE_CXX_STANDARD 17)
endif()

# The McDst directory; the variable is set by mcdst_environment.sh
set(MCDST "$ENV{MCDST}" CACHE PATH "McDst directory")
find_library(MCDST_LIBRARY McDst
  HINTS ${MCDST}/build ${MCDST} NO_DEFAULT_PATH)
if(NOT MCDST_LIBRARY)
  message(FATAL_ERROR "libMcDst not found. Build McDst and set MCDST")
endif()

add_executable(countPions countPions.cpp)
target_include_directories(countPions PRIVATE ${MCDST}/include)
target_link_libraries(countPions PRIVATE ${MCDST_LIBRARY}
  ROOT::Core ROOT::RIO ROOT::Tree ROOT::Hist ROOT::MathCore ROOT::Physics ROOT::EG)
```

Build and run:

```sh
cmake -S . -B build
cmake --build build
./build/countPions /path/to/file.mcDst.root
```

A larger example is `macros/processMcDstStandalone.cpp`.

## 3. Reading without the McDst library

The files are normal ROOT trees. Each member of a class is a branch
(`Event.fB`, `Particle.fPdg`, ...), so you can read them without `libMcDst`.
The complete, commented example is `macros/analyseWithBranches.C`:

```sh
cd macros
root -l -b -q 'analyseWithBranches.C("../test.mcDst.root")'
```

Its main steps are:

```cpp
TFile* file = new TFile("../test.mcDst.root");
TTree* tree = (TTree*)file->Get("McDst");
tree->SetMakeClass(1);      // read members into plain variables and arrays

Int_t nParticles = 0;                       // number of particles in the entry
std::vector<Int_t> pdg(65536);              // large enough for one entry
tree->SetBranchAddress("Particle", &nParticles);
tree->SetBranchAddress("Particle.fPdg", pdg.data());
tree->GetEntry(0);
```

Here you get the raw values: the index "-1" is 65535, and there is no charge.

## 4. Time steps

With ftn14 files (and SMASH output with several times) one event has several
entries. Do not count them as different events.

```cpp
McEvent* event = reader.mcDst()->event();

std::cout << "event " << event->eventNr()
          << ", step " << event->stepNumber() << " of " << event->numberOfSteps()
          << ", time " << event->stepTime() << " fm/c" << std::endl;

// Files with time steps: keep only the last step (the final state)
const bool isLastStep = event->stepNumber() + 1 >= event->numberOfSteps();
```

Then, inside the loop over entries, use `if (!isLastStep) continue;`.

**Careful with UrQMD ftn13:** there is normally one entry per event, but
`numberOfSteps()` comes from the settings of UrQMD (total time divided by the
output step) and can be larger than 1. Do not use the filter above for ftn13
files. Print the values of a few entries to see what your file contains.

## 5. Selecting particles

```cpp
for (UInt_t i = 0; i < dst->numberOfParticles(); ++i) {
  McParticle* particle = dst->particle(i);

  // electricCharge() is in units of e. Note: charge() is in units of |e|/3!
  if (particle->electricCharge() == 0) continue;   // keep charged particles

  if (particle->pt() < 0.2) continue;                 // GeV/c
  if (std::abs(particle->eta()) > 1.0) continue;      // pseudorapidity

  // Some codes are unknown to ROOT: pdgMass() would be -999
  if (!particle->isKnownToRoot()) continue;

  // ... fill your histograms here
}
```

The class `McDstCut` (`McDstCut.h`) bundles cuts on eta, pT and excluded PDG
codes: `setEta()`, `setPt()`, `excludePdg()`, `isGoodParticle(momentum, pdg)`.

## 6. Merging files and normalisation

```sh
hadd -f all.mcDst.root job_*.mcDst.root
```

`hadd` adds the numbers of events in the run header. If you see
`Merging DIFFERENT runs!`, the files were made with different settings.

`run()->nEvents()` is the number of events processed by the converter,
including the events without interaction that were not stored:

```cpp
McRun* run = reader.run();    // needs #include "McRun.h"
if (run) {
  run->print();
  std::cout << "events processed: " << run->nEvents() << std::endl;
}
```

With a list file (`files.list`), `run()` describes only the **first** file. Use
`hadd` first if you need the total number of events.

## Quick check of a converted file

`macros/mcdstqa.C` fills a few basic histograms (impact parameter, multiplicity,
net charge, pT, eta, positions). Run it after each conversion:

```sh
cd macros
root -l -b -q 'mcdstqa.C("../test.mcDst.root", "qa.root")'
```

The net charge must have one narrow peak at Z(projectile) + Z(target).
