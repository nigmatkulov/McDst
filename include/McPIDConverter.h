/**
 * \class McPIDConverter
 * \brief Converts particle PID code from generator to the PDG standard code
 *
 * The class allows a conversion of the particle PID from the
 * generator encoding to the PDG ones.
 *
 * The conversion tables are text files with two numbers per line (generator
 * code, PDG code); everything after '#' is a comment. They are searched in
 * $MCDST/input, then in the input directory known when McDst was compiled.
 */

#ifndef McPIDConverter_h
#define McPIDConverter_h

// C++ headers
#include <map>
#include <set>
#include <string>

// ROOT headers
#include "TNamed.h"

//_________________
class McPIDConverter : public TNamed {

 public:

  /// Generator PID table indices (enumeration: PDG=-1, Pluto=0, UrQMD 3.4=1,
  /// Werner(VENUS, NEXUS, EPOS)=2, UrQMD 4.0=3).
  /// New conventions must be added at the end
  typedef enum {
    ePDG = -1,
    ePluto,
    eUrQMD,
    eWerner,
    eUrQMD40
  } EConvention;

  /// Default constructor
  McPIDConverter();
  /// Return particle PDG code, or 0 if the code is unknown (a warning is
  /// printed once for each unknown code)
  Int_t pdgCode(const Int_t& pid, const EConvention& pidType);
  /// Return a pointer to the instance
  static McPIDConverter* instance();

 private:

  // We should use 'EConvention' as the map key type, however this confused rootcint.
  // For the time being use UInt_t instead, hopefully fix this later (FIXME).
  typedef std::map<UInt_t, std::map<Int_t, Int_t> > ConversionTableMap;

  /// Load table to decode
  void loadConversionTable(const EConvention& pidType);
  /// Full path of a table file, or an empty string if it is not found
  static std::string findTableFile(const std::string& fileName);

  /// Conversion table map
  ConversionTableMap fConversionTables;
  /// Unknown codes that were already reported (not written to files)
  std::map<UInt_t, std::set<Int_t> > fWarnedCodes; //!
  /// Instance of the McPIDConverter which can be achieved at any time
  static McPIDConverter* fgInstance;

  ClassDef(McPIDConverter, 0);
  
};

#endif // #define McPIDConverter_h
