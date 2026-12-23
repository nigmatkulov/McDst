/**
 * \file SmashReader.h
 * \brief Reader of SMASH OSCAR2013 / OSCAR2013Extended particle lists (ASCII)
 *
 * The first line lists the names of the columns, e.g.
 *   #!OSCAR2013Extended particle_lists t x y z mass p0 px py pz pdg ID charge ...
 * so the positions of the columns are never assumed. Events consist of
 *   "# event 0 ensemble 0 out N" + N particle lines (one block per time step),
 *   "# event 0 ensemble 0 end 0 impact  2.3 scattering_projectile_target yes".
 *
 * Positions: with the columns time_last_coll and ncoll (Extended output), a
 * particle that collided is moved back along its velocity to the place of its
 * last collision (kinetic freeze-out). Particles without collisions keep the
 * written position (the frozen Fermi momentum does not describe their motion).
 */

#ifndef McConv_SmashReader_h
#define McConv_SmashReader_h

// C++ headers
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "GeneratorEvent.h"
#include "LineReader.h"

namespace mcconv {

//_________________
/// Entries of the section "Modi: Collider:" of a SMASH config.yaml file,
/// e.g. "Projectile.Particles" -> "{2212: 79, 2112: 118}".
/// This is a minimal parser for the files written by SMASH, not a YAML library
inline std::map<std::string, std::string> readColliderConfig(const std::string& fileName) {
  auto trim = [](const std::string& s) {
    const std::size_t first = s.find_first_not_of(" \t\"'");
    if (first == std::string::npos) return std::string();
    return s.substr(first, s.find_last_not_of(" \t\"'") - first + 1);
  };
  const std::string prefix = "Modi.Collider.";
  std::map<std::string, std::string> entries;
  std::vector<std::pair<std::size_t, std::string>> parents;  // (indentation, key)
  LineReader reader(fileName);
  std::string line;
  while (reader.next(line)) {
    const std::size_t indent = line.find_first_not_of(' ');
    if (indent == std::string::npos || line[indent] == '#' || line[indent] == '-') continue;
    const std::size_t colon = line.find(':', indent);
    if (colon == std::string::npos) continue;
    while (!parents.empty() && parents.back().first >= indent) parents.pop_back();
    parents.emplace_back(indent, trim(line.substr(indent, colon - indent)));
    std::string value = line.substr(colon + 1);
    value = trim(value.substr(0, value.find(" #")));
    std::string path;
    for (const auto& parent : parents) path += (path.empty() ? "" : ".") + parent.second;
    if (!value.empty() && path.compare(0, prefix.size(), prefix) == 0) {
      entries[path.substr(prefix.size())] = value;
    }
  }
  return entries;
}

//_________________
/// Numbers in a flow list or map such as "[0, 5]" or "{2212: 79, 2112: 118}"
inline std::vector<double> numbersIn(const std::string& text) {
  std::vector<double> numbers;
  const char* position = text.c_str();
  while (*position != '\0') {
    char* end = nullptr;
    const double value = std::strtod(position, &end);
    if (end == position) {
      ++position;
    } else {
      numbers.push_back(value);
      position = end;
    }
  }
  return numbers;
}

//_________________
/// Add "count" particles with the code "pdg" to the mass number and charge
inline void addBeamParticle(int pdg, int count, int& a, int& z) {
  int charge = 0;
  switch (std::abs(pdg)) {
    case 2212: case 211: case 321: case 3222: charge = 1; break;
    case 3112: case 3312: case 3334: charge = -1; break;
    default: charge = 0;
  }
  if (pdg < 0) charge = -charge;
  const bool isPion = std::abs(pdg) == 211 || pdg == 111;
  a += isPion ? -count : count;  // McRun uses A = -1 for a pion beam
  z += charge * count;
}

//_________________
/// Fill nuclei, momenta and impact parameter range from a SMASH config file
inline void applySmashConfig(const std::string& fileName, GenRun& run) {
  std::map<std::string, std::string> config = readColliderConfig(fileName);
  auto fail = [&fileName](const std::string& what) {
    throw std::runtime_error(fileName + ": " + what);
  };

  // Nuclei
  for (const std::string side : {"Projectile", "Target"}) {
    int& a = (side == "Projectile") ? run.aProj : run.aTarg;
    int& z = (side == "Projectile") ? run.zProj : run.zTarg;
    const std::string key = side + ".Particles";
    bool found = false;
    a = z = 0;
    if (config.count(key)) {  // one line: {2212: 79, 2112: 118}
      const std::vector<double> numbers = numbersIn(config[key]);
      for (std::size_t i = 0; i + 1 < numbers.size(); i += 2) {
        addBeamParticle(static_cast<int>(numbers[i]), static_cast<int>(numbers[i + 1]), a, z);
        found = true;
      }
    }
    for (const auto& entry : config) {  // several lines: "2212: 79"
      if (entry.first.compare(0, key.size() + 1, key + ".") == 0) {
        addBeamParticle(std::atoi(entry.first.c_str() + key.size() + 1),
                        std::atoi(entry.second.c_str()), a, z);
        found = true;
      }
    }
    if (!found) fail("no " + key + " in Modi: Collider:");
  }

  // Momenta per nucleon from the collision energy
  const double mass = 0.938;  // nucleon mass used by SMASH
  double sqrtS = 0;
  if (config.count("Sqrtsnn")) {
    sqrtS = std::atof(config["Sqrtsnn"].c_str());
  } else {
    double eLab = 0;  // total energy of a beam nucleon, fixed target
    if (config.count("E_Kin")) {
      eLab = mass + std::atof(config["E_Kin"].c_str());
    } else if (config.count("E_Tot")) {
      eLab = std::atof(config["E_Tot"].c_str());
    } else if (config.count("P_Lab")) {
      eLab = std::hypot(std::atof(config["P_Lab"].c_str()), mass);
    } else {
      fail("no collision energy (E_Kin, E_Tot, Sqrtsnn or P_Lab) in Modi: Collider:");
    }
    sqrtS = std::sqrt(2 * mass * mass + 2 * mass * eLab);
  }
  std::string frame = "center of velocity";
  if (config.count("Calculation_Frame")) frame = config["Calculation_Frame"];
  if (frame == "fixed target") {
    const double eLab = (sqrtS * sqrtS - 2 * mass * mass) / (2 * mass);
    run.pProj = std::sqrt(std::max(0.0, eLab * eLab - mass * mass));
    run.pTarg = 0;
  } else {
    const double pcm = std::sqrt(std::max(0.0, sqrtS * sqrtS / 4 - mass * mass));
    run.pProj = pcm;
    run.pTarg = -pcm;
  }

  // Impact parameter
  if (config.count("Impact.Value")) {
    run.bMin = run.bMax = std::atof(config["Impact.Value"].c_str());
  } else if (config.count("Impact.Range")) {
    const std::vector<double> range = numbersIn(config["Impact.Range"]);
    if (range.size() != 2) fail("Impact: Range must have two numbers");
    run.bMin = range[0];
    run.bMax = range[1];
  } else if (config.count("Impact.Max")) {
    run.bMin = 0;
    run.bMax = std::atof(config["Impact.Max"].c_str());
  }
  run.bWeight = (config.count("Impact.Sample") && config["Impact.Sample"] == "uniform") ? 1 : 0;
}

//_________________
class SmashReader : public EventReader {
 public:
  explicit SmashReader(const std::string& fileName, const std::string& configName = "")
    : fReader(fileName) {
    std::string line;
    if (!fReader.next(line)) fReader.fail("empty file");
    readColumnNames(line);
    fRun.generator = "SMASH";
    // Line 2 are the units, line 3 the version: "# SMASH-3.4.2"
    for (int i = 0; i < 2 && fReader.next(line); ++i) {
      const std::size_t found = line.find("SMASH-");
      if (line.compare(0, 1, "#") == 0 && found != std::string::npos) {
        fRun.generator = fRun.comment = line.substr(found);
      } else if (line.compare(0, 7, "# event") == 0) {
        fReader.unread();
        break;
      }
    }
    if (!configName.empty()) applySmashConfig(configName, fRun);
  }

