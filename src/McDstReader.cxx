//
// Allows to read mcDst file or a list of mcDst files
//

// C++ headers
#include <algorithm>
#include <cstring>
#include <string>
#include <iostream>
#include <fstream>
#include <memory>

// McDst headers
#include "McDst.h"
#include "McDstReader.h"
#include "McEvent.h"
#include "McParticle.h"
#include "McRun.h"
#include "McArrays.h"

// ROOT headers
#include "TBranch.h"
#include "TChainElement.h"
#include "TDirectory.h"
#include "TObjArray.h"
#include "TRegexp.h"

namespace {
  // Size of the read cache (bytes)
  const Long64_t kCacheSize = 50 * 1000 * 1000;

  //_________________
  // Remove spaces, tabs and Windows line ends from both sides
  std::string trim(const std::string& line) {
    const char* blanks = " \t\r\n";
    const std::size_t first = line.find_first_not_of(blanks);
    if ( first == std::string::npos ) return "";
    const std::size_t last = line.find_last_not_of(blanks);
    return line.substr(first, last - first + 1);
  }
}

//_________________
McDstReader::McDstReader(const Char_t* inFileName) :
  mMcDst(new McDst()), mMcRun(nullptr), mChain(nullptr), mTree(nullptr),
  mMcArrays{}, mStatusArrays{} {
  // Constructor
  streamerOff();
  createArrays();
  std::fill_n(mStatusArrays, McArrays::NAllMcArrays, 1);
  mInputFileName = inFileName;
}

//_________________
McDstReader::~McDstReader() {
  // Destructor. The chain goes first: it holds the addresses of the arrays
  Finish();

  // Reset the static pointers only if they still point to our arrays
  // (another reader may have set its own)
  if( McDst::mcArray(McArrays::Event) == mMcArrays[McArrays::Event] ) {
    McDst::unset();
  }
  for(Int_t iArr=0; iArr<McArrays::NAllMcArrays; iArr++) {
    delete mMcArrays[iArr];
  }
  delete mMcRun;
  delete mMcDst;
}

//_________________
void McDstReader::clearArrays() {
  // Clear arrays
  for(Int_t iArr=0; iArr<McArrays::NAllMcArrays; iArr++) {
    mMcArrays[iArr]->Clear();
  }
}

//_________________
void McDstReader::setStatus(const Char_t *branchNameRegex, Int_t enable) {
  // Set branch status
  if(strncmp(branchNameRegex, "Mc", 2) == 0) {
    // Ignore first "Mc"
    branchNameRegex += 2;
  }

  TRegexp re(branchNameRegex, 1);
  for(Int_t iArr=0; iArr<McArrays::NAllMcArrays; iArr++) {
    Ssiz_t len;
    if(re.Index(McArrays::mcArrayNames[iArr], &len) < 0) continue;
    std::cout << "McDstReader::setStatus " << enable
	      << " to " << McArrays::mcArrayNames[iArr] << std::endl;
    mStatusArrays[iArr] = enable;
  }

  setBranchAddresses(mChain);
}

//_________________
void McDstReader::setBranchAddresses(TChain *chain) {
  // Set addresses of branches listed in mcArrays.
  // Nothing to do before Init() or if no file was found
  if (!chain || chain->GetListOfFiles()->GetEntries() == 0) return;

  chain->SetBranchStatus("*", 0);
  for (Int_t i = 0; i < McArrays::NAllMcArrays; ++i) {
    if (mStatusArrays[i] == 0) continue;
    const char* bname = McArrays::mcArrayNames[i];
    if (!chain->GetBranch(bname)) {
      std::cout << "[WARNING] setBranchAddress: Branch name " << bname
                << " does not exist!" << std::endl;
      continue;
    }
    // "Event*" enables the branch and all its sub-branches (Event.fB, ...)
    const TString pattern = TString(bname) + "*";
    chain->SetBranchStatus(pattern, 1);
    // A negative value means that the address could not be set
    if (chain->SetBranchAddress(bname, mMcArrays + i) < 0) {
      std::cout << "[ERROR] setBranchAddress: cannot set address of branch "
                << bname << std::endl;
    }
  }
  mTree = chain->GetTree();
  setupCache();
}

//_________________
void McDstReader::setupCache() {
  // The cache reads many events with one disk access. Start with an empty one
  // each time, so that disabled branches are not kept in it
  mChain->SetCacheSize(0);
  mChain->SetCacheSize(kCacheSize);
  for (Int_t i = 0; i < McArrays::NAllMcArrays; ++i) {
    if (mStatusArrays[i] == 0) continue;
    // kTRUE: add the sub-branches too
    mChain->AddBranchToCache(McArrays::mcArrayNames[i], kTRUE);
  }
  mChain->StopCacheLearningPhase();
}

