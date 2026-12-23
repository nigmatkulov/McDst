/**
 * \class McUtils
 * \brief Small collection of kinematics and particle-code helpers
 *
 * All methods are static: call them as McUtils::name(...).
 * Units: energies and masses in GeV, momenta in GeV/c.
 */

#ifndef McUtils_h
#define McUtils_h

// C++ headers
#include <cmath>

// ROOT headers
#include "TLorentzVector.h"

//_________________
class McUtils {
 public:

  /// Nucleon mass (GeV/c^2). The proton mass is used
  static const double M_NUCLEON;

  //
  // Particle codes
  //

  /**
   * Electric charge (in units of the elementary charge e) computed from the
   * digits of a PDG Monte Carlo code. No table is used, therefore it works
   * also for particles that ROOT (TDatabasePDG) does not know.
   * It needs no ROOT dictionary or library.
   *
   *  - nuclei (10LZZZAAAI): Z
   *  - charged leptons (11, 13, 15, 17): -1, neutrinos: 0
   *  - W+ (24): +1, other codes below 100 (gauge bosons, ...): 0
   *  - quarks (1-6) and diquarks have a fractional charge, which cannot be
   *    returned as an integer: 0
   *  - mesons and baryons: sum of the charges of the quarks
   *
   * Antiparticles (negative codes) have the opposite charge.
   */
  static int chargeFromPdg(int pdg) {
    // long long: the absolute value of a large negative int stays correct
    const long long code = pdg;
    const long long a = (code < 0) ? -code : code;
    const int sign = (code < 0) ? -1 : 1;

    // Nuclei: 10LZZZAAAI, the three Z digits follow the four digits "AAAI"
    if ( a >= 1000000000LL ) return sign * (int)((a / 10000) % 1000);

    // Elementary particles
    if ( a < 100 ) {
      if ( a == 11 || a == 13 || a == 15 || a == 17 ) return -sign;
      if ( a == 24 ) return sign;
      return 0;
    }

    // Hadrons: the digits ...nq1 nq2 nq3 nJ are the quark content
    const int nq3 = (int)((a / 10) % 10);
    const int nq2 = (int)((a / 100) % 10);
    const int nq1 = (int)((a / 1000) % 10);

    // nq3 = 0 marks a diquark (fractional charge) or a special code
    if ( nq3 == 0 || nq2 == 0 ) return 0;

    // Three times the quark charge: up-type quarks (even digit) +2,
    // down-type quarks (odd digit) -1
    auto quarkCharge = [](int flavour) { return (flavour % 2 == 0) ? 2 : -1; };

    int threeCharge = 0;
    if ( nq1 != 0 ) {
      // Baryon: three quarks
      threeCharge = quarkCharge(nq1) + quarkCharge(nq2) + quarkCharge(nq3);
    }
    else if ( nq2 % 2 != 0 ) {
      // Meson with a down-type heavier quark: it is the antiquark
      // that carries the positive code (example: K+ = 321)
      threeCharge = quarkCharge(nq3) - quarkCharge(nq2);
    }
    else {
      // Meson with an up-type heavier quark (example: pi+ = 211)
      threeCharge = quarkCharge(nq2) - quarkCharge(nq3);
    }
    return sign * threeCharge / 3;
  }

  //
  // Invariant mass squared s = (sqrt(s))^2, in GeV^2, for a projectile that
  // hits a target at rest. Note that energies and momenta here belong to the
  // WHOLE projectile (not per nucleon).
  //

  /**
   * s from the total laboratory energy of the projectile
   * Etot: total energy of the projectile (GeV)
   * mProj: mass of the projectile (GeV/c^2)
   * mTarg: mass of the target (GeV/c^2)
   */
  static double s_from_Etot(double Etot, double mProj, double mTarg);

  /**
   * The same, with masses computed as (mass number) x M_NUCLEON
   * Etot: total energy of the whole projectile nucleus (GeV)
   */
  static double s_from_Etot(double Etot, int AProj, int ATarg);

