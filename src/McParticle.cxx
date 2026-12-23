//
// The class describes particle properties such as momentum, PDG code, etc...
//

// C++ headers
#include <iostream>

// McDst headers
#include "McParticle.h"

namespace {
  //_________________
  // True if a and b agree within a relative tolerance of 1e-4.
  // Values below 1e-16 are treated as zero (no division by zero)
  bool isClose(float a, float b) {
    if ( TMath::Abs(a) < 1e-16 ) return TMath::Abs(b) < 1e-16;
    return TMath::Abs((a - b) / a) < 0.0001;
  }
}

//_________________
McParticle::McParticle() : TObject(),
			   fIndex(0), fPdg(0), fStatus(0), fParent(0), fParentDecay(0),
			   fMate(0), fDecay(0), fChild{}, fPx(0), fPy(0), fPz(0),
			   fX(0), fY(0), fZ(0), fT(0), fE(0) { // Default constructor
			     /* empty */
							  }

//_________________
McParticle::McParticle( const Int_t& index, const Int_t& pdg,
			const Int_t& status,
			const Int_t& parent, const Int_t& parentDecay,
			const Int_t& mate, const Int_t& decay,
			Int_t child[2],
			const Double_t& px, const Double_t& py,
			const Double_t& pz, const Double_t& e,
			const Double_t& x, const Double_t& y,
			const Double_t& z, const Double_t& t) : McParticle() {
  // Standard constructor. The setters take care of the limited ranges
  setIndex(index);
  setPdg(pdg);
  setStatus(status);
  setParent(parent);
  setParentDecay(parentDecay);
  setMate(mate);
  setDecay(decay);
  setChild(child);
  setMomentum(px, py, pz, e);
  setPosition(x, y, z, t);
}

//_________________
McParticle::McParticle( const Int_t& index, const Int_t& pdg,
                        const Int_t& status,
			const Int_t& parent, const Int_t& parentDecay,
			const Int_t& mate, const Int_t& decay,
                        Int_t child[2],
			const TLorentzVector& mom,
                        const TLorentzVector& pos) : McParticle() {
  // Standard constructor with four-vectors
  setIndex(index);
  setPdg(pdg);
  setStatus(status);
  setParent(parent);
  setParentDecay(parentDecay);
  setMate(mate);
  setDecay(decay);
  setChild(child);
  setMomentum(mom);
  setPosition(pos);
}

//_________________
McParticle::McParticle(const McParticle& right) : McParticle() {
  // Copy constructor
  *this = right;
}

//_________________
const McParticle& McParticle::operator=(const McParticle& right) {
  // Assignment operator. Only the McParticle data members are copied
  if( this != &right ) {
    fIndex = right.fIndex;
    fPdg = right.fPdg;
    fStatus = right.fStatus;
    fParent = right.fParent;
    fParentDecay = right.fParentDecay;
    fMate = right.fMate;
    fDecay = right.fDecay;
    fChild[0] = right.fChild[0];
    fChild[1] = right.fChild[1];
    fPx = right.fPx;
    fPy = right.fPy;
    fPz = right.fPz;
    fE  = right.fE;
    fX  = right.fX;
    fY  = right.fY;
    fZ  = right.fZ;
    fT  = right.fT;
  }
  return (*this);
}

//_________________
McParticle::McParticle(const TParticle &right) : McParticle() {
  // Copy constructor from the TParticle
  *this = right;
}

//_________________
const McParticle& McParticle::operator=(const TParticle &right) {
  // Assignment operator from the TParticle. TParticle has no index, decay
  // or collision partner information, therefore these are set to 0
  setIndex(0);
  setPdg(right.GetPdgCode());
  setStatus(right.GetStatusCode());
  setParent(right.GetFirstMother());
  setParentDecay(0);
  setMate(0);
  setDecay(0);
  setFirstChild(right.GetFirstDaughter());
  setLastChild(right.GetLastDaughter());
  setMomentum(right.Px(), right.Py(), right.Pz(), right.Energy());
  setPosition(right.Vx(), right.Vy(), right.Vz(), right.T());

  return (*this);
}

//_________________
McParticle::~McParticle() { // Destructor
  /* empty */
}

//_________________
Bool_t McParticle::operator==(const McParticle& right) const {
  // Two particles are equal if the integer members are identical and the
  // momentum, energy and position agree within the tolerance
  return fIndex       == right.fIndex &&
         fPdg         == right.fPdg &&
         fStatus      == right.fStatus &&
         fParent      == right.fParent &&
         fParentDecay == right.fParentDecay &&
         fMate        == right.fMate &&
         fDecay       == right.fDecay &&
         fChild[0]    == right.fChild[0] &&
         fChild[1]    == right.fChild[1] &&
         isClose(fPx, right.fPx) && isClose(fPy, right.fPy) &&
         isClose(fPz, right.fPz) && isClose(fE, right.fE) &&
         isClose(fX, right.fX) && isClose(fY, right.fY) &&
         isClose(fZ, right.fZ) && isClose(fT, right.fT);
}

//_________________
void McParticle::print() const {
  // Print the data members to the standard output
  std::cout << "------------------------------------------------" << std::endl
	    << "-I-                 Particle                 -I-" << std::endl
	    << "Index                       : " << fIndex << std::endl
	    << "PDG code                    : " << fPdg << std::endl
	    << "Status code                 : " << status() << std::endl
	    << "Parent index                : " << fParent << std::endl
	    << "Parent decay index          : " << fParentDecay << std::endl
	    << "Tag of last interaction     : " << fMate << std::endl
	    << "Decay index                 : " << fDecay << std::endl
	    << "First child index           : " << fChild[0] << std::endl
	    << "Last child index            : " << fChild[1] << std::endl
	    << "Momentum (px, py, pz) (GeV) : (" << fPx << ", " << fPy << ", " << fPz << ")" << std::endl
	    << "Energy (GeV)                : " << fE << std::endl
	    << "Position (x, y, z) (fm)     : (" << fX << ", " << fY << ", " << fZ << ")" << std::endl
	    << "Creation time (fm)          : " << fT << std::endl
	    << "------------------------------------------------" << std::endl;
}

//_________________
void McParticle::Print( Option_t* /*option*/ ) const {
  // ROOT calls the method with the capital letter; do the same as print()
  print();
}
