/**
 * \class McDstReader
 * \brief Allows to read mcDst file or a list of files
 *
 * This class allows to read mcDst.root file or a list of files
 * that contain mcDst and sets up pointers to the mcDst, and
 * certain TClonesArrays that keep Event, Particle, etc...
 * One can also turn on or off certain branches using the
 * setStatus method.
 *
 * Typical use:
 * \code
 *   McDstReader reader("files.list");
 *   reader.Init();
 *   for (Long64_t i = 0; i < reader.chain()->GetEntries(); ++i) {
 *     if (!reader.loadEntry(i)) break;
 *     McEvent* event = reader.mcDst()->event();
 *   }
 * \endcode
 *
 * The reader owns the data arrays: pointers to events and particles are valid
 * only while the reader exists. McDst has static (shared) pointers to the
 * arrays, therefore with two readers McDst shows the data of the reader that
 * called loadEntry() or Init() last.
 */

#ifndef McDstReader_h
#define McDstReader_h

// ROOT headers
#include "TChain.h"
#include "TTree.h"
#include "TFile.h"
#include "TString.h"
#include "TClonesArray.h"

// McDst headers
#include "McDst.h"
#include "McRun.h"
#include "McArrays.h"

//_________________
class McDstReader : public TObject {

 public:
  /// Constructor that takes either a .root file or a file that contains a
  /// list of .root files (the name ends with .list or .lis). In a list file
  /// empty lines and lines that start with '#' are ignored
  McDstReader(const Char_t* inFileName);
  /// Destructor
  virtual ~McDstReader();
  /// Copying is not allowed: the reader owns its chain and arrays
  McDstReader(const McDstReader&) = delete;
  McDstReader& operator=(const McDstReader&) = delete;

  /// Return a pointer to mcDst
  McDst *mcDst() { return mMcDst; }
  /// Return pointer to the chain of files (nullptr before Init())
  TChain *chain() { return mChain; }
  /// Return pointer to the current TTree (nullptr if there is no input)
  TTree *tree() { return mTree; }
  /// Return the run information of the first file, or nullptr if that file
  /// has none. The object belongs to the reader
  McRun *run() const { return mMcRun; }

  /// Enable (1) or disable (0) the branches that match a wildcard,
  /// for example "Event", "Particle" or "*"
  void setStatus(const Char_t* branchNameRegex, Int_t enable);

  /// Open the input files. Call it before loadEntry()
  void Init();
  /// Read the event number iEntry (from 0) of the chain.
  /// Returns kFALSE if there is no such event or it cannot be read
  Bool_t loadEntry(Long64_t iEntry);
  /// Close files and finilize
  void Finish();

 private:

  /// Name of the inputfile (or of the inputfiles.list)
  TString mInputFileName;

  /// Turn off streamers
  void streamerOff();

  /// Create TClonesArray of McDst classes and set them to uDst
  void createArrays();
  /// Clear all TClonesArrays with McDst classes
  void clearArrays();
  /// Set adresses of mcArrays and their statuses (enable/disable) to chain
  void setBranchAddresses(TChain *chain);
  /// Put only the enabled branches into the read cache (TTreeCache)
  void setupCache();
  /// Add the files written in a list file to the chain
  void addFilesFromList(const TString& listName);
  /// Add one file to the chain if it is a readable McDst file
  bool addFile(const TString& fileName);
  /// Read the "run" object from the first file of the chain
  void readRun();

  /// Pointer to the input/output McDst structure
  McDst *mMcDst;
  /// Pointer to the Run information (owned)
  McRun *mMcRun;
  /// Pointer to the chain (owned)
  TChain *mChain;
  /// Pointer to the current tree (belongs to the chain)
  TTree *mTree;

  /// Pointer to the TClonesArray with the data (owned)
  TClonesArray *mMcArrays[McArrays::NAllMcArrays];
  /// Status of the TClonesArray
  Char_t mStatusArrays[McArrays::NAllMcArrays];

  ClassDef(McDstReader, 0)
};

#endif // McDstReader_h
