/**
 * \file test_mcdst.cpp
 * \brief Tests of the McDst classes (needs ROOT and the McDst library)
 *
 *   test_mcdst                                  run all tests; small files are
 *                                               written in the current directory
 *   test_mcdst --count FILE                     print "nEvents entries"
 *   test_mcdst --sums FILE                      print sums over the particles of
 *                                               each entry, to compare them with
 *                                               the output of the generator
 *   test_mcdst --check-merged FILE NEV ENTRIES  check the numbers of a file
 */

// C++ headers
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

// ROOT headers
#include "TBufferFile.h"
#include "TClonesArray.h"
#include "TDatabasePDG.h"
#include "TError.h"
#include "TFile.h"
#include "THashList.h"
#include "TList.h"
#include "TParticlePDG.h"
#include "TSystem.h"
#include "TTree.h"

// McDst headers
#include "McArrays.h"
#include "McDst.h"
#include "McDstReader.h"
#include "McEvent.h"
#include "McPIDConverter.h"
#include "McParticle.h"
#include "McRun.h"
#include "McUtils.h"

/// Count a failure and say where it happened; the other tests continue
#define CHECK(condition)                                                \
  do {                                                                  \
    if (!(condition)) {                                                 \
      std::cout << "FAILED " << __FILE__ << ":" << __LINE__ << ": "     \
                << #condition << std::endl;                             \
      ++gFailures;                                                      \
    }                                                                   \
  } while (false)