  /**
   * s from the kinetic laboratory energy of the projectile
   * Ekin: kinetic energy of the projectile (GeV)
   */
  static double s_from_Ekin(double Ekin, double mProj, double mTarg);

  /**
   * The same, with masses computed as (mass number) x M_NUCLEON
   * Ekin: kinetic energy of the whole projectile nucleus (GeV)
   */
  static double s_from_Ekin(double Ekin, int AProj, int ATarg);

  /**
   * s from the laboratory momentum of the projectile
   * plab: momentum of the projectile (GeV/c)
   */
  static double s_from_plab(double plab, double mProj, double mTarg);

  /**
   * The same, with masses computed as (mass number) x M_NUCLEON
   * plab: momentum of the whole projectile nucleus (GeV/c)
   */
  static double s_from_plab(double plab, int AProj, int ATarg);

  //
  // Velocity of the center-of-mass system in the laboratory frame.
  // Be careful: the two methods below expect DIFFERENT kinds of input!
  //

  /**
   * Ekin: kinetic energy PER NUCLEON of the projectile (GeV)
   * A_beam, A_target: mass numbers
   */
  static double beta_from_Ekin(double Ekin, int A_beam, int A_target);

  /**
   * p_beam: TOTAL momentum of the projectile nucleus (GeV/c), i.e. momentum
   *         per nucleon multiplied by A_beam
   * A_beam, A_target: mass numbers
   */
  static double beta_from_plab(double p_beam, int A_beam, int A_target);

  //
  // Lorentz boosts along the z (beam) axis
  //

  /**
   * Transform a four-vector into a frame that moves with velocity +beta
   * along z with respect to the current frame:
   *   pz' = gamma (pz - beta E),   E' = gamma (E - beta pz)
   */
  static TLorentzVector boost_z(const TLorentzVector &p, double beta);

  /**
   * Boost from the center-of-mass (CMS) frame to the laboratory frame.
   *
   * WARNING: the sign of beta is opposite to what you may expect. The method
   * calls boost_z(pCMS, +beta), therefore pass MINUS the velocity of the
   * center of mass. This behaviour is kept, because existing analyses rely
   * on it.
   *
   * Example:
   *   double betaCM = McUtils::beta_from_Ekin(Ekin, ABeam, ATarget); // > 0
   *   TLorentzVector pLab = McUtils::boostToLabFrame(pCMS, -betaCM);
   */
  static TLorentzVector boostToLabFrame(const TLorentzVector &pCMS, double beta);

  /**
   * Boost from the laboratory frame to the center-of-mass frame.
   *
   * WARNING: the sign of beta is opposite to what you may expect. The method
   * calls boost_z(pLab, -beta), therefore pass MINUS the velocity of the
   * center of mass here as well. This behaviour is kept, because existing
   * analyses rely on it.
   *
   * Example:
   *   TLorentzVector pCMS = McUtils::boostToCMSFrame(pLab, -betaCM);
   */
  static TLorentzVector boostToCMSFrame(const TLorentzVector &pLab, double beta);

  //
  // Rapidities for a target nucleon at rest. All inputs are PER NUCLEON.
  //

  /// Rapidity of the center of mass, from the beam momentum (GeV/c)
  static double yCM_from_pBeam(const double &pBeam);

  /// Rapidity of the center of mass, from the total beam energy (GeV)
  static double yCM_from_EBeam(const double &eBeam);

  /// Rapidity of the center of mass, from the kinetic beam energy (GeV)
  static double yCM_from_Ekin(const double &eKin);

  /// Beam rapidity, from the beam momentum (GeV/c)
  static double yBeam_from_pBeam(const double &pBeam);

  /// Beam rapidity, from the total beam energy (GeV)
  static double yBeam_from_EBeam(const double &eBeam);

  /// Beam rapidity, from the kinetic beam energy (GeV)
  static double yBeam_from_Ekin(const double &eKin);
};

#endif // #define McUtils_h
