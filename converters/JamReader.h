/**
 * \file JamReader.h
 * \brief Reader of the JAM2 phase-space output (phase.dat or phase.dat.gz)
 *
 * The format is written by OutPutPhaseSpaceJAM in jam2/main.cxx:
 *   "# nev ycm gammaA gammaB 3"                                (first line)
 *   "# iev nv ncollG npartG b npart ncoll ncollBB"             (each event)
 *   "status pdg ncoll mass px py pz E x y z t tform"           (nv lines)
 * By default JAM writes the point of the LAST COLLISION, so positions do not
 * have to be transformed. Particles with status < 0 are dead and are skipped.
 */

#ifndef McConv_JamReader_h
#define McConv_JamReader_h

// C++ headers
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "GeneratorEvent.h"
#include "LineReader.h"

namespace mcconv {

//_________________
/// Mass number and charge of a beam given as in jam.inp: "197Au", "p+",
/// "pi-", "d" or a PDG code
inline void parseJamBeam(const std::string& beam, int& a, int& z) {
  static const std::map<std::string, std::pair<int, int>> particles = {
    {"p", {1, 1}}, {"p+", {1, 1}}, {"pbar-", {1, -1}}, {"n", {1, 0}}, {"n0", {1, 0}},
    {"d", {2, 1}}, {"pi+", {-1, 1}}, {"pi-", {-1, -1}}, {"pi0", {-1, 0}},
    {"2212", {1, 1}}, {"-2212", {1, -1}}, {"2112", {1, 0}},
    {"211", {-1, 1}}, {"-211", {-1, -1}}, {"111", {-1, 0}}};  // A = -1: pion
  const auto found = particles.find(beam);
  if (found != particles.end()) {
    a = found->second.first;
    z = found->second.second;
    return;
  }
  char* end = nullptr;
  const long number = std::strtol(beam.c_str(), &end, 10);
  if (number > 1000000000 && *end == '\0') {  // nuclear PDG code 10LZZZAAAI
    a = static_cast<int>((number / 10) % 1000);
    z = static_cast<int>((number / 10000) % 1000);
    return;
  }
  static const char* elements =
    "H He Li Be B C N O F Ne Na Mg Al Si P S Cl Ar K Ca Sc Ti V Cr Mn Fe Co Ni Cu Zn "
    "Ga Ge As Se Br Kr Rb Sr Y Zr Nb Mo Tc Ru Rh Pd Ag Cd In Sn Sb Te I Xe Cs Ba La Ce "
    "Pr Nd Pm Sm Eu Gd Tb Dy Ho Er Tm Yb Lu Hf Ta W Re Os Ir Pt Au Hg Tl Pb Bi Po At Rn "
    "Fr Ra Ac Th Pa U";
  std::string list(elements);
  std::vector<const char*> symbols;
  splitWords(list, symbols);
  for (std::size_t i = 0; i < symbols.size(); ++i) {
    if (number > 0 && std::string(end) == symbols[i]) {
      a = static_cast<int>(number);
      z = static_cast<int>(i + 1);
      return;
    }
  }
  throw std::runtime_error("jam.inp: cannot interpret the beam \"" + beam + "\"");
}

//_________________
/// Fill nuclei, momenta and impact parameter range from a jam.inp file.
/// Missing entries have the default values of JAM
inline void applyJamInput(const std::string& fileName, GenRun& run) {
  std::map<std::string, std::string> settings = {
    {"beams:beama", "197Au"}, {"beams:beamb", "197Au"}, {"beams:compframe", "cm"},
    {"beams:ecm", "5.0"}, {"beams:elab", "0"}, {"beams:plab", "0"},
    {"beams:bmin", "0"}, {"beams:bmax", "2.0"}};
  LineReader reader(fileName);
  std::string line;
  while (reader.next(line)) {
    line = line.substr(0, line.find_first_of("!#"));  // remove comments
    const std::size_t equal = line.find('=');
    if (equal == std::string::npos) continue;
    std::string key = line.substr(0, equal);
    std::string value = line.substr(equal + 1);
    std::vector<const char*> keyWords, valueWords;
    splitWords(key, keyWords);
    splitWords(value, valueWords);
    if (keyWords.size() != 1 || valueWords.empty()) continue;
    std::string name = keyWords[0];
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name.compare(0, 6, "beams:") == 0) settings[name] = valueWords[0];
  }

  parseJamBeam(settings["beams:beama"], run.aProj, run.zProj);
  parseJamBeam(settings["beams:beamb"], run.aTarg, run.zTarg);
  run.bMin = std::atof(settings["beams:bmin"].c_str());
  run.bMax = std::atof(settings["beams:bmax"].c_str());

