// McDst headers
#include "McPIDConverter.h"

// ROOT headers
#include "TROOT.h"
#include "TSystem.h"

// C++ headers
#include <fstream>
#include <sstream>
#include <vector>

McPIDConverter* McPIDConverter::fgInstance = nullptr;

//_________________
McPIDConverter::McPIDConverter() : TNamed("PIDConverter", "Any-to-PDG particle-ID converter") {
  if (fgInstance) {
    Warning("McPIDConverter", "object already instantiated");
  }
  else {
    fgInstance = this;
    gROOT->GetListOfSpecials()->Add(this);
  }
}

//_________________
Int_t McPIDConverter::pdgCode(const Int_t& pid, const EConvention& pidType) {
  // If convension is PDG then do nothing and return the code
  if (pidType == ePDG) {
    return pid;
  }

  // In all other cases one needs to read
  ConversionTableMap::const_iterator mIt = fConversionTables.find(pidType);

  /* Either pidType has been set to an unknown value or the conversion table
     for specified convention hasn't been loaded yet. Assume the latter and
     try to do so now; if we still cannot find the table afterwards then
     something is indeed wrong. */
  if ( mIt == fConversionTables.end() ) {
    loadConversionTable(pidType);
    mIt = fConversionTables.find(pidType);
    if ( mIt == fConversionTables.end() ) {
      Error("GetPDGCode",
            "PID conversion table not available for convention=%u",
            pidType);
      return 0;
    }
  }
  
  const std::map<Int_t, Int_t>& conversionTable = mIt->second;
  std::map<Int_t, Int_t>::const_iterator pidIt = conversionTable.find(pid);
  if ( pidIt == conversionTable.end() ) {
    // insert() returns "true" only the first time that we see this code.
    // An empty table (file not loaded) was already reported
    if ( !conversionTable.empty() && fWarnedCodes[pidType].insert(pid).second ) {
      Warning("GetPDGCode",
              "PDG code not found for convention=%u, pid=%d "
              "(reported only once)", pidType, pid);
    }
    return 0;
  }

  return pidIt->second;
}

//_________________
McPIDConverter* McPIDConverter::instance() {
  return (fgInstance) ? fgInstance : new McPIDConverter();
}

//_________________
std::string McPIDConverter::findTableFile(const std::string& fileName) {
  // Places to search, in the order of preference
  std::vector<std::string> directories;
  const char* mcdst = gSystem->Getenv("MCDST");   // nullptr if not set
  if ( mcdst ) directories.push_back(std::string(mcdst) + "/input");
#ifdef MCDST_INPUT_DIR
  directories.push_back(MCDST_INPUT_DIR);         // set by CMake or Makefile
#endif
#ifdef MCDST_INSTALL_INPUT_DIR
  directories.push_back(MCDST_INSTALL_INPUT_DIR); // used after installation
#endif

  for (const std::string& directory : directories) {
    const std::string path = directory + "/" + fileName;
    if ( std::ifstream(path).good() ) return path;
  }
  return "";
}

//_________________
void McPIDConverter::loadConversionTable(const EConvention& pidType) {
  std::string dataFileName;
  switch (pidType) {
  case (ePluto):
    dataFileName = "pluto_pdg.dat";
    break;
  case (eUrQMD):
    dataFileName = "urqmd_pdg.dat";
    break;
  case (eWerner):
    // VENUS, NEXUS, EPOS
    dataFileName = "werner_pdg.dat";
    break;
  case (eUrQMD40):
    dataFileName = "urqmd40_pdg.dat";
    break;
  default:
    Error("LoadConversionTable",
	  "I do not know where to find conversion table for convention=%u",
	  pidType);
    return;
  }

  // Create the (empty) table first: if the file cannot be read, the error is
  // printed once and not again for every particle
  std::map<Int_t, Int_t>& conversionTable = fConversionTables[pidType];

  const std::string fullFileName = findTableFile(dataFileName);
  if ( fullFileName.empty() ) {
    Error("LoadConversionTable",
          "Cannot find %s. Set the environment variable MCDST to the McDst "
          "directory", dataFileName.c_str());
    return;
  }

  std::ifstream fin(fullFileName);
  std::string line;
  int lineNumber = 0;
  while ( std::getline(fin, line) ) {
    ++lineNumber;
    // Cut the comment
    const std::string text = line.substr(0, line.find('#'));
    // Skip lines that are empty or contain only spaces
    if ( text.find_first_not_of(" \t\r") == std::string::npos ) continue;

    std::istringstream fields(text);
    Int_t localPid = 0;
    Int_t pdgPid = 0;
    std::string extra;
    if ( !(fields >> localPid >> pdgPid) || (fields >> extra) ) {
      Warning("LoadConversionTable", "Malformed line %d in %s: \"%s\"",
              lineNumber, fullFileName.c_str(), line.c_str());
      continue;
    }
    conversionTable[localPid] = pdgPid;
  }
}
