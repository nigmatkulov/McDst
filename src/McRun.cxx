//
// The class describes collision parameters
//

// C++ headers
#include <iostream>

// ROOT headers
#include "TBuffer.h"
#include "TCollection.h"
#include "TMath.h"

// McDst headers
#include "McRun.h"

Double_t McRun::mProtMass = 0.938272029;
Double_t McRun::mNeutMass = 0.939565360;
Double_t McRun::mPionMass = 0.13957018;

//_________________
McRun::McRun() : TNamed("run", "Run Header" ),
		 fGenerator( "" ), fComment( "" ), fDecayer( "" ),
		 fAProj( 0 ), fZProj( 0 ), fPProj( 0 ),
		 fATarg( 0 ), fZTarg( 0 ), fPTarg( 0 ),
		 fBMin( 0 ), fBMax( 0 ), fBWeight( 0 ),
		 fPhiMin( 0 ), fPhiMax( 0 ), fXSection( 0 ), fNEvents( 0 ) {
  // Default constructor.
  // ROOT calls it each time when an McRun is read from a file, therefore
  // it must stay silent. To describe a new run use the other constructor.
}

//_________________
McRun::McRun(const char* generator, const char* comment, const Int_t& aProj,
	     const Int_t& zProj, const Double_t& pProj, const Int_t& aTarg,
	     const Int_t& zTarg, const Double_t& pTarg, const Double_t& bMin,
	     const Double_t& bMax, const Int_t& bWeight, const Double_t& phiMin,
	     const Double_t& phiMax, const Double_t& sigma, const Int_t& nEvents)
  : TNamed("run", "Run Header") {
  // Standard constructor
  fGenerator = generator;
  fComment = comment;
  fAProj = ( ( TMath::Abs( aProj ) >= std::numeric_limits<short>::max() ) ?
	     std::numeric_limits<short>::max() : (Short_t)aProj ) ;
  fZProj = ( ( TMath::Abs( zProj ) >= std::numeric_limits<short>::max() ) ?
	     std::numeric_limits<short>::max() : (Short_t)zProj );
  fPProj = (Float_t)pProj;
  fATarg = ( ( TMath::Abs( aTarg ) >= std::numeric_limits<short>::max() ) ?
	     std::numeric_limits<short>::max() : (Short_t)aTarg );
  fZTarg = ( ( TMath::Abs( zTarg ) >= std::numeric_limits<short>::max() ) ?
	     std::numeric_limits<short>::max() : (Short_t)zTarg );
  fPTarg = (Float_t)pTarg;
  fBMin = (Float_t)bMin;
  fBMax = (Float_t)bMax;
  fBWeight = bWeight;
  fPhiMin = (Float_t)phiMin;
  fPhiMax = (Float_t)phiMax;
  fXSection = (Float_t)sigma;
  fNEvents   = nEvents;
}

//_________________
McRun::~McRun() { // Destructor
  /* empty */
}

//----------------
void McRun::print() const {
  // Print all data members to the standard output
  std::cout << "--------------------------------------------------" << std::endl
            << "-I-                 Run Header                 -I-" << std::endl
            << "Generator                     : " << fGenerator << std::endl
            << "Comment                       : " << fComment << std::endl
            << "Decayer                       : " << fDecayer << std::endl
            << "Projectile mass               : " << fAProj << std::endl
            << "Projectile charge             : " << fZProj << std::endl
            << "Projectile momentum (AGeV/c)  : " << fPProj << std::endl
            << "Target mass                   : " << fATarg << std::endl
            << "Target charge                 : " << fZTarg << std::endl
            << "Target momentum (AGeV/c)      : " << fPTarg << std::endl
            << "Minimal impact parameter (fm) : " << fBMin << std::endl
            << "Maximal impact parameter (fm) : " << fBMax << std::endl
            << "Impact parameter weighting    : " << fBWeight << std::endl
            << "Minimal azimuthal angle (rad) : " << fPhiMin << std::endl
            << "Maximal azimuthal angle (rad) : " << fPhiMax << std::endl
            << "Cross-section (mb)            : " << fXSection << std::endl
            << "Requested number of events    : " << fNEvents << std::endl
            << "--------------------------------------------------" << std::endl;
}

//_________________
void McRun::Print( Option_t* /*option*/ ) const {
  // The same as print(). ROOT calls the method with the capital letter
  print();
}