  // Energy per nucleon: eLab (kinetic) has priority, then pLab, then eCM
  const double mass = 0.938;
  const double eLab = std::atof(settings["beams:elab"].c_str());
  const double pLab = std::atof(settings["beams:plab"].c_str());
  double sqrtS = std::atof(settings["beams:ecm"].c_str());
  if (eLab > 0) {
    sqrtS = std::sqrt(2 * mass * mass + 2 * mass * (eLab + mass));
  } else if (pLab > 0) {
    sqrtS = std::sqrt(2 * mass * mass + 2 * mass * std::hypot(pLab, mass));
  }
  if (settings["beams:compframe"] == "lab") {
    const double energy = (sqrtS * sqrtS - 2 * mass * mass) / (2 * mass);
    run.pProj = std::sqrt(std::max(0.0, energy * energy - mass * mass));
    run.pTarg = 0;
  } else {  // "cm" or "nn"
    const double pcm = std::sqrt(std::max(0.0, sqrtS * sqrtS / 4 - mass * mass));
    run.pProj = pcm;
    run.pTarg = -pcm;
  }
}

//_________________
class JamReader : public EventReader {
 public:
  explicit JamReader(const std::string& fileName, const std::string& inputName = "")
    : fReader(fileName) {
    std::string line;
    if (!fReader.next(line) || line.compare(0, 1, "#") != 0) {
      fReader.fail("not a JAM phase-space file (the first line must start with #)");
    }
    fRun.generator = "JAM2";
    fRun.comment = "PDG codes are those of JAM: excited baryons use the newer 6-digit "
                   "numbering, e.g. N(1440)0 = 202112";
    if (!inputName.empty()) applyJamInput(inputName, fRun);
  }

  bool next(GenEvent& event) override {
    std::string line;
    std::vector<const char*> words;
    // Find the next event line (header lines of concatenated files are skipped)
    do {
      if (!fReader.next(line)) return false;
      splitWords(line, words);
    } while (words.empty() || (words.size() == 6 && std::strcmp(words[0], "#") == 0));
    if (words.size() != 9 || std::strcmp(words[0], "#") != 0 || !fReader.lineComplete()) {
      fReader.fail("expected the event line \"# iev nv ncollG npartG b npart ncoll ncollBB\"");
    }

    double value[8];
    for (int i = 0; i < 8; ++i) {
      if (!parseDouble(words[i + 1], value[i])) fReader.fail("bad number in the event line");
    }
    const long nLines = static_cast<long>(value[1]);
    const long ncoll = static_cast<long>(value[6]);
    event = GenEvent();
    event.number = static_cast<int>(value[0]);
    event.ncoll = static_cast<int>(value[2]);  // Glauber model
    event.npart = static_cast<int>(value[3]);  // Glauber model
    event.b = value[4];
    event.comment = "npart=" + std::to_string(static_cast<long>(value[5])) +
                    " ncoll=" + std::to_string(ncoll) +
                    " ncollBB=" + std::to_string(static_cast<long>(value[7]));
    event.interacted = ncoll > 0;
    readParticles(nLines, event);
    return true;
  }

  bool eventFinished() const override { return true; }  // one block per event

  const GenRun& run() const override { return fRun; }

 private:
  //_________________
  void readParticles(long n, GenEvent& event) {
    std::string line;
    std::vector<const char*> words;
    for (long i = 0; i < n; ++i) {
      if (!fReader.next(line)) fReader.fail("unexpected end of the file (truncated)");
      if (!fReader.lineComplete()) fReader.fail("truncated particle line");
      std::string copy = line;
      splitWords(copy, words);
      // status, pdg, ncoll, mass, px, py, pz, E, x, y, z, t, tform
      double value[13];
      if (words.size() == 13) {
        for (int k = 0; k < 13; ++k) {
          if (!parseDouble(words[k], value[k])) fReader.fail("bad number");
        }
      } else {
        readColumns(line, value);  // neighbouring columns touch each other
      }
      if (value[0] < 0) continue;  // dead particle

      GenParticle particle;
      particle.status = static_cast<int>(std::min(127.0, value[0]));
      particle.pdg = static_cast<int>(value[1]);
      particle.px = value[4];
      particle.py = value[5];
      particle.pz = value[6];
      particle.e = value[7];
      particle.x = value[8];
      particle.y = value[9];
      particle.z = value[10];
      particle.t = value[11];
      event.particles.push_back(particle);
    }
  }

  //_________________
  /// Fixed widths used by JAM: 3, 12, 15, 15, then nine columns of 16
  void readColumns(const std::string& line, double (&value)[13]) {
    static const int width[13] = {3, 12, 15, 15, 16, 16, 16, 16, 16, 16, 16, 16, 16};
    std::size_t start = 0;
    char word[64];
    for (int k = 0; k < 13; ++k) {
      if (!getColumn(line, start, width[k], word) || !parseDouble(word, value[k])) {
        fReader.fail("bad particle line");
      }
      start += width[k];
    }
  }

  LineReader fReader;
  GenRun fRun;
};

}  // namespace mcconv

#endif  // McConv_JamReader_h
