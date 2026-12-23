/**
 * \class McDst
 * \brief Monte Carlo DST format holder
 *
 * The class McDst holds the Monte Carlo data structure and access
 * methods to the branches.
 *
 * The pointer to the arrays is static: there is only one "current event" in a
 * program. With two McDstReader objects, the one that called loadEntry() (or
 * Init()) last is the one that McDst shows.
 */

#ifndef McDst_h
#define McDst_h

// ROOT headers
#include "TClonesArray.h"

// McDst headers
#include "McArrays.h"

// Forward declarations
class McEvent;
class McParticle;

//________________
class McDst {

 public:
  /// Default constructor
  McDst()  { /* empty */ }
  /// Destructor
  virtual ~McDst();

  /// Set pointers to the TClonesArrays
  static void set(TClonesArray** array);
  /// Reset pointers to the TClonesArrays to 0
  static void unset();
  /// Return pointer to the i-th TClonesArray (nullptr if arrays are not set)
  static TClonesArray* mcArray(Int_t type)
  { return mcArrays ? mcArrays[type] : nullptr; }
  /// Return pointer to the McEvent information (nullptr if not available)
  static McEvent* event() {
    TClonesArray* events = mcArray(McArrays::Event);
    return events ? (McEvent*)events->UncheckedAt(0) : nullptr; }
  /// Return pointer to the i-th particle (nullptr if arrays are not set).
  /// The index is not checked: use 0 <= i < numberOfParticles()
  static McParticle* particle(Int_t i) {
    TClonesArray* particles = mcArray(McArrays::Particle);
    return particles ? (McParticle*)particles->UncheckedAt(i) : nullptr; }
  /// Return number of particles in the current event
  static UInt_t numberOfParticles() {
    TClonesArray* particles = mcArray(McArrays::Particle);
    return particles ? particles->GetEntriesFast() : 0; }

  /// Print information
  static void print();
  /// Print event information
  static void printEventInfo();
  /// Print particle information
  static void printParticles();

 private:
  /// Array of TClonesArrays
  static TClonesArray** mcArrays;

  ClassDef(McDst, 0)
};

#endif // #define McDst_h
