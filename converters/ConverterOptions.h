/**
 * \file ConverterOptions.h
 * \brief Command line of all converters (no ROOT needed)
 */

#ifndef McConv_ConverterOptions_h
#define McConv_ConverterOptions_h

// C++ headers
#include <ostream>
#include <stdexcept>
#include <string>

// POSIX: used to check that two names are not the same file
#include <sys/stat.h>

#include "LineReader.h"

namespace mcconv {

/// Options of a converter
struct ConverterOptions {
  std::string input;          ///< file of the event generator
  std::string output;         ///< mcDst.root file
  std::string config;         ///< configuration of the generator (optional)
  std::string table;          ///< particle code table (optional, UrQMD only)
  long maxEvents = -1;        ///< number of events to convert (-1: all)
  bool keepElastic = false;   ///< also store events without interactions
  bool help = false;          ///< only print the usage
};

//_________________
inline void printUsage(const std::string& program, std::ostream& out) {
  out << "Usage: " << program << " INPUT [NEVENTS] [options]\n"
      << "  INPUT            generator output (plain or .gz)\n"
      << "  NEVENTS          number of events to convert (default: all)\n"
      << "  -n N             the same as NEVENTS\n"
      << "  -o OUTPUT        output file (default: INPUT name with .mcDst.root)\n"
      << "  --config FILE    SMASH config.yaml or JAM jam.inp (for the run header)\n"
      << "  --table FILE     particle code table (UrQMD only)\n"
      << "  --keep-elastic   also store events without interactions\n"
      << "  -h, --help       this help\n";
}

//_________________
/// "dir/file.f14.gz" -> "dir/file.mcDst.root"
inline std::string defaultOutputName(const std::string& input) {
  auto endsWith = [](const std::string& s, const std::string& end) {
    return s.size() > end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
  };
  std::string name = input;
  if (endsWith(name, ".gz")) name.resize(name.size() - 3);
  for (const std::string extension : {".f13", ".f14", ".dat", ".oscar"}) {
    if (endsWith(name, extension)) {
      name.resize(name.size() - extension.size());
      break;
    }
  }
  return name + ".mcDst.root";
}

//_________________
/// True if both names describe the same existing file
inline bool sameFile(const std::string& a, const std::string& b) {
  if (a == b) return true;
  struct stat first, second;
  return stat(a.c_str(), &first) == 0 && stat(b.c_str(), &second) == 0 &&
         first.st_dev == second.st_dev && first.st_ino == second.st_ino;
}

//_________________
/// Analyse the command line. Throws std::invalid_argument if it is wrong
inline ConverterOptions parseOptions(int argc, const char* const* argv) {
  ConverterOptions options;
  bool haveNumber = false;
  auto setNumber = [&](const std::string& text) {
    if (haveNumber) throw std::invalid_argument("number of events is given twice");
    if (!parseInt(text.c_str(), options.maxEvents) || options.maxEvents < 0) {
      throw std::invalid_argument("bad number of events: " + text);
    }
    haveNumber = true;
  };

  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    // the value that follows an option
    auto value = [&]() {
      if (i + 1 >= argc) throw std::invalid_argument("missing value after " + argument);
      return std::string(argv[++i]);
    };
    if (argument == "-h" || argument == "--help") {
      options.help = true;
      return options;
    } else if (argument == "-n") {
      setNumber(value());
    } else if (argument == "-o") {
      options.output = value();
    } else if (argument == "--config") {
      options.config = value();
    } else if (argument == "--table") {
      options.table = value();
    } else if (argument == "--keep-elastic") {
      options.keepElastic = true;
    } else if (!argument.empty() && argument[0] == '-') {
      throw std::invalid_argument("unknown option " + argument);
    } else if (options.input.empty()) {
      options.input = argument;
    } else {
      setNumber(argument);
    }
  }
  if (options.input.empty()) throw std::invalid_argument("no input file");
  if (options.output.empty()) options.output = defaultOutputName(options.input);
  for (const std::string& other : {options.input, options.config, options.table}) {
    if (!other.empty() && sameFile(options.output, other)) {
      throw std::invalid_argument("the output file must not be an input file: " + other);
    }
  }
  return options;
}

}  // namespace mcconv

#endif  // McConv_ConverterOptions_h
