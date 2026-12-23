/**
 * \brief A simple example of reading TTree (McDst)
 *
 * A simple example that loads file, TTree (mcDst)
 * sets up branches to read, and prints few quantities. The McDst library
 * is not needed for this way of reading.
 *
 *   root -l -b -q 'analyseWithBranches.C("input.mcDst.root")'
 */

// ROOT headers
#include "TTree.h"
#include "TFile.h"

// C++ headers
#include <algorithm>
#include <iostream>
#include <vector>

//_________________
void analyseWithBranches( const char* file = "../test.mcDst.root" ) {

  // Set input file
  TFile *f = new TFile( file );
  if ( !f || f->IsZombie() ) { std::cout << "no file found" << std::endl; return; }
  // Set TTree
  TTree *T = (TTree*)f->Get("McDst");
  if ( !T ) { std::cout << "no McDst tree found" << std::endl; return; }

  // Turn on/off branches
  T->SetBranchStatus("*", 0);
  T->SetBranchStatus("Event", 1);
  T->SetBranchStatus("Event.fB", 1);
  T->SetBranchStatus("Particle", 1);
  T->SetBranchStatus("Particle.fPdg", 1);
  T->SetBranchStatus("Particle.fPz", 1);

  // Retrieve number of events
  Long64_t nentries = T->GetEntriesFast();
  std::cout << "entries: " << nentries << std::endl;
  if ( nentries < 1 ) { std::cout << "the tree is empty" << std::endl; return; }

  // The arrays must be large enough for the event with most particles.
  // At least 65536 elements are reserved, in case the maximum is not known
  const int maxParticles =
    std::max( 65536, (int)T->GetMaximum("Particle_") );

  Int_t           Event_;
  Float_t         Event_fB[1];

  Int_t           Particle_;
  std::vector<Int_t>   Particle_fPdg( maxParticles );
  std::vector<Float_t> Particle_fPz( maxParticles );

  // Read the members of the classes into plain variables and arrays
  T->SetMakeClass(1);

  // Set up branches to read
  T->SetBranchAddress("Event", &Event_ );
  T->SetBranchAddress("Event.fB", Event_fB );

  T->SetBranchAddress("Particle", &Particle_ );
  T->SetBranchAddress("Particle.fPdg", Particle_fPdg.data() );
  T->SetBranchAddress("Particle.fPz", Particle_fPz.data() );

  Long64_t ientry = 0;

  std::cout << "getting entry " << ientry << std::endl;

  // Load values for the current event
  Long64_t nbytes = T->GetEntry( ientry );

  std::cout << "entry received: " << nbytes << " bytes" << std::endl;
  std::cout << "Impact parameter: " << Event_fB[0] << std::endl;
  std::cout << "num tracks: " << Particle_ << std::endl;

  // Print the first two particles, if the event has them
  for ( int i = 0; i < std::min( Particle_, 2 ); ++i ) {
    std::cout << "Particle " << i << ": "
	      << "\tpdg: " << Particle_fPdg[i] << ", "
	      << "pz: " << Particle_fPz[i]
	      << std::endl;
  }
}