  bool next(GenEvent& event) override {
    while (fReady.empty()) {
      if (!readSomething()) return false;
    }
    event = std::move(fReady.front());
    fReady.pop_front();
    fFinished = (event.step + 1 == event.nSteps);
    return true;
  }

  bool eventFinished() const override { return fFinished; }

  const GenRun& run() const override { return fRun; }

 private:
  /// Positions of the columns in a particle line (-1: column is missing)
  struct Columns {
    int t = -1, x = -1, y = -1, z = -1, p0 = -1, px = -1, py = -1, pz = -1, pdg = -1;
    int ncoll = -1, lastColl = -1, processType = -1;
    int count = 0;
  };

  /// (event number, ensemble number)
  using Key = std::pair<long, long>;

  //_________________
  /// Read the first line of the file, which contains the column names
  void readColumnNames(std::string line) {
    std::vector<const char*> words;
    splitWords(line, words);
    if (words.size() < 3 || std::strncmp(words[0], "#!", 2) != 0) {
      fReader.fail("not an OSCAR2013 ASCII file");
    }
    const std::string format = words[0] + 2;
    if (format != "OSCAR2013" && format != "OSCAR2013Extended" && format != "ASCII") {
      fReader.fail("unsupported format " + format);
    }
    const std::string content = words[1];
    if (content == "full_event_history") {
      fReader.fail("full_event_history is not supported: convert the particle_lists output");
    }
    if (content != "particle_lists") fReader.fail("expected particle_lists, found " + content);

    std::map<std::string, int> position;
    for (std::size_t i = 2; i < words.size(); ++i) position[words[i]] = static_cast<int>(i - 2);
    auto find = [&position](const std::string& name) {
      return position.count(name) ? position[name] : -1;
    };
    auto require = [&](const std::string& name) {
      if (find(name) < 0) fReader.fail("column \"" + name + "\" is missing");
      return find(name);
    };
    fColumns.t = require("t");
    fColumns.x = require("x");
    fColumns.y = require("y");
    fColumns.z = require("z");
    fColumns.p0 = require("p0");
    fColumns.px = require("px");
    fColumns.py = require("py");
    fColumns.pz = require("pz");
    fColumns.pdg = require("pdg");
    fColumns.ncoll = find("ncoll");
    fColumns.lastColl = find("time_last_coll");
    fColumns.processType = find("proc_type_origin");
    fColumns.count = static_cast<int>(words.size()) - 2;

    if ((fColumns.ncoll < 0 || fColumns.lastColl < 0) && !fWarned) {
      std::cerr << "Warning: no ncoll/time_last_coll columns: positions are given at the "
                   "output time, not at freeze-out. SMASH Extended output is recommended.\n";
      fWarned = true;
    }
  }