//_________________
Double_t McRun::projectileEnergy() const {
  // Get the projectile energy
  Double_t eProj = 0.;
  if ( fAProj > 0 ) {         // nucleus
    eProj = fZProj  * TMath::Sqrt( fPProj*fPProj + mProtMass*mProtMass ) +
      (fAProj - fZProj) * TMath::Sqrt( fPProj*fPProj + mNeutMass*mNeutMass );
  }
  else if ( fAProj ==  0 ) {  // photon
    eProj = fPProj;
  }
  else if ( fAProj == -1 ) { // pion
    eProj = TMath::Sqrt( fPProj*fPProj + mPionMass*mPionMass );
  }
  else {
    std::cout << "Warning:: McRun: Projectile mass " << fAProj
	      << " not valid! " << std::endl;
  }
  return eProj;
}

//_________________
Double_t McRun::targetEnergy() const {
  // Get the target energy
  Double_t eTarg = 0.;
  if ( fATarg > 0 ) {          // nucleus
    eTarg = fZTarg  * TMath::Sqrt( fPTarg*fPTarg + mProtMass*mProtMass ) +
      (fATarg - fZTarg) * TMath::Sqrt( fPTarg*fPTarg + mNeutMass*mNeutMass );
  }
  else if ( fATarg ==  0 ) {   // photon
    eTarg = fPTarg;
  }
  else if ( fATarg == -1 ) {   // pion
    eTarg = TMath::Sqrt( fPTarg*fPTarg + mPionMass*mPionMass );
  }
  else {
    std::cout << "Warning:: McRun: Target mass " << fATarg
	      << " not valid! " << std::endl;
  }
  return eTarg;
}

//_________________
Double_t McRun::nnSqrtS() const {
  // Get the cm energy
  Double_t eSum = ( TMath::Sqrt( fPTarg*fPTarg + mProtMass*mProtMass ) +
		                TMath::Sqrt( fPProj*fPProj + mNeutMass*mNeutMass ) );
  Double_t pSum = Double_t(fPProj + fPTarg);
  Double_t ecm = TMath::Sqrt( eSum*eSum - pSum*pSum );
  return ecm;
}

//_________________
Double_t McRun::sqrtS() const {
  // Get the cm energy
  Double_t eSum = projectileEnergy() + targetEnergy();
  Double_t pSum = Double_t(fAProj) * fPProj + Double_t(fATarg) * fPTarg;
  Double_t ecm = TMath::Sqrt( eSum*eSum - pSum*pSum );
  return ecm;
}

//_________________
Double_t McRun::betaCM() const {
  // Get cm velocity
  Double_t eSum = projectileEnergy() + targetEnergy();
  Double_t pSum = Double_t(fAProj) * fPProj + Double_t(fATarg) * fPTarg;
  return pSum / eSum;
}

//_________________
Double_t McRun::gammaCM() const {
  // Get cm gamma factor
  return 1. / TMath::Sqrt( 1. - betaCM()*betaCM() );
}

//_________________
TString McRun::differences(const McRun& other) const {
  // Numbers are stored with the float precision. Calculations on different
  // computers may differ in the last digits, so compare them approximately
  auto differ = [](Double_t a, Double_t b) {
    return TMath::Abs(a - b) > 1e-4 * TMath::Max(1., TMath::Abs(a));
  };

  TString list;
  auto add = [&list](const char* name) {
    if ( !list.IsNull() ) list += ", ";
    list += name;
  };

  if ( fGenerator != other.fGenerator )            add("generator");
  if ( fDecayer != other.fDecayer )                add("decayer");
  if ( fAProj != other.fAProj || fZProj != other.fZProj ) add("projectile");
  if ( fATarg != other.fATarg || fZTarg != other.fZTarg ) add("target");
  if ( differ(fPProj, other.fPProj) )              add("projectile momentum");
  if ( differ(fPTarg, other.fPTarg) )              add("target momentum");
  if ( differ(fBMin, other.fBMin) || differ(fBMax, other.fBMax) )
    add("impact parameter range");
  if ( fBWeight != other.fBWeight )                add("impact parameter weighting");
  if ( differ(fPhiMin, other.fPhiMin) || differ(fPhiMax, other.fPhiMax) )
    add("azimuthal angle range");
  if ( differ(fXSection, other.fXSection) )        add("cross section");
  return list;
}