namespace {

int gFailures = 0;    // number of failed checks
int gRootErrors = 0;  // number of error messages printed by ROOT

//_________________
void countRootErrors(int level, Bool_t abort, const char* location, const char* message) {
  if (level >= kError) ++gRootErrors;
  DefaultErrorHandler(level, abort, location, message);
}

//
// Helpers that write numbers in the byte order of ROOT files (big-endian)
//
using Bytes = std::vector<char>;

void putByte(Bytes& out, unsigned value) { out.push_back(static_cast<char>(value & 0xff)); }
void putShort(Bytes& out, unsigned value) { putByte(out, value >> 8); putByte(out, value); }
void putInt(Bytes& out, UInt_t value) { putShort(out, value >> 16); putShort(out, value & 0xffff); }
void putFloat(Bytes& out, float value) {
  UInt_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  putInt(out, bits);
}
/// A TString: one byte with the length; if it is 255 or more, the byte 255
/// followed by the length in 4 bytes
void putString(Bytes& out, const std::string& text) {
  if (text.size() < 255) {
    putByte(out, static_cast<unsigned>(text.size()));
  } else {
    putByte(out, 255);
    putInt(out, static_cast<UInt_t>(text.size()));
  }
  out.insert(out.end(), text.begin(), text.end());
}
/// Byte count (with its marker bit) + content
void putBlock(Bytes& out, const Bytes& content) {
  putInt(out, static_cast<UInt_t>(content.size()) | 0x40000000u);
  out.insert(out.end(), content.begin(), content.end());
}

/// Values of the test run header
const char* const kGenerator = "TestGenerator 1.0";
const std::string kLongComment(300, 'c');

McRun makeRun(int nEvents = 1234) {
  return McRun(kGenerator, kLongComment.c_str(), 197, 79, 12.5, 208, 82, 0.,
               0.5, 7.5, 1, -1.5, 1.5, 685., nEvents);
}

/// The bytes of makeRun() in the layout of the old files, built by hand
Bytes oldLayout(bool withTObject) {
  Bytes named;
  putShort(named, 1);                 // version of TNamed
  if (withTObject) {
    putShort(named, 1);               // version of TObject
    putInt(named, 0);                 // fUniqueID
    putInt(named, 0x02000000);        // fBits (kNotDeleted)
  }
  putString(named, "run");
  putString(named, "Run Header");

  Bytes run;
  putShort(run, 1);                   // version of McRun
  putBlock(run, named);
  putString(run, kGenerator);
  putString(run, kLongComment);
  putString(run, "");                 // decayer
  putShort(run, 197);                 // projectile A, Z, momentum
  putShort(run, 79);
  putFloat(run, 12.5f);
  putShort(run, 208);                 // target A, Z, momentum
  putShort(run, 82);
  putFloat(run, 0.f);
  putFloat(run, 0.5f);                // bMin, bMax, weighting
  putFloat(run, 7.5f);
  putByte(run, 1);
  putFloat(run, -1.5f);               // phiMin, phiMax, cross section
  putFloat(run, 1.5f);
  putFloat(run, 685.f);
  putInt(run, 1234);                  // number of events

  Bytes all;
  putBlock(all, run);
  return all;
}

//_________________
void checkRunContent(const McRun& run) {
  TString generator, comment, decayer;
  run.generator(generator);
  run.comment(comment);
  run.decayer(decayer);
  CHECK(std::string(run.GetName()) == "run");
  CHECK(std::string(run.GetTitle()) == "Run Header");
  CHECK(generator == kGenerator);
  CHECK(comment == kLongComment.c_str());
  CHECK(decayer == "");
  CHECK(run.aProj() == 197 && run.zProj() == 79 && run.pProj() == 12.5);
  CHECK(run.aTarg() == 208 && run.zTarg() == 82 && run.pTarg() == 0.);
  CHECK(run.bMin() == 0.5 && run.bMax() == 7.5 && run.bWeight() == 1);
  CHECK(run.phiMin() == -1.5 && run.phiMax() == 1.5 && run.xSection() == 685.);
  CHECK(run.nEvents() == 1234);
}

//_________________
/// Read a McRun from a byte sequence
void readRunFrom(const Bytes& bytes) {
  Bytes copy = bytes;
  TBufferFile buffer(TBuffer::kRead, static_cast<Int_t>(copy.size()), copy.data(), kFALSE);
  McRun run;
  const int errorsBefore = gRootErrors;
  run.Streamer(buffer);
  CHECK(gRootErrors == errorsBefore);
  CHECK(buffer.Length() == static_cast<Int_t>(copy.size()));
  checkRunContent(run);
}

//_________________
void testRunStreamer() {
  McRun original = makeRun();
  TBufferFile written(TBuffer::kWrite);
  original.Streamer(written);
  const Bytes bytes(written.Buffer(), written.Buffer() + written.Length());

  readRunFrom(bytes);              // round trip
  readRunFrom(oldLayout(false));   // files of the old converters
  readRunFrom(oldLayout(true));    // files with the TObject part
  CHECK(bytes == oldLayout(false));
}

//_________________
void testRunMerge() {
  McRun first = makeRun(10);
  McRun second = makeRun(20);
  CHECK(first.differences(second) == "");
  TList list;
  list.Add(&second);
  CHECK(first.Merge(&list) == 30);
  CHECK(first.nEvents() == 30);

  McRun other = makeRun(5);
  other.setPProj(30.);
  CHECK(first.differences(other).Contains("projectile momentum"));
  TList otherList;
  otherList.Add(&other);
  CHECK(first.Merge(&otherList) == 35);   // merged, with a warning
  CHECK(first.pProj() == 12.5);           // parameters of the first run are kept
}

//_________________
/// Write a small McDst file. Event number "n" has n+1 particles
void writeFile(const char* fileName, int firstEvent, int nEvents) {
  McEvent::Class()->IgnoreTObjectStreamer();
  McParticle::Class()->IgnoreTObjectStreamer();

  TFile file(fileName, "RECREATE");
  TTree* tree = new TTree("McDst", "test tree");   // owned by the file
  TClonesArray* arrays[McArrays::NAllMcArrays];
  for (int i = 0; i < McArrays::NAllMcArrays; ++i) {
    arrays[i] = new TClonesArray(McArrays::mcArrayTypes[i], McArrays::mcArraySizes[i]);
    tree->Branch(McArrays::mcArrayNames[i], &arrays[i], 65536, 99);
  }

  for (int iEvent = firstEvent; iEvent < firstEvent + nEvents; ++iEvent) {
    for (int i = 0; i < McArrays::NAllMcArrays; ++i) arrays[i]->Clear();
    McEvent* event = static_cast<McEvent*>(arrays[McArrays::Event]->ConstructedAt(0));
    event->setEventNr(iEvent);
    int children[2] = {-1, -1};
    for (int i = 0; i < iEvent + 1; ++i) {
      new ((*arrays[McArrays::Particle])[i])
        McParticle(i, 211, 0, -1, -1, -1, -1, children,
                   0.1, 0.2, 0.3, 0.5, 1., 2., 3., 4.);
    }
    tree->Fill();
  }

  McRun run = makeRun(nEvents);
  run.Write();
  file.Write();
  file.Close();
  for (int i = 0; i < McArrays::NAllMcArrays; ++i) delete arrays[i];
}

//_________________
void testReader() {
  writeFile("test_a.mcDst.root", 1, 2);   // events 1, 2
  writeFile("test_b.mcDst.root", 3, 2);   // events 3, 4

  {
    McDstReader reader("test_a.mcDst.root");
    reader.Init();
    CHECK(reader.run() != nullptr);
    if (reader.run()) CHECK(reader.run()->nEvents() == 2);

    // The entry number must be respected, in any order
    CHECK(reader.loadEntry(1));
    CHECK(McDst::event() && McDst::event()->eventNr() == 2);
    CHECK(McDst::numberOfParticles() == 3);
    CHECK(reader.loadEntry(0));
    CHECK(McDst::event() && McDst::event()->eventNr() == 1);
    CHECK(McDst::numberOfParticles() == 2);
    CHECK(!reader.loadEntry(2));
    CHECK(!reader.loadEntry(-1));

    reader.setStatus("Particle", 0);
    CHECK(reader.loadEntry(1));
    CHECK(McDst::event() && McDst::event()->eventNr() == 2);
    CHECK(McDst::numberOfParticles() == 0);

    reader.setStatus("*", 0);              // nothing is read, but no error
    CHECK(reader.loadEntry(0));

    reader.setStatus("*", 1);
    CHECK(reader.loadEntry(1));
    CHECK(McDst::numberOfParticles() == 3);
  }
  // The reader is gone: McDst must be safe to use
  CHECK(McDst::event() == nullptr);
  CHECK(McDst::particle(0) == nullptr);
  CHECK(McDst::numberOfParticles() == 0);

  // A list file in a directory whose name contains ".list", with comments,
  // empty lines, spaces and a Windows line end
  gSystem->mkdir("my.list.d", kTRUE);
  {
    std::ofstream list("my.list.d/files.list");
    list << "# a comment\n\n  test_a.mcDst.root  \r\ntest_b.mcDst.root\n";
  }
  {
    McDstReader reader("my.list.d/files.list");
    reader.Init();
    CHECK(reader.chain()->GetEntries() == 4);
    CHECK(reader.loadEntry(2));
    CHECK(McDst::event() && McDst::event()->eventNr() == 3);
    CHECK(McDst::numberOfParticles() == 4);
    CHECK(reader.run() != nullptr);
  }
  writeFile("my.list.d/inside.mcDst.root", 1, 1);
  {
    McDstReader reader("my.list.d/inside.mcDst.root");
    reader.Init();
    CHECK(reader.loadEntry(0));
  }

  // Missing input must give messages, not a crash
  McDstReader missing("does_not_exist.list");
  missing.Init();
  CHECK(!missing.loadEntry(0));
  CHECK(missing.run() == nullptr);
  CHECK(missing.tree() == nullptr);
}

//_________________
void testCharge() {
  CHECK(McUtils::chargeFromPdg(211) == 1);
  CHECK(McUtils::chargeFromPdg(-321) == -1);
  CHECK(McUtils::chargeFromPdg(2212) == 1);
  CHECK(McUtils::chargeFromPdg(3334) == -1);
  CHECK(McUtils::chargeFromPdg(130) == 0);
  CHECK(McUtils::chargeFromPdg(310) == 0);
  CHECK(McUtils::chargeFromPdg(11) == -1);
  CHECK(McUtils::chargeFromPdg(-13) == 1);
  CHECK(McUtils::chargeFromPdg(24) == 1);
  CHECK(McUtils::chargeFromPdg(2) == 0);      // quark: not an integer charge
  CHECK(McUtils::chargeFromPdg(2101) == 0);   // diquark
  CHECK(McUtils::chargeFromPdg(9902214) == 1);
  CHECK(McUtils::chargeFromPdg(9010221) == 0);
  CHECK(McUtils::chargeFromPdg(203312) == -1);
  CHECK(McUtils::chargeFromPdg(202112) == 0);
  CHECK(McUtils::chargeFromPdg(202212) == 1);
  CHECK(McUtils::chargeFromPdg(222226) == 2);
  CHECK(McUtils::chargeFromPdg(1000020040) == 2);
  CHECK(McUtils::chargeFromPdg(-1000791970) == -79);

  // Compare with ROOT's particle table for all mesons and baryons in it.
  // If ROOT has a wrong entry, add its code here WITH THE REASON
  const std::set<int> exceptions = {};
  TDatabasePDG* database = TDatabasePDG::Instance();
  database->GetParticle(2212);   // makes ROOT read its table
  int nChecked = 0;
  for (TObject* object : *database->ParticleList()) {
    const TParticlePDG* particle = static_cast<const TParticlePDG*>(object);
    const int code = particle->PdgCode();
    const TString type = particle->ParticleClass();
    if (std::abs(code) <= 100 || std::abs(code) >= 1000000000) continue;
    if (!type.Contains("Meson") && !type.Contains("Baryon")) continue;
    // Diquarks (for example 4301) have the digit 0 at the place of the third
    // quark. ROOT calls some of them baryons, but they are not hadrons and
    // their charge is not an integer number of e
    if ((std::abs(code) / 10) % 10 == 0) continue;
    if (exceptions.count(code)) {
      std::cout << "documented exception skipped: " << code << std::endl;
      continue;
    }
    ++nChecked;
    const int rootCharge = static_cast<int>(std::lround(particle->Charge()));
    if (rootCharge != 3 * McUtils::chargeFromPdg(code)) {
      std::cout << "charge differs for " << code << " (" << particle->GetName()
                << "): ROOT " << rootCharge << "/3, digits "
                << McUtils::chargeFromPdg(code) << std::endl;
      ++gFailures;
    }
  }
  std::cout << "compared the charge of " << nChecked << " hadrons with ROOT" << std::endl;
  CHECK(nChecked > 100);
}

//_________________
void testParticleAndEvent() {
  McParticle known;
  known.setPdg(211);
  CHECK(known.isKnownToRoot());
  CHECK(known.charge() == 3);
  CHECK(known.electricCharge() == 1);

  // A code that ROOT does not know
  McParticle unknown;
  unknown.setPdg(9902214);
  unknown.setMomentum(0.1, 0.2, 0.3, 2.5);
  CHECK(!unknown.isKnownToRoot());
  CHECK(unknown.charge() == 3);
  CHECK(unknown.pdgMass() == -999.);
  CHECK(unknown.pdgEnergy() == unknown.energy());

  // Index helpers
  McParticle particle;
  particle.setParent(-1);
  particle.setMate(-1);
  particle.setFirstChild(-1);
  CHECK(!particle.hasParent() && !particle.hasChildren());
  CHECK(particle.parent() == McParticle::kNoIndex);
  particle.setParent(3);
  particle.setMate(0);
  particle.setFirstChild(7);
  CHECK(particle.hasParent() && particle.hasChildren());

  // Comparison: zeros are equal to zeros, the energy is compared
  McParticle a, b;
  CHECK(a == b);
  a.setMomentum(0., 0., 1., 2.);
  b.setMomentum(0., 0., 1., 2.);
  CHECK(a == b);
  b.setE(3.);
  CHECK(!(a == b));

  McEvent event;
  event.setNcoll(100000);
  event.setNpart(394);
  CHECK(event.ncoll() == 32767);
  CHECK(event.npart() == 394);
}

//_________________
void testPidConverter() {
  McPIDConverter* converter = McPIDConverter::instance();
  CHECK(converter->pdgCode(3001, McPIDConverter::eUrQMD) == 2212);
  CHECK(converter->pdgCode(3001, McPIDConverter::eUrQMD40) == 2212);
  CHECK(converter->pdgCode(2027, McPIDConverter::eUrQMD) == 3122);
  CHECK(converter->pdgCode(2041, McPIDConverter::eUrQMD40) == 3122);
  CHECK(converter->pdgCode(2212, McPIDConverter::ePDG) == 2212);
  CHECK(converter->pdgCode(999999, McPIDConverter::eUrQMD) == 0);
  CHECK(converter->pdgCode(999999, McPIDConverter::eUrQMD) == 0);  // no 2nd warning
}

//_________________
/// Read the number of events (from "run") and of tree entries of a file
bool countFile(const char* fileName, Long64_t& nEvents, Long64_t& nEntries) {
  std::unique_ptr<TFile> file(TFile::Open(fileName));
  if (!file || file->IsZombie()) return false;
  std::unique_ptr<McRun> run(file->Get<McRun>("run"));
  TTree* tree = file->Get<TTree>("McDst");
  if (!run || !tree) return false;
  nEvents = run->nEvents();
  nEntries = tree->GetEntries();
  return true;
}

}  // namespace