  //_________________
  /// Read the next block or "end" line. Returns false at the end of the file
  bool readSomething() {
    std::string line;
    if (!fReader.next(line)) {
      if (!fPending.empty()) fReader.fail("no \"end\" line for the last event (truncated file?)");
      return false;
    }
    if (line.compare(0, 2, "#!") == 0) {  // files that were concatenated
      readColumnNames(line);
      return true;
    }
    std::vector<const char*> words;
    splitWords(line, words);
    if (words.size() < 3 || std::strcmp(words[0], "#") != 0 || std::strcmp(words[1], "event") != 0) {
      if (words.empty() || words[0][0] == '#') return true;  // other comment
      fReader.fail("expected \"# event ...\"");
    }
    // "# event E [ensemble S] out|in|end N ..."
    Key key(0, 0);
    if (!parseInt(words[2], key.first)) fReader.fail("bad event number");
    std::size_t i = 3;
    if (words.size() > 4 && std::strcmp(words[i], "ensemble") == 0) {
      if (!parseInt(words[i + 1], key.second)) fReader.fail("bad ensemble number");
      i += 2;
    }
    if (words.size() < i + 2) fReader.fail("incomplete event line");
    const std::string type = words[i];
    if (type == "end") {
      if (!fReader.lineComplete()) fReader.fail("truncated \"end\" line");
      finishEvent(key, words);
    } else if (type == "out" || type == "in") {
      long n = 0;
      if (!parseInt(words[i + 1], n) || n < 0) fReader.fail("bad number of particles");
      GenEvent block;
      readParticles(n, block);
      // "in" is the initial state: it is not stored
      if (type == "out") fPending[key].push_back(std::move(block));
    } else {
      fReader.fail("unknown event line");
    }
    return true;
  }