//_________________
Long64_t McRun::Merge(TCollection* runs) {
  // hadd reads "run" from the first file and calls this method with a list
  // of "run" objects from all other files
  if ( !runs ) return fNEvents;

  Long64_t nEvents = fNEvents;
  TIter next(runs);
  while ( TObject* object = next() ) {
    McRun* other = dynamic_cast<McRun*>(object);
    if ( !other ) {
      Error("Merge", "Cannot merge an object of class %s", object->ClassName());
      return -1;
    }
    if ( other == this ) continue;

    nEvents += other->fNEvents;

    // Files are merged also when the runs are different: it is up to the user
    // to decide if it makes sense. The description of the first run is kept.
    TString list = differences(*other);
    if ( !list.IsNull() ) {
      Warning("Merge", "Merging DIFFERENT runs! Not the same: %s. "
              "Parameters of the first run are kept.", list.Data());
    }
  }

  // fNEvents has 32 bits
  const Long64_t maxEvents = std::numeric_limits<UInt_t>::max();
  if ( nEvents > maxEvents ) {
    Warning("Merge", "Number of events is too large to be stored");
    nEvents = maxEvents;
  }
  fNEvents = (UInt_t)nEvents;
  return nEvents;
}

//_________________
void McRun::Streamer(TBuffer &buffer) {
  // Read or write McRun. ROOT normally generates this method automatically,
  // but here it is written by hand, for the following reason.
  //
  // A TNamed consists of a TObject part, a name, and a title. Converters used
  // to call McRun::Class()->IgnoreTObjectStreamer(), which removes the TObject
  // part from the file. This is not recorded in the file, so any program that
  // did not make the same call (hadd!) read all data members from wrong
  // positions. It printed "read too many bytes" and spoiled the run header.
  //
  // This method always writes the same bytes as the old converters did
  // (without the TObject part), therefore old and new files are identical.
  // When reading, it checks if the TObject part is present.
  //
  // If you add a data member: write it after the existing ones, increase the
  // version in ClassDef(McRun, N), and read it only if version >= N.

  UInt_t start = 0, count = 0;             // position and size of McRun
  UInt_t namedStart = 0, namedCount = 0;   // position and size of TNamed

  if ( buffer.IsReading() ) {
    buffer.ReadVersion(&start, &count, McRun::IsA());

    // --- TNamed part ---
    buffer.ReadVersion(&namedStart, &namedCount, TNamed::Class());
    // The TObject part starts with its version number (2 bytes: 0 and 1).
    // Without the TObject part, the first byte is the length of the name
    // "run", that is 3
    const Int_t position = buffer.Length();
    Version_t firstBytes = 0;
    buffer >> firstBytes;
    buffer.SetBufferOffset(position);      // step back
    if ( firstBytes == 1 ) {
      TObject::Streamer(buffer);
    }
    fName.Streamer(buffer);
    fTitle.Streamer(buffer);
    buffer.CheckByteCount(namedStart, namedCount, TNamed::Class());

    // --- McRun part ---
    fGenerator.Streamer(buffer);
    fComment.Streamer(buffer);
    fDecayer.Streamer(buffer);
    buffer >> fAProj >> fZProj >> fPProj;
    buffer >> fATarg >> fZTarg >> fPTarg;
    buffer >> fBMin >> fBMax >> fBWeight;
    buffer >> fPhiMin >> fPhiMax >> fXSection >> fNEvents;
    buffer.CheckByteCount(start, count, McRun::IsA());
  }
  else {
    start = buffer.WriteVersion(McRun::IsA(), kTRUE);

    // --- TNamed part, without TObject ---
    namedStart = buffer.WriteVersion(TNamed::Class(), kTRUE);
    fName.Streamer(buffer);
    fTitle.Streamer(buffer);
    buffer.SetByteCount(namedStart, kTRUE);

    // --- McRun part ---
    fGenerator.Streamer(buffer);
    fComment.Streamer(buffer);
    fDecayer.Streamer(buffer);
    buffer << fAProj << fZProj << fPProj;
    buffer << fATarg << fZTarg << fPTarg;
    buffer << fBMin << fBMax << fBWeight;
    buffer << fPhiMin << fPhiMax << fXSection << fNEvents;
    buffer.SetByteCount(start, kTRUE);
  }
}
