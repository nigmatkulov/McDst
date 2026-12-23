/**
 * \file UrqmdReader.h
 * \brief Reader of the UrQMD output files ftn13 and ftn14 (versions 3.4 and 4.0)
 *
 * ftn14 contains snapshots of the system at given times (event steps).
 * ftn13 contains in addition the freeze-out momenta and coordinates; these are
 * used and the snapshot values are ignored (4.0 writes nuclear clusters with
 * zeros in the snapshot columns).
 *
 * One event consists of a header and one or several blocks (time steps):
 *   header : "UQMD   version: ...", projectile, beta, impact parameter, ...,
 *            "op" and "pa" lines (options and parameters), "pvec:" line
 *   block  : "number_of_particles  time", a line with 8 collision counters,
 *            and one line per particle (Fortran fixed-width columns)
 */

#ifndef McConv_UrqmdReader_h
#define McConv_UrqmdReader_h

// C++ headers
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "GeneratorEvent.h"
#include "LineReader.h"
#include "PdgTable.h"

namespace mcconv {

//_________________
class UrqmdReader : public EventReader {
 public:
  /// \param majorVersion 3 (UrQMD 3.x) or 4 (UrQMD 4.x): their particle codes
  /// are different, therefore each has its own program and table
  UrqmdReader(const std::string& fileName, int majorVersion, PdgTable& table)
    : fReader(fileName), fMajor(majorVersion), fTable(table) {
    // Check the version now, before an output file is created
    std::string line;
    if (!skipBlankLines(line)) fReader.fail("no UrQMD events in the file");
    checkVersion(line);
    fReader.unread();
  }

  bool next(GenEvent& event) override {
    if (fNextBlock >= fBlocks.size() && !readEvent()) return false;
    event = std::move(fBlocks[fNextBlock++]);
    return true;
  }

  bool eventFinished() const override { return fNextBlock >= fBlocks.size(); }

  const GenRun& run() const override { return fRun; }

 private:
  //_________________
  /// Read a whole event (header and all blocks) into fBlocks
  bool readEvent() {
    std::string line;
    if (!skipBlankLines(line)) return false;  // normal end of the file
    GenEvent header;
    readHeader(line, header);

    fBlocks.clear();
    fNextBlock = 0;
    long inelastic = 0;  // cumulative counter, so only the last block matters
    while (fReader.next(line)) {
      if (!isBlockLine(line)) {
        fReader.unread();
        break;
      }
      fBlocks.push_back(header);
      inelastic = readBlock(line, fBlocks.back());
    }
    if (fBlocks.empty()) fReader.fail("event has no particle block (truncated file?)");

    // The next thing must be a new event (or the end of the file)
    if (fReader.next(line)) {
      if (!line.empty() && line.compare(0, 4, "UQMD") != 0) {
        fReader.fail("unexpected line after the particles (note: reconstructed "
                     "resonances, CTOption(68)=1, are not supported)");
      }
      fReader.unread();
    }

    for (std::size_t i = 0; i < fBlocks.size(); ++i) {
      fBlocks[i].step = static_cast<int>(i);
      fBlocks[i].interacted = inelastic > 0;
    }
    return true;
  }

  //_________________
  bool skipBlankLines(std::string& line) {
    while (fReader.next(line)) {
      if (line.find_first_not_of(" \t") != std::string::npos) return true;
    }
    return false;
  }

  //_________________
  /// Check the first header line: "UQMD   version:  30400 ... output_file  14"
  void checkVersion(const std::string& line) {
    if (line.compare(0, 4, "UQMD") != 0) fReader.fail("not an UrQMD ftn13/ftn14 file");
    fVersion = static_cast<int>(numberAfter(line, "version:"));
    const int major = fVersion / 10000;
    if (major != fMajor) {
      const std::string program = (major == 3) ? "urqmd2mc" : (major == 4) ? "urqmd40_2mc" : "none";
      fReader.fail("this file was written by UrQMD " + std::to_string(fVersion) +
                   ", but this program reads UrQMD " + std::to_string(fMajor) +
                   ".x. Use the program " + program + " (the baryon numbers of "
                   "UrQMD 3.4 and 4.0 are different)");
    }
    fFileType = static_cast<int>(numberAfter(line, "output_file"));
    if (fFileType != 13 && fFileType != 14) fReader.fail("only ftn13 and ftn14 files are supported");
  }

