/**
 * \file McDstWriter.h
 * \brief Writes GenEvent/GenRun into a mcDst.root file (the only header that
 *        needs ROOT), and the event loop shared by all converters
 */

#ifndef McConv_McDstWriter_h
#define McConv_McDstWriter_h

// C++ headers
#include <algorithm>
#include <cstdio>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

// ROOT headers
#include "TClonesArray.h"
#include "TFile.h"
#include "TTree.h"

// McDst headers
#include "McArrays.h"
#include "McEvent.h"
#include "McParticle.h"
#include "McRun.h"

#include "ConverterOptions.h"
#include "GeneratorEvent.h"

namespace mcconv {

//_________________
/// Output file with the tree "McDst" and the object "run".
/// If finish() is not called (an error occurred), the file is removed, so that
/// no incomplete file looks like a good one
class McDstWriter {
 public:
  McDstWriter(const std::string& fileName, const std::string& treeTitle)
    : fName(fileName) {
    fFile.reset(TFile::Open(fileName.c_str(), "RECREATE"));
    if (!fFile || fFile->IsZombie()) {
      throw std::runtime_error("cannot create the output file " + fileName);
    }
    // Compression takes most of the time of a converter. Level 5 is about three
    // times faster than the highest level 9, and files are only 0.3-1% larger
    fFile->SetCompressionLevel(5);

    // Do not store the TObject part of each event and particle: it is not used
    // and takes space. Readers must do the same. (Never do this for McRun,
    // see src/McRun.cxx.)
    McEvent::Class()->IgnoreTObjectStreamer();
    McParticle::Class()->IgnoreTObjectStreamer();

    const int bufferSize = 65536;
    const int splitLevel = 99;
    fTree = new TTree("McDst", treeTitle.c_str(), splitLevel);  // owned by the file
    fTree->SetAutoSave(1000000);
    for (int i = 0; i < McArrays::NAllMcArrays; ++i) {
      fArrays[i] = new TClonesArray(McArrays::mcArrayTypes[i], McArrays::mcArraySizes[i]);
      fTree->Branch(McArrays::mcArrayNames[i], &fArrays[i], bufferSize, splitLevel);
    }
  }

  ~McDstWriter() {
    const bool incomplete = !fFinished;
    if (fFile && fFile->IsOpen()) fFile->Close();
    fFile.reset();
    if (incomplete) std::remove(fName.c_str());
    for (TClonesArray* array : fArrays) delete array;
  }

  McDstWriter(const McDstWriter&) = delete;
  McDstWriter& operator=(const McDstWriter&) = delete;

  /// Add one entry (one time step of an event) to the tree
  void fill(const GenEvent& event) {
    fillEvent(event);
    fillParticles(event);
    if (fTree->Fill() < 0) throw std::runtime_error("error while writing " + fName);
  }

  /// Write the run description and the tree and close the file.
  /// \param nEvents number of events processed, INCLUDING the skipped elastic
  /// ones: it is needed to normalise to the cross section
  void finish(const GenRun& run, long nEvents) {
    const long maxEvents = std::numeric_limits<int>::max();
    McRun mcRun(run.generator.c_str(), run.comment.c_str(),
                run.aProj, run.zProj, run.pProj, run.aTarg, run.zTarg, run.pTarg,
                run.bMin, run.bMax, run.bWeight, 0, 0, run.sigma,
                static_cast<int>(std::min(nEvents, maxEvents)));
    fFile->cd();
    const bool runWritten = mcRun.Write() > 0;
    fFile->Write();
    if (!runWritten || fFile->TestBit(TFile::kWriteError)) {
      throw std::runtime_error("error while writing " + fName + " (disk full?)");
    }
    fFile->Close();
    fFinished = true;
  }

 private:
  //_________________
  void fillEvent(const GenEvent& event) {
    // McEvent contains a TString. Creating a new object in the same memory
    // (placement new) would lose the old string, so the same object is used
    // again and all its values are set
    TClonesArray& array = *fArrays[McArrays::Event];
    array.Clear();
    McEvent* mcEvent = static_cast<McEvent*>(array.ConstructedAt(0));
    mcEvent->setEventNr(event.number);
    mcEvent->setB(event.b);
    mcEvent->setPhi(event.phi);
    mcEvent->setNes(event.nSteps);
    mcEvent->setStepNr(event.step);
    mcEvent->setStepT(event.stepTime);
    mcEvent->setComment(event.comment.c_str());
    mcEvent->setNpart(event.npart);
    mcEvent->setNcoll(event.ncoll);
  }

  //_________________
  void fillParticles(const GenEvent& event) {
    const std::size_t maxIndex = std::numeric_limits<unsigned short>::max();
    if (event.particles.size() > maxIndex && !fWarnedSize) {
      std::cerr << "Warning: event " << event.number << " has more than " << maxIndex
                << " particles: particle indices are limited to " << maxIndex << "\n";
      fWarnedSize = true;
    }
    TClonesArray& array = *fArrays[McArrays::Particle];
    array.Clear();
    int children[2] = {-1, -1};
    // The running index i is used: TClonesArray::GetEntries() would scan the
    // whole array for every particle and make the converter very slow
    const int n = static_cast<int>(event.particles.size());
    for (int i = 0; i < n; ++i) {
      const GenParticle& p = event.particles[static_cast<std::size_t>(i)];
      // parent decay, decay and children are not known (-1)
      new (array[i]) McParticle(i, p.pdg, p.status, p.parent, -1, p.mate, -1, children,
                                p.px, p.py, p.pz, p.e, p.x, p.y, p.z, p.t);
    }
  }

  std::string fName;
  std::unique_ptr<TFile> fFile;
  TTree* fTree = nullptr;
  TClonesArray* fArrays[McArrays::NAllMcArrays] = {};
  bool fFinished = false;
  bool fWarnedSize = false;
};

//_________________
/// Read all events and write them to the output file.
/// NEVENTS counts events of the generator (not time steps)
inline void convertEvents(EventReader& reader, const ConverterOptions& options,
                          const std::string& treeTitle) {
  McDstWriter writer(options.output, treeTitle);
  GenEvent event;
  long nEvents = 0, nSkipped = 0, nBlocks = 0;
  while ((options.maxEvents < 0 || nEvents < options.maxEvents) && reader.next(event)) {
    const bool keep = event.interacted || options.keepElastic;
    if (keep) {
      writer.fill(event);
      ++nBlocks;
    }
    if (reader.eventFinished()) {
      ++nEvents;
      if (!keep) ++nSkipped;
      if (nEvents % 100 == 0) std::cout << "events: " << nEvents << std::endl;
    }
  }
  writer.finish(reader.run(), nEvents);
  std::cout << "Events read: " << nEvents << ", skipped (no interaction): " << nSkipped
            << ", written entries: " << nBlocks << "\nOutput: " << options.output << std::endl;
}

}  // namespace mcconv

#endif  // McConv_McDstWriter_h
