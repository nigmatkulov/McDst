/**
 * urqmd40_2mc converts UrQMD 4.x (4.0) output files (ftn13 or ftn14, plain or .gz) into
 * the McDst format.
 *
 * Example: urqmd40_2mc test.f14 1000        (creates test.mcDst.root)
 *
 * See UrqmdReader.h for the input format. ftn14 time steps are stored as
 * separate tree entries. For ftn13 the freeze-out coordinates are used.
 * UrQMD 3.4 files have other particle codes: use urqmd2mc for them.
 */

// C++ headers
#include <iostream>

// Converter headers
#include "ConverterOptions.h"
#include "McDstWriter.h"
#include "PdgTable.h"
#include "UrqmdReader.h"

//_________________
int main(int argc, char* argv[]) {
  try {
    const mcconv::ConverterOptions options = mcconv::parseOptions(argc, argv);
    if (options.help) {
      mcconv::printUsage("urqmd40_2mc", std::cout);
      return 0;
    }
    if (!options.config.empty()) std::cerr << "Note: --config is not used for UrQMD\n";

    mcconv::PdgTable table(mcconv::PdgTable::find(options.table, "urqmd40_pdg.dat"));
    mcconv::UrqmdReader reader(options.input, 4, table);
    mcconv::convertEvents(reader, options, "UrQMD tree");

    std::cout << "Particles with unknown codes: " << table.nUnknown() << std::endl;
    table.printUnknown(std::cerr);
  } catch (const std::invalid_argument& error) {
    std::cerr << "Error: " << error.what() << "\n";
    mcconv::printUsage("urqmd40_2mc", std::cerr);
    return 1;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
  return 0;
}