//_________________
/// Print one line per entry: event number, step, number of particles, impact
/// parameter, sums of px, py, pz, E (GeV), x, y, z, t (fm), charge (e), and of
/// PDG codes (a simple way to see if any code is different)
int printSums(const char* fileName) {
  McDstReader reader(fileName);
  reader.Init();
  for (Long64_t entry = 0; reader.loadEntry(entry); ++entry) {
    double sums[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    Long64_t charge = 0, codes = 0;
    const int nParticles = static_cast<int>(McDst::numberOfParticles());
    for (int i = 0; i < nParticles; ++i) {
      const McParticle* p = McDst::particle(i);
      const double values[8] = {p->px(), p->py(), p->pz(), p->e(),
                                p->x(), p->y(), p->z(), p->t()};
      for (int k = 0; k < 8; ++k) sums[k] += values[k];
      charge += p->electricCharge();
      codes += p->pdg();
    }
    const McEvent* event = McDst::event();
    printf("SUMS %d %d %d %.5g", event->eventNr(), event->stepNumber(), nParticles, event->b());
    for (int k = 0; k < 8; ++k) printf(" %.4f", sums[k]);
    printf(" %lld %lld\n", static_cast<long long>(charge), static_cast<long long>(codes));
  }
  return 0;
}

//_________________
int main(int argc, char* argv[]) {
  SetErrorHandler(countRootErrors);
  // Files are written without the TObject part of events and particles. This
  // must be said before any file is opened
  McEvent::Class()->IgnoreTObjectStreamer();
  McParticle::Class()->IgnoreTObjectStreamer();
  const std::string mode = (argc > 1) ? argv[1] : "";

  if (mode == "--sums" && argc == 3) return printSums(argv[2]);

  if (mode == "--count" || mode == "--check-merged") {
    Long64_t nEvents = 0, nEntries = 0;
    const int nArguments = (mode == "--count") ? 3 : 5;
    if (argc != nArguments || !countFile(argv[2], nEvents, nEntries)) {
      std::cerr << "cannot check the file" << std::endl;
      return 1;
    }
    if (mode == "--count") {
      std::cout << nEvents << " " << nEntries << std::endl;
      return 0;
    }
    CHECK(nEvents == std::atoll(argv[3]));
    CHECK(nEntries == std::atoll(argv[4]));
    CHECK(gRootErrors == 0);
    // All entries of the merged file must be readable
    McDstReader reader(argv[2]);
    reader.Init();
    for (Long64_t i = 0; i < nEntries; ++i) CHECK(reader.loadEntry(i));
  }
  else {
    testRunStreamer();
    testRunMerge();
    testReader();
    testCharge();
    testParticleAndEvent();
    testPidConverter();
  }

  std::cout << (gFailures ? "TESTS FAILED: " : "All tests passed, failures: ")
            << gFailures << std::endl;
  return gFailures ? 1 : 0;
}