//_________________
void McDstReader::streamerOff() {
  McEvent::Class()->IgnoreTObjectStreamer();
  McParticle::Class()->IgnoreTObjectStreamer();
}

//_________________
void McDstReader::createArrays() {
  // Create arrays
  for(Int_t iArr=0; iArr<McArrays::NAllMcArrays; iArr++) {
    mMcArrays[iArr] = new TClonesArray(McArrays::mcArrayTypes[iArr],
				       McArrays::mcArraySizes[iArr]);
  }
  mMcDst->set(mMcArrays);
}

//_________________
void McDstReader::Finish() {
  // Close the files. The run information and the last event stay available
  delete mChain;
  mChain = nullptr;
  mTree = nullptr;
}

//_________________
bool McDstReader::addFile(const TString& fileName) {
  // Check the file before adding it to the chain.
  // TContext restores the current ROOT directory when we leave the method
  TDirectory::TContext context;
  std::unique_ptr<TFile> file(TFile::Open(fileName.Data()));
  if ( !file || file->IsZombie() || !file->GetKey("McDst") ) {
    std::cout << "[WARNING] Not a readable McDst file, skipped: "
              << fileName << std::endl;
    return false;
  }
  mChain->Add(fileName.Data());
  return true;
}

//_________________
void McDstReader::addFilesFromList(const TString& listName) {
  // Read a text file with one file name per line
  std::ifstream inputStream( listName.Data() );
  if ( !inputStream ) {
    std::cout << "[ERROR] Cannot open list file " << listName << std::endl;
    return;
  }

  Int_t nFiles = 0;
  std::string line;
  while ( std::getline(inputStream, line) ) {
    const std::string fileName = trim(line);
    if ( fileName.empty() || fileName[0] == '#' ) continue;
    if ( addFile(fileName.c_str()) ) {
      std::cout << " Read in mcDst file " << fileName << std::endl;
      ++nFiles;
    }
  }

  if ( nFiles == 0 ) {
    std::cout << "[ERROR] No good files in the list " << listName << std::endl;
  }
  else {
    std::cout << " Total " << nFiles << " files have been read in. " << std::endl;
  }
}

//_________________
void McDstReader::readRun() {
  // All files of a chain are expected to describe the same run,
  // therefore the run information of the first file is taken
  delete mMcRun;
  mMcRun = nullptr;

  TChainElement* first =
    (TChainElement*)mChain->GetListOfFiles()->At(0);
  if ( !first ) return;

  TDirectory::TContext context;
  std::unique_ptr<TFile> file(TFile::Open(first->GetTitle()));
  if ( file && !file->IsZombie() ) {
    // Get() creates a new object that we own
    mMcRun = file->Get<McRun>("run");
  }
  if ( !mMcRun ) {
    std::cout << "[WARNING] No run information (object \"run\") in "
              << first->GetTitle() << ". run() returns nullptr" << std::endl;
  }
}

//_________________
void McDstReader::Init() {
  // McDst initialization. A second call starts from the beginning
  Finish();
  mChain = new TChain("McDst");

  const TString name = mInputFileName;
  if ( name.EndsWith(".list") || name.EndsWith(".lis") ) {
    addFilesFromList(name);
  }
  else if ( name.EndsWith(".root") ) {
    // A name with wildcards (dir/*.root) is expanded by TChain itself
    if ( name.First('*') >= 0 || name.First('?') >= 0 ) {
      mChain->Add(name.Data());
    }
    else {
      addFile(name);
    }
  }
  else {
    std::cout << "[ERROR] The input name must end with .root, .list or .lis: "
              << name << std::endl;
  }

  mMcDst->set(mMcArrays);
  if ( mChain->GetListOfFiles()->GetEntries() == 0 ) {
    std::cout << "[ERROR] No input files: there is nothing to read" << std::endl;
    return;
  }
  setBranchAddresses(mChain);
  readRun();
}

//_________________
Bool_t McDstReader::loadEntry(Long64_t iEntry) {
  // Read McDst entry
  if ( !mChain || mChain->GetListOfFiles()->GetEntries() == 0 ) {
    std::cout << "[WARNING] No input files. Did you call Init()?" << std::endl;
    return kFALSE;
  }
  if ( iEntry < 0 || iEntry >= mChain->GetEntries() ) {
    return kFALSE;
  }

  // Remove the previous event; disabled branches stay empty
  clearArrays();
  mMcDst->set(mMcArrays);

  // LoadTree() opens the file that contains the entry. GetEntry() returns the
  // number of bytes: it may be 0 (all branches disabled), negative is an error
  if ( mChain->LoadTree(iEntry) < 0 || mChain->GetEntry(iEntry) < 0 ) {
    std::cout << "[ERROR] Cannot read entry " << iEntry << std::endl;
    return kFALSE;
  }
  mTree = mChain->GetTree();
  return kTRUE;
}
