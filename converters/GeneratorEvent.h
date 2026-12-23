/**
 * \file GeneratorEvent.h
 * \brief Plain structures shared by all converters (no ROOT needed)
 *
 * Every converter has two halves:
 *  1. a "reader" understands the text output of one event generator and fills
 *     the structures below;
 *  2. McDstWriter copies these structures into a ROOT (mcDst.root) file.
 */

#ifndef McConv_GeneratorEvent_h
#define McConv_GeneratorEvent_h

// C++ headers
#include <string>
#include <vector>

namespace mcconv {

/// One particle
struct GenParticle {
  int pdg = 0;       ///< PDG code (0: unknown particle)
  int status = 0;    ///< Generator-specific status
  int mate = -1;     ///< Tag of the last interaction, not a particle index (-1: none)
  int parent = -1;   ///< Index of the parent particle (-1: unknown)
  double px = 0, py = 0, pz = 0, e = 0;  ///< Momentum and energy (GeV)
  double x = 0, y = 0, z = 0, t = 0;     ///< Position and time (fm, fm/c)
};

/// One output block of an event. A generator may write one event several times
/// (at different times); each time is a separate GenEvent with its own "step"
struct GenEvent {
  int number = 0;         ///< Event number
  double b = 0;           ///< Impact parameter (fm)
  double phi = 0;         ///< Reaction plane angle
  int npart = -1;         ///< Number of participants (-1: not known)
  int ncoll = -1;         ///< Number of binary collisions (-1: not known)
  int nSteps = 1;         ///< Number of time steps of the event
  int step = 0;           ///< Number of this time step (0, 1, 2 ...)
  double stepTime = 0;    ///< Time of this step (fm/c)
  std::string comment;    ///< Generator-specific information
  bool interacted = true; ///< false: nothing happened (elastic event)
  std::vector<GenParticle> particles;
};

/// Description of the whole run (saved once per file)
struct GenRun {
  std::string generator;  ///< Name and version of the generator
  std::string comment;    ///< Options of the generator
  int aProj = 0, zProj = 0;  ///< Projectile mass number and charge
  int aTarg = 0, zTarg = 0;  ///< Target mass number and charge
  double pProj = 0, pTarg = 0;  ///< Momenta per nucleon (GeV/c)
  double bMin = 0, bMax = 0;    ///< Impact parameter range (fm)
  double sigma = 0;             ///< Cross section (mb)
  int bWeight = 0;  ///< 0: geometrical (b db) weights, 1: flat distribution
};

/// Common interface of all readers
class EventReader {
 public:
  virtual ~EventReader() = default;
  /// Read the next output block. Returns false at the end of the input.
  /// Throws std::runtime_error if the input is malformed or truncated
  virtual bool next(GenEvent& event) = 0;
  /// True if the block returned by the last next() was the last one of its event
  virtual bool eventFinished() const = 0;
  /// Run description. Complete only after the events have been read
  virtual const GenRun& run() const = 0;
};

}  // namespace mcconv

#endif  // McConv_GeneratorEvent_h
