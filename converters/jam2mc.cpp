/**
 * jam2mc converts JAM2 phase-space files (phase.dat or phase.dat.gz)
 * into the McDst format.
 *
 * Example: jam2mc phase.dat.gz --config jam.inp
 *
 * See JamReader.h for details of the input format.
 */

// C++ headers
#include <iostream>

// Converter headers
#include "ConverterOptions.h"
#include "JamReader.h"
#include "McDstWriter.h"

//_________________
int main(int argc, char* argv[]) {
  try {
    const mcconv::ConverterOptions options = mcconv::parseOptions(argc, argv);
    if (options.help) {
      mcconv::printUsage("jam2mc", std::cout);
      return 0;
    }
    if (!options.table.empty()) std::cerr << "Note: --table is only used for UrQMD\n";
    if (options.config.empty()) {
      std::cerr << "Warning: no --config jam.inp: nuclei, momenta and impact parameter "
                   "range of the run header will be zero\n";
    }

    mcconv::JamReader reader(options.input, options.config);
    mcconv::convertEvents(reader, options, "JAM2 tree");
  } catch (const std::invalid_argument& error) {
    std::cerr << "Error: " << error.what() << "\n";
    mcconv::printUsage("jam2mc", std::cerr);
    return 1;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
