/**
 * \brief Helper macros for analyzing filename.mcDst.root files using analyseMcDst.C
 *
 *  This macros takes inFileName argument with a femtoDst.root file
 *  or with a list of files (name.lis or name.list). It loads pre-compiled
 *  libMcDst (from ../build or ..), compiles and executes the
 *  analyseMcDst.C macro with passing inFileName to it, and
 *  cleans up the directory from the compilation products at the end.
 *
 *  Some details:
 *    inFileName - is a name of name.mcDst.root file or a name
 *                 of a name.lis(t) files that contains a list of
 *                 name1.mcDst.root files.
 *    NOTE: inFileName should contain either /absolutePath/inFileName
 *          or /relative2currentDir/inFileName
 *  It is assumed that analyseMcDst.C is placed in the same
 *  directory where the runProcessing.C is stored.
 */

// ROOT headers
#include "TROOT.h"
#include "TSystem.h"
#include "TString.h"
#include "TInterpreter.h"
#include "TError.h"

//_________________
void runProcessing(const Char_t *inFileName = "../data/filename.mcDst.root",
                   const Char_t *oFileName = "oTest.root") {
  // Headers for the interpreter and for the compiler (ACLiC, the "+" below).
  // Run ROOT from the macros directory
  gInterpreter->AddIncludePath("../include");
  gSystem->AddIncludePath("-I../include");
  // The library is in ../build (CMake) or in .. (Makefile)
  gSystem->AddDynamicPath("../build");
  gSystem->AddDynamicPath("..");
  if ( gSystem->Load("libEG") < 0 || gSystem->Load("libMcDst") < 0 ) {
    Error("runProcessing", "Cannot load libMcDst. Build McDst first");
    return;
  }
  TString str;
  str = ".x analyseMcDst.C+(\"";
  str += inFileName;
  str += "\",\"";
  str += oFileName;
  str += "\")";
  gROOT->ProcessLine( str.Data() );
  // Remove only the files that ACLiC made for analyseMcDst.C.
  // Comment these lines out if you run several jobs at the same time
  gSystem->Unlink("analyseMcDst_C.so");
  gSystem->Unlink("analyseMcDst_C.d");
  gSystem->Unlink("analyseMcDst_C_ACLiC_dict_rdict.pcm");
}
