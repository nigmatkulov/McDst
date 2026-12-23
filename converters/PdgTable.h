/**
 * \file PdgTable.h
 * \brief Translation of UrQMD particle codes into PDG codes
 *
 * The tables are text files (input/urqmd_pdg.dat, input/urqmd40_pdg.dat) with
 * lines "code pdg  # comment". UrQMD describes a particle by its type (ityp)
 * and charge, which are packed into "code" (see packCode()).
 */

#ifndef McConv_PdgTable_h
#define McConv_PdgTable_h

// C++ headers
#include <cstdlib>
#include <fstream>
#include <map>
#include <ostream>
#include <string>
#include <utility>

#include "LineReader.h"

namespace mcconv {

//_________________
class PdgTable {
 public:
  /// Load a table. Throws std::runtime_error if a line is malformed
  explicit PdgTable(const std::string& fileName) {
    LineReader reader(fileName);
    std::string line;
    std::vector<const char*> words;
    while (reader.next(line)) {
      line = line.substr(0, line.find('#'));  // remove the comment
      splitWords(line, words);
      if (words.empty()) continue;
      long code = 0, pdg = 0;
      if (words.size() != 2 || !parseInt(words[0], code) || !parseInt(words[1], pdg)) {
        reader.fail("expected \"code pdg\"");
      }
      fTable[static_cast<int>(code)] = static_cast<int>(pdg);
    }
    if (fTable.empty()) {
      throw std::runtime_error("no particle codes in " + fileName);
    }
  }

  /// Find the file of a table: explicit path, else $MCDST/input/<name>, else
  /// the directories MCDST_INPUT_DIR and MCDST_INSTALL_INPUT_DIR given at
  /// compile time
  static std::string find(const std::string& explicitPath, const std::string& name) {
    if (!explicitPath.empty()) return explicitPath;
    if (const char* top = std::getenv("MCDST")) {
      const std::string path = std::string(top) + "/input/" + name;
      if (std::ifstream(path).good()) return path;
    }
#ifdef MCDST_INPUT_DIR
    {
      const std::string path = std::string(MCDST_INPUT_DIR) + "/" + name;
      if (std::ifstream(path).good()) return path;
    }
#endif
#ifdef MCDST_INSTALL_INPUT_DIR  // used after installation
    {
      const std::string path = std::string(MCDST_INSTALL_INPUT_DIR) + "/" + name;
      if (std::ifstream(path).good()) return path;
    }
#endif
    throw std::runtime_error("cannot find the particle table " + name +
                             ": set the MCDST environment variable or use --table FILE");
  }

  /// Pack type and charge into one number, as in the table files
  static int packCode(int ityp, int charge) {
    if (ityp >= 0) return 1000 * (charge + 2) + ityp;
    return -1000 * (charge + 2) + ityp;
  }

  /// PDG code of a particle, 0 if it is not known (and counted, see below)
  int pdg(int ityp, int charge) {
    // Particles produced by PYTHIA: |ityp| = 1000 + |PDG code|
    if (std::abs(ityp) > 1000) {
      return ityp > 0 ? ityp - 1000 : ityp + 1000;
    }
    const auto found = fTable.find(packCode(ityp, charge));
    if (found != fTable.end()) return found->second;
    ++fUnknown[{ityp, charge}];
    return 0;
  }

  /// Number of particles that could not be translated
  long nUnknown() const {
    long sum = 0;
    for (const auto& item : fUnknown) sum += item.second;
    return sum;
  }

  /// Print one summary of all unknown particles (nothing if there are none)
  void printUnknown(std::ostream& out) const {
    if (fUnknown.empty()) return;
    out << "Warning: " << nUnknown() << " particles have unknown codes (PDG = 0):\n";
    for (const auto& item : fUnknown) {
      out << "  ityp = " << item.first.first << ", charge = " << item.first.second
          << ": " << item.second << " particles\n";
    }
  }

 private:
  std::map<int, int> fTable;                  ///< code -> PDG
  std::map<std::pair<int, int>, long> fUnknown;  ///< (ityp, charge) -> count
};

}  // namespace mcconv

#endif  // McConv_PdgTable_h
