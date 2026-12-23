/*
  Copyright (c) 2020 Eugenia Khyzhniak <eugenia.sh.el@gmail.com>, Nikita (arei) Ermakov <coffe92@gmail.com>
  SPDX-License-Identifier: MIT
*/

/**
 * \brief Quality assurance (QA): a quick look at the content of a McDst file
 *
 * The macro fills a few basic histograms. Look at them after each conversion:
 * wrong units, a wrong reference frame, or unknown particles are easy to see.
 * It is also an example of selecting particles with the class McDstCut.
 *
 * The first version of this macro used a class McDstQA, which is lost. This
 * version needs only the classes of this repository.
 *
 * Run it from the macros directory (ROOT 6):
 *   root -l -b -q 'mcdstqa.C("input.mcDst.root", "qa.root")'
 */

// C++ headers
#include <iostream>

// ROOT headers
#include "TFile.h"
#include "TH1.h"
#include "TH2.h"

// The library and the headers are found relative to the macros directory:
// run ROOT from there. CMake puts the library in ../build, make in ..
#ifndef __ACLIC__   // these lines are for the interpreter, not for the compiler
R__ADD_INCLUDE_PATH(../include)
R__ADD_LIBRARY_PATH(../build)
R__ADD_LIBRARY_PATH(..)
R__LOAD_LIBRARY(libEG)
R__LOAD_LIBRARY(libMcDst)
#endif

// McDst headers
#include "../include/McDst.h"
#include "../include/McDstCut.h"
#include "../include/McDstReader.h"
#include "../include/McEvent.h"
#include "../include/McParticle.h"
#include "../include/McRun.h"

//_________________
void mcdstqa(const char *inputName = "../test.mcDst.root",
             const char *outputName = "qa_mcdst.root") {

  McDstReader reader(inputName);
  reader.Init();
  if ( !reader.tree() ) return;   // the reader has already printed the reason
  if ( reader.run() ) reader.run()->print();

  // Selection of particles. Particles at rest in the transverse plane
  // (pT = 0, for example spectators) have an infinite pseudorapidity, so
  // they are removed too
  McDstCut cut;
  cut.setPtLow(1e-6);
  // Other examples:
  //   cut.setEta(-1., 1.);     // only |eta| < 1
  //   cut.excludePdg(-211);    // no negative pions

  // Histograms belong to the output file and are deleted with it
  TFile output(outputName, "RECREATE");
  TH1D *hImpact = new TH1D("hImpact", "Impact parameter;b (fm);Events", 100, 0., 20.);
  TH1D *hMultiplicity = new TH1D("hMultiplicity", "All particles;Number of particles;Events", 200, 0., 4000.);
  TH1D *hNetCharge = new TH1D("hNetCharge", "Net charge of the event;Charge (e);Events", 401, -200.5, 200.5);
  TH1D *hEta = new TH1D("hEta", "Pseudorapidity;#eta;Particles", 100, -10., 10.);
  TH1D *hPt = new TH1D("hPt", "Transverse momentum;p_{T} (GeV/c);Particles", 100, 0., 5.);
  TH2D *hXY = new TH2D("hXY", "Position;x (fm);y (fm)", 100, -50., 50., 100, -50., 50.);
  TH1D *hTime = new TH1D("hTime", "Time;t (fm/c);Particles", 100, 0., 200.);

  Long64_t nUnknown = 0;   // particles that the converter did not recognize
  const Long64_t nEntries = reader.chain()->GetEntries();
  for ( Long64_t iEntry = 0; iEntry < nEntries; iEntry++ ) {
    if ( !reader.loadEntry(iEntry) ) break;

    hImpact->Fill( McDst::event()->b() );
    const Int_t nParticles = McDst::numberOfParticles();
    hMultiplicity->Fill( nParticles );

    Int_t netCharge = 0;
    for ( Int_t i = 0; i < nParticles; i++ ) {
      const McParticle *particle = McDst::particle(i);
      netCharge += particle->electricCharge();
      if ( particle->pdg() == 0 ) nUnknown++;

      if ( !cut.isGoodParticle(particle->momentum(), particle->pdg()) ) continue;
      hEta->Fill( particle->eta() );
      hPt->Fill( particle->pt() );
      hXY->Fill( particle->x(), particle->y() );
      hTime->Fill( particle->t() );
    }
    // Charge is conserved: expect one narrow peak at Z(projectile) + Z(target)
    hNetCharge->Fill( netCharge );
  }

  output.Write();
  std::cout << "Entries: " << nEntries << ", mean net charge: " << hNetCharge->GetMean()
            << ", particles with unknown PDG code: " << nUnknown << "\n"
            << "Histograms are in " << outputName << std::endl;
}