  //_________________
  /// The "end" line has the impact parameter: now the event is complete
  void finishEvent(const Key& key, const std::vector<const char*>& words) {
    double impact = 0;
    bool interacted = true;
    for (std::size_t i = 0; i + 1 < words.size(); ++i) {
      const std::string word = words[i];
      const std::string value = words[i + 1];
      if (word == "impact" && !parseDouble(words[i + 1], impact)) fReader.fail("bad impact parameter");
      // new versions: "yes" = interaction; old versions: "empty no" = interaction
      if (word == "scattering_projectile_target") interacted = (value == "yes");
      if (word == "empty") interacted = (value == "no");
    }
    std::vector<GenEvent> blocks = std::move(fPending[key]);
    fPending.erase(key);
    if (blocks.empty()) blocks.emplace_back();  // event without output particles
    for (std::size_t step = 0; step < blocks.size(); ++step) {
      blocks[step].number = fNumber;
      blocks[step].b = impact;
      blocks[step].interacted = interacted;
      blocks[step].step = static_cast<int>(step);
      blocks[step].nSteps = static_cast<int>(blocks.size());
      fReady.push_back(std::move(blocks[step]));
    }
    ++fNumber;  // every ensemble is counted as a separate event
  }

  //_________________
  void readParticles(long n, GenEvent& event) {
    std::string line;
    std::vector<const char*> words;
    event.particles.reserve(static_cast<std::size_t>(std::min(n, 100000L)));
    for (long i = 0; i < n; ++i) {
      if (!fReader.next(line)) fReader.fail("unexpected end of the file (truncated)");
      splitWords(line, words);
      if (static_cast<int>(words.size()) != fColumns.count || !fReader.lineComplete()) {
        fReader.fail("wrong number of columns (truncated file?)");
      }
      auto number = [&](int column) {
        double value = 0;
        if (!parseDouble(words[column], value)) fReader.fail("bad number");
        return value;
      };
      GenParticle particle;
      particle.pdg = static_cast<int>(number(fColumns.pdg));
      particle.px = number(fColumns.px);
      particle.py = number(fColumns.py);
      particle.pz = number(fColumns.pz);
      particle.e = number(fColumns.p0);
      particle.x = number(fColumns.x);
      particle.y = number(fColumns.y);
      particle.z = number(fColumns.z);
      particle.t = number(fColumns.t);
      if (i == 0) event.stepTime = particle.t;  // the output time of the block

      if (fColumns.ncoll >= 0 && fColumns.lastColl >= 0 && number(fColumns.ncoll) > 0 &&
          particle.e > 0) {
        // Move back with the velocity p/E to the last collision
        const double lastTime = number(fColumns.lastColl);
        const double dt = particle.t - lastTime;
        particle.x -= particle.px / particle.e * dt;
        particle.y -= particle.py / particle.e * dt;
        particle.z -= particle.pz / particle.e * dt;
        particle.t = lastTime;
      }
      if (fColumns.processType >= 0) {
        // the status is stored in one byte
        const double type = number(fColumns.processType);
        particle.status = static_cast<int>(std::max(-128.0, std::min(127.0, type)));
      }
      // The "pdg_mother" columns are PDG codes, not indices: parent stays -1
      event.particles.push_back(particle);
    }
  }

  LineReader fReader;
  Columns fColumns;
  GenRun fRun;
  std::map<Key, std::vector<GenEvent>> fPending;  ///< blocks without "end" line yet
  std::deque<GenEvent> fReady;                    ///< complete events
  int fNumber = 0;
  bool fFinished = true;
  bool fWarned = false;
};

}  // namespace mcconv

#endif  // McConv_SmashReader_h