  //_________________
  /// Read the header lines; "line" contains the first one
  void readHeader(std::string line, GenEvent& event) {
    checkVersion(line);
    fRun.generator = "UrQMD" + std::to_string(fVersion);

    line = headerLine("projectile:");
    readMassCharge(line, "projectile:", fRun.aProj, fRun.zProj);
    readMassCharge(line, "target:", fRun.aTarg, fRun.zTarg);

    line = headerLine("transformation betas");
    const double beta = numberAfter(line, "pro)");  // the first of three

    line = headerLine("impact_parameter");
    const std::size_t start = after(line, "(fm):") + 2;  // format f6.2
    event.b = column(line, start, 6);
    fRun.bMin = column(line, start + 6, 6);
    fRun.bMax = column(line, start + 12, 6);
    fRun.sigma = numberAfter(line, "(mbarn):");

    // Only UrQMD 4.0: numbers of participants from the Glauber model
    if (!fReader.next(line)) fReader.fail("unexpected end of the header");
    if (line.compare(0, 20, "Participants_Glauber") == 0) {
      const double nucleons = column(line, after(line, "):") + 2, 6);
      event.npart = nucleons > 0 ? static_cast<int>(std::lround(nucleons)) : -1;
    } else {
      fReader.unread();
    }

    line = headerLine("equation_of_state:");
    const double sqrtS = numberAfter(line, "sqrt(s)(GeV):");

    line = headerLine("event#");
    event.number = static_cast<int>(numberAfter(line, "event#"));
    const double totalTime = numberAfter(line, "total_time(fm/c):");
    const double outputStep = numberAfter(line, "Delta(t)_O(fm/c):");
    event.nSteps = outputStep > 0 ? static_cast<int>(std::lround(totalTime / outputStep)) : 1;

    readOptions();
    setMomenta(sqrtS, beta);
    fRun.bWeight = 1;
  }

  //_________________
  /// Read the "op" and "pa" lines (their number depends on the options)
  void readOptions() {
    std::string line;
    fRun.comment.clear();
    while (true) {
      if (!fReader.next(line)) fReader.fail("unexpected end of the header");
      if (line.compare(0, 4, "pvec") == 0) return;  // last line of the header
      if (line.compare(0, 2, "op") == 0 || line.compare(0, 2, "pa") == 0) {
        fRun.comment += line + "\n";
      } else if (line.compare(0, 3, "box") != 0) {  // box-mode lines are skipped
        fReader.fail("unexpected line in the header");
      }
    }
  }

  //_________________
  /// Momenta per nucleon in the computational frame
  void setMomenta(double sqrtS, double beta) {
    const double mass = 0.938271998;  // nucleon mass used by UrQMD
    const double ecm = sqrtS / 2;     // energy per nucleon in c.m.
    const double pcm = std::sqrt(std::max(0.0, ecm * ecm - mass * mass));
    const double gamma = 1.0 / std::sqrt(1 - beta * beta);
    fRun.pProj = gamma * (+pcm - beta * ecm);
    fRun.pTarg = gamma * (-pcm - beta * ecm);
  }

  //_________________
  /// A block starts with two integers: number of particles and time
  static bool isBlockLine(std::string line) {
    std::vector<const char*> words;
    splitWords(line, words);
    long first = 0, second = 0;
    return words.size() == 2 && parseInt(words[0], first) && parseInt(words[1], second);
  }

  //_________________
  /// Read one block. Returns the number of inelastic collisions
  long readBlock(std::string line, GenEvent& event) {
    std::vector<const char*> words;
    splitWords(line, words);
    long multiplicity = 0, time = 0;
    parseInt(words[0], multiplicity);  // checked by isBlockLine()
    parseInt(words[1], time);
    if (multiplicity < 0 || multiplicity > 10000000) fReader.fail("bad number of particles");
    event.stepTime = static_cast<double>(time);

    // Counters (format 8i8): total, elastic, INELASTIC, blocked, decays,
    // hard, soft, resonance decays
    if (!fReader.next(line) || line.size() < 64) fReader.fail("missing line with collision counters");
    long counters[8];
    char word[64];
    for (int i = 0; i < 8; ++i) {
      if (!getColumn(line, 8 * i, 8, word) || !parseInt(word, counters[i])) {
        fReader.fail("bad collision counters");
      }
    }
    event.comment = line;

    event.particles.resize(static_cast<std::size_t>(multiplicity));
    for (GenParticle& particle : event.particles) {
      if (!fReader.next(line)) fReader.fail("unexpected end of the file (truncated)");
      readParticle(line, particle);
    }
    return counters[2];
  }

