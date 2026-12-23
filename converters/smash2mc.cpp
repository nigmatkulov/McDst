/**
 * smash2mc converts SMASH OSCAR2013(Extended) particle lists (plain or .gz)
 * into the McDst format.
 *
 * Example: smash2mc particle_lists.oscar --config config.yaml
 *
 * See SmashReader.h for details of the input format.
 */

// C++ headers
#include <iostream>

// Converter headers
#include "ConverterOptions.h"
#include "SmashReader.h"
#include "McDstWriter.h"

//_________________
int main(int argc, char* argv[]) {
  try {
    const mcconv::ConverterOptions options = mcconv::parseOptions(argc, argv);
    if (options.help) {
      mcconv::printUsage("smash2mc", std::cout);
      return 0;
    }
    if (!options.table.empty()) std::cerr << "Note: --table is only used for UrQMD\n";
    if (options.config.empty()) {
      std::cerr << "Warning: no --config config.yaml: nuclei, momenta and impact parameter "
                   "range of the run header will be zero\n";
    }

    mcconv::SmashReader reader(options.input, options.config);
    mcconv::convertEvents(reader, options, "SMASH tree");
  } catch (const std::invalid_argument& error) {
    std::cerr << "Error: " << error.what() << "\n";
    mcconv::printUsage("smash2mc", std::cerr);
    return 1;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