  //_________________
  /// Read one particle line: 9 real numbers, 6 integers and, in ftn13,
  /// 8 real numbers of the freeze-out. Extra columns are ignored
  void readParticle(const std::string& line, GenParticle& particle) {
    if (fWidth == 0) {
      // Real numbers are e16.8, or e24.16 in high-precision ("LHC") builds:
      // count the digits after the first decimal point
      const std::size_t point = line.find('.');
      if (point == std::string::npos) fReader.fail("bad particle line");
      std::size_t end = point + 1;
      while (end < line.size() && line[end] >= '0' && line[end] <= '9') ++end;
      fWidth = (end - point - 1 > 8) ? 24 : 16;
    }
    const std::size_t w = fWidth;
    const std::size_t integers = 9 * w;    // start of the integer columns
    const std::size_t freezeOut = integers + 35;  // i11,2i3,i9,i5,i4
    const std::size_t length = freezeOut + (fFileType == 13 ? 8 * w : 0);
    if (line.size() < length || !fReader.lineComplete()) {
      fReader.fail("particle line is too short (truncated file?)");
    }

    // Columns: t x y z E px py pz (mass is not used)
    const std::size_t first = (fFileType == 13) ? freezeOut : 0;
    double value[8];
    for (int i = 0; i < 8; ++i) value[i] = column(line, first + i * w, w);
    particle.t = value[0];
    particle.x = value[1];
    particle.y = value[2];
    particle.z = value[3];
    particle.e = value[4];
    particle.px = value[5];
    particle.py = value[6];
    particle.pz = value[7];

    const int ityp = static_cast<int>(column(line, integers, 11));
    const int charge = static_cast<int>(column(line, integers + 14, 3));
    const int lastCollision = static_cast<int>(column(line, integers + 17, 9));
    particle.pdg = fTable.pdg(ityp, charge);
    particle.mate = lastCollision > 0 ? lastCollision - 1 : -1;  // UrQMD counts from 1
    particle.parent = -1;
    particle.status = 0;
  }

  //_________________
  /// Read the next header line that must start with "label"
  std::string headerLine(const std::string& label) {
    std::string line;
    if (!fReader.next(line) || line.compare(0, label.size(), label) != 0) {
      fReader.fail("expected a line starting with \"" + label + "\"");
    }
    return line;
  }

  //_________________
  /// Position right after "label" in the line
  std::size_t after(const std::string& line, const std::string& label) const {
    const std::size_t found = line.find(label);
    if (found == std::string::npos) fReader.fail("\"" + label + "\" not found");
    return found + label.size();
  }

  //_________________
  /// The first number after "label"
  double numberAfter(const std::string& line, const std::string& label) const {
    const char* start = line.c_str() + after(line, label);
    char* end = nullptr;
    const double value = std::strtod(start, &end);
    if (end == start) fReader.fail("no number after \"" + label + "\"");
    return value;
  }

  //_________________
  /// Number in a fixed-width column
  double column(const std::string& line, std::size_t start, std::size_t width) const {
    char word[64];
    double value = 0;
    if (!getColumn(line, start, width, word) || !parseDouble(word, value)) {
      fReader.fail("bad number in columns " + std::to_string(start + 1) + "-" +
                   std::to_string(start + width));
    }
    return value;
  }

  //_________________
  /// "label  (mass, char)  197  79"
  void readMassCharge(const std::string& line, const std::string& label, int& a, int& z) const {
    const std::size_t found = line.find(')', after(line, label));
    if (found == std::string::npos) fReader.fail("bad projectile/target line");
    const char* start = line.c_str() + found + 1;
    char* end = nullptr;
    a = static_cast<int>(std::strtol(start, &end, 10));
    const char* second = end;
    z = static_cast<int>(std::strtol(second, &end, 10));
    if (end == second) fReader.fail("bad projectile/target line");
  }

  LineReader fReader;
  int fMajor;
  PdgTable& fTable;
  GenRun fRun;
  int fVersion = 0;
  int fFileType = 0;
  std::size_t fWidth = 0;  ///< width of a real number column (0: not yet known)
  std::vector<GenEvent> fBlocks;  ///< all time steps of the current event
  std::size_t fNextBlock = 0;
};

}  // namespace mcconv

#endif  // McConv_UrqmdReader_h
