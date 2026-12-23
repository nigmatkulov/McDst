/**
 * Tests of the readers of the converters. ROOT is not needed.
 *
 * Build and run (from the McDst directory):
 *   g++ -std=c++17 -Iconverters tests/test_readers.cpp -lz -o test_readers
 *   ./test_readers tests/data input
 *
 * All samples in tests/data are written by hand, with invented numbers.
 */

// C++ headers
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>  // getpid

// Converter headers
#include "ConverterOptions.h"
#include "JamReader.h"
#include "PdgTable.h"
#include "SmashReader.h"
#include "UrqmdReader.h"

using namespace mcconv;

static int nFailures = 0;

/// Report a failed condition and continue with the other tests
#define CHECK(condition)                                                        \
  do {                                                                          \
    if (!(condition)) {                                                         \
      std::cerr << __FILE__ << ":" << __LINE__ << ": FAILED: " #condition "\n"; \
      ++nFailures;                                                              \
    }                                                                           \
  } while (false)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-6 * (1 + std::fabs(b)); }

/// Read all blocks of a file
static std::vector<GenEvent> readAll(EventReader& reader) {
  std::vector<GenEvent> events;
  GenEvent event;
  while (reader.next(event)) events.push_back(event);
  return events;
}

/// Message of the std::runtime_error thrown by "action" ("" if none)
template <class Action>
static std::string errorOf(Action action) {
  try {
    action();
  } catch (const std::runtime_error& error) {
    return error.what();
  }
  return "";
}

static std::string readFile(const std::string& name) {
  std::ifstream in(name, std::ios::binary);
  std::ostringstream content;
  content << in.rdbuf();
  return content.str();
}

/// Temporary file that is removed at the end of its life
struct TempFile {
  std::string name;
  TempFile(const std::string& suffix, const std::string& content)
    : name("/tmp/mcdst_test_" + std::to_string(getpid()) + "_" + suffix) {
    std::ofstream(name, std::ios::binary) << content;
  }
  ~TempFile() { std::remove(name.c_str()); }
};

/// Gzip a string with zlib
static std::string gzipped(const std::string& content, const std::string& suffix) {
  TempFile file(suffix, "");
  gzFile out = gzopen(file.name.c_str(), "wb");
  gzwrite(out, content.data(), static_cast<unsigned>(content.size()));
  gzclose(out);
  return readFile(file.name);
}

//_________________
static void testTables(const std::string& input) {
  PdgTable t34(input + "/urqmd_pdg.dat");
  PdgTable t40(input + "/urqmd40_pdg.dat");
  CHECK(t34.pdg(27, 0) == 3122);    // Lambda
  CHECK(t40.pdg(41, 0) == 3122);
  CHECK(t34.pdg(55, -1) == 3334);   // Omega
  CHECK(t40.pdg(69, -1) == 3334);
  CHECK(t40.pdg(-69, 1) == -3334);
  CHECK(t34.pdg(101, 1) == 211);    // pions
  CHECK(t40.pdg(101, -1) == -211);
  CHECK(t34.pdg(134, 0) == 423);    // D*0
  CHECK(t40.pdg(134, 0) == 423);
  CHECK(t40.pdg(200, 1) == 1000010020);     // deuteron
  CHECK(t40.pdg(-200, -1) == -1000010020);
  CHECK(t40.pdg(202, 2) == 1000020030);     // He3
  CHECK(t40.pdg(-203, -2) == -1000020040);  // anti-He4
  CHECK(t34.pdg(1423, 0) == 423);           // PYTHIA particles
  CHECK(t34.pdg(-1423, 0) == -423);
  CHECK(t34.nUnknown() == 0);
  CHECK(t34.pdg(999, 0) == 0);
  CHECK(t34.pdg(999, 0) == 0);
  CHECK(t34.nUnknown() == 2);
  std::ostringstream summary;
  t34.printUnknown(summary);
  CHECK(summary.str().find("ityp = 999, charge = 0: 2") != std::string::npos);

  TempFile bad("bad.dat", "# comment\n2001 2112\n2002 xyz\n");
  CHECK(errorOf([&] { PdgTable table(bad.name); }).find(":3:") != std::string::npos);
  CHECK(!errorOf([] { PdgTable table("/nonexistent/table"); }).empty());
  CHECK(PdgTable::find("given.dat", "urqmd_pdg.dat") == "given.dat");
}

//_________________
static void testUrqmd34(const std::string& data, const std::string& input) {
  PdgTable table(input + "/urqmd_pdg.dat");
  UrqmdReader reader(data + "/urqmd34.f13", 3, table);
  const std::vector<GenEvent> events = readAll(reader);
  CHECK(events.size() == 1);
  if (events.size() != 1) return;
  const GenEvent& event = events[0];
  CHECK(event.number == 7 && event.interacted && event.npart == -1 && event.ncoll == -1);
  CHECK(near(event.b, 3.25) && event.nSteps == 1 && event.step == 0 && near(event.stepTime, 40));
  CHECK(event.comment.size() == 64);
  CHECK(event.particles.size() == 6);
  if (event.particles.size() != 6) return;
  const int pdg[6] = {2212, 211, 3122, 3334, 423, 423};
  for (int i = 0; i < 6; ++i) CHECK(event.particles[i].pdg == pdg[i]);
  const GenParticle& p = event.particles[0];
  // freeze-out values, not the snapshot ones
  CHECK(near(p.t, 6) && near(p.x, 1) && near(p.y, -1) && near(p.z, 2));
  CHECK(near(p.e, 3) && near(p.px, 0.1) && near(p.py, -0.2) && near(p.pz, 1));
  CHECK(p.mate == 2 && p.parent == -1 && p.status == 0);
  CHECK(event.particles[1].mate == -1);

  const GenRun& run = reader.run();
  CHECK(run.generator == "UrQMD30400");
  CHECK(run.aProj == 197 && run.zProj == 79 && run.aTarg == 197 && run.zTarg == 79);
  CHECK(near(run.bMin, 0) && near(run.bMax, 5) && near(run.sigma, 123.45) && run.bWeight == 1);
  const double mass = 0.938271998, pcm = std::sqrt(4 - mass * mass), gamma = 1.0 / 1.0;
  CHECK(near(run.pProj, gamma * pcm) && near(run.pTarg, -gamma * pcm));  // betaNN = 0
  CHECK(run.comment.compare(0, 2, "op") == 0 && run.comment.find("\npa ") != std::string::npos);
}

//_________________
static void testSteps(const std::string& data, const std::string& input) {
  PdgTable table(input + "/urqmd_pdg.dat");
  UrqmdReader reader(data + "/urqmd34_steps.f14", 3, table);
  std::vector<GenEvent> events;
  std::vector<bool> finished;
  GenEvent event;
  while (reader.next(event)) {
    events.push_back(event);
    finished.push_back(reader.eventFinished());
  }
  CHECK(events.size() == 4);  // 2 events x 2 time steps
  if (events.size() != 4) return;
  for (int i = 0; i < 4; ++i) {
    CHECK(events[i].number == 1 + i / 2);
    CHECK(events[i].step == i % 2 && events[i].nSteps == 2);
    CHECK(near(events[i].stepTime, 20 * (1 + i % 2)));
    CHECK(finished[i] == (i % 2 == 1));
    CHECK(events[i].particles.size() == 2);  // steps are not mixed
    for (const GenParticle& p : events[i].particles) {
      CHECK(near(p.t, events[i].stepTime));
      CHECK(near(p.x, events[i].number));
      CHECK(near(p.y, i % 2));
    }
  }
  // Event 1: multiplicity == A+A, but inelastic in the last block: keep
  CHECK(events[0].interacted && events[1].interacted);
  CHECK(!events[2].interacted && !events[3].interacted);
}

//_________________
static void testUrqmd40(const std::string& data, const std::string& input) {
  PdgTable table(input + "/urqmd40_pdg.dat");
  UrqmdReader reader(data + "/urqmd40.f13", 4, table);
  const std::vector<GenEvent> events = readAll(reader);
  CHECK(events.size() == 1);
  if (events.size() != 1 || events[0].particles.size() != 8) {
    CHECK(false);
    return;
  }
  const GenEvent& event = events[0];
  CHECK(event.npart == 300 && event.interacted);
  const int pdg[8] = {3122, 3334, 423, 423, 211, 0, 1000010020, -1000010020};
  for (int i = 0; i < 8; ++i) CHECK(event.particles[i].pdg == pdg[i]);
  CHECK(table.nUnknown() == 1);
  const GenParticle& deuteron = event.particles[6];  // only freeze-out numbers
  CHECK(near(deuteron.t, 12) && near(deuteron.x, 7) && near(deuteron.pz, 7) && deuteron.mate == -1);
  CHECK(reader.run().generator == "UrQMD40000");
  CHECK(reader.run().aProj == 208 && reader.run().zProj == 82);
  CHECK(reader.run().comment.find("pa 0.1000E+01") != std::string::npos);
}

//_________________
static void testUrqmdErrors(const std::string& data, const std::string& input) {
  PdgTable table(input + "/urqmd_pdg.dat");
  std::string error = errorOf([&] { UrqmdReader r(data + "/urqmd40.f13", 3, table); });
  CHECK(error.find("urqmd40_2mc") != std::string::npos);
  CHECK(error.find("baryon") != std::string::npos);
  error = errorOf([&] { UrqmdReader r(data + "/urqmd34.f13", 4, table); });
  CHECK(error.find("urqmd2mc") != std::string::npos);
  CHECK(!errorOf([&] { UrqmdReader r("/nonexistent", 3, table); }).empty());

  const std::string content = readFile(data + "/urqmd34.f13");
  // cut in the middle of the last particle line, after a particle line, in the header
  for (const std::size_t length : {content.size() - 40, content.size() - 1,
                                   content.rfind('\n', content.size() - 2) + 1,
                                   content.find("pvec")}) {
    TempFile cut("cut.f13", content.substr(0, length));
    CHECK(!errorOf([&] {
             UrqmdReader r(cut.name, 3, table);
             readAll(r);
           }).empty());
  }
}

//_________________
static void testGzip(const std::string& data, const std::string& input) {
  PdgTable table(input + "/urqmd_pdg.dat");
  const std::string content = readFile(data + "/urqmd34_steps.f14");
  const std::string compressed = gzipped(content, "a.gz");
  TempFile good("good.f14.gz", compressed);
  UrqmdReader reader(good.name, 3, table);
  CHECK(readAll(reader).size() == 4);

  TempFile cut("cut.f14.gz", compressed.substr(0, compressed.size() / 2));
  CHECK(!errorOf([&] {
           UrqmdReader r(cut.name, 3, table);
           readAll(r);
         }).empty());
  // only the checksum at the end is missing
  TempFile noTrailer("trailer.f14.gz", compressed.substr(0, compressed.size() - 4));
  CHECK(!errorOf([&] {
           UrqmdReader r(noTrailer.name, 3, table);
           readAll(r);
         }).empty());

  // lines longer than any internal buffer, and unread()
  TempFile longLines("long.txt", std::string(100000, 'x') + "\ny\n");
  LineReader lines(longLines.name);
  std::string line;
  CHECK(lines.next(line) && line.size() == 100000 && lines.lineComplete());
  lines.unread();
  CHECK(lines.next(line) && line.size() == 100000);
  CHECK(lines.next(line) && line == "y");
  CHECK(!lines.next(line));
}

//_________________
/// Read a file completely; returns the text with '\n' after each line
static std::string readLines(const std::string& name) {
  LineReader reader(name);
  std::string line, text;
  while (reader.next(line)) text += line + "\n";
  return text;
}

//_________________
/// Reading of gzip files, independent of the format of any generator
static void testGzipFiles() {
  std::string text;
  unsigned number = 1;
  for (int i = 0; i < 300; ++i) {
    number = number * 1103515245u + 12345u;   // simple random numbers
    text += "line " + std::to_string(number) + "\n";
  }
  const std::string compressed = gzipped(text, "text.gz");

  {
    TempFile good("all.gz", compressed);
    CHECK(readLines(good.name) == text);
  }
  // A file that is cut at ANY place must give an error, never a shorter text.
  // (With less than 2 bytes it cannot be recognized as a gzip file.)
  int nNotDetected = 0;
  for (std::size_t size = 2; size < compressed.size(); ++size) {
    TempFile cut("cut.gz", compressed.substr(0, size));
    if (errorOf([&] { readLines(cut.name); }).empty()) ++nNotDetected;
  }
  CHECK(nNotDetected == 0);

  // One wrong byte in the middle: the checksum must detect it
  std::string damaged = compressed;
  damaged[damaged.size() / 2] = static_cast<char>(damaged[damaged.size() / 2] ^ 0x10);
  TempFile bad("bad.gz", damaged);
  CHECK(!errorOf([&] { readLines(bad.name); }).empty());

  // Two gzip files joined with "cat"; extra zeros at the end are ignored
  TempFile joined("joined.gz", compressed + compressed);
  CHECK(readLines(joined.name) == text + text);
  TempFile padded("padded.gz", compressed + std::string(100, '\0'));
  CHECK(readLines(padded.name) == text);
  TempFile cutSecond("second.gz", compressed + compressed.substr(0, compressed.size() / 2));
  CHECK(!errorOf([&] { readLines(cutSecond.name); }).empty());

  // Sizes around the size of the internal buffers (131072 bytes)
  for (const std::size_t size : {131071, 131072, 131073, 262144}) {
    const std::string content = std::string(size - 1, 'a') + "\n";
    TempFile plain("size.txt", content);
    TempFile zipped("size.gz", gzipped(content, "size0.gz"));
    CHECK(readLines(plain.name) == content);
    CHECK(readLines(zipped.name) == content);
  }
  // An empty file has no lines
  TempFile empty("empty.txt", "");
  CHECK(readLines(empty.name).empty());
}

//_________________
static void testNumbers() {
  double value = 0;
  CHECK(parseDouble("0.1234-100", value) && value > 0 && value < 1e-99);
  CHECK(parseDouble("-0.5D+01", value) && near(value, -5));
  CHECK(!parseDouble("********", value));
  CHECK(!parseDouble("1.0abc", value));
}

//_________________
static void testSmash(const std::string& data) {
  SmashReader reader(data + "/smash_extended.oscar", data + "/smash_config.yaml");
  const std::vector<GenEvent> events = readAll(reader);
  CHECK(events.size() == 5);  // 2 steps of event 0, event 1, 2 ensembles
  if (events.size() != 5) return;
  CHECK(events[0].number == 0 && events[1].number == 0 && events[2].number == 1);
  CHECK(events[3].number == 2 && events[4].number == 3);
  CHECK(events[0].step == 0 && events[1].step == 1 && events[1].nSteps == 2);
  CHECK(near(events[0].stepTime, 100) && near(events[1].stepTime, 200));
  CHECK(near(events[0].b, 2.345) && events[0].interacted && !events[2].interacted);
  CHECK(near(events[4].b, 2.0) && events[4].particles[0].pdg == -211);
  CHECK(events[0].particles.size() == 2);
  if (events[0].particles.size() != 2) return;
  const GenParticle& moved = events[0].particles[0];  // ncoll = 3
  CHECK(near(moved.t, 40) && near(moved.x, 10 - 0.5 * 60));
  CHECK(near(moved.y, 2) && near(moved.z, 3 - 0.25 * 60));
  CHECK(moved.parent == -1 && moved.mate == -1 && moved.status == 5 && moved.pdg == 2212);
  const GenParticle& spectator = events[0].particles[1];  // ncoll = 0
  CHECK(near(spectator.t, 100) && near(spectator.x, 20) && spectator.status == 127);

  const GenRun& run = reader.run();
  CHECK(run.generator == "SMASH-3.4.2" && run.comment == "SMASH-3.4.2");
  CHECK(run.aProj == 197 && run.zProj == 79 && run.aTarg == 63 && run.zTarg == 29);
  const double m = 0.938, s = 2 * m * m + 2 * m * (m + 1.23);
  CHECK(near(run.pProj, std::sqrt(s / 4 - m * m)) && near(run.pTarg, -run.pProj));
  CHECK(near(run.bMin, 0.5) && near(run.bMax, 4) && run.bWeight == 1);

  SmashReader old(data + "/smash_old.oscar");
  const std::vector<GenEvent> oldEvents = readAll(old);
  CHECK(oldEvents.size() == 2);
  if (oldEvents.size() != 2) return;
  CHECK(oldEvents[0].interacted && !oldEvents[1].interacted);
  CHECK(near(oldEvents[0].b, 3.5) && oldEvents[0].particles.size() == 2);
  CHECK(oldEvents[1].particles.empty());
  CHECK(near(oldEvents[0].particles[0].t, 200) && near(oldEvents[0].particles[0].x, 1));
  CHECK(old.run().generator == "SMASH-1.8");

  TempFile history("history.oscar", "#!OSCAR2013 full_event_history t x y z p0 px py pz pdg\n");
  CHECK(errorOf([&] { SmashReader r(history.name); }).find("full_event_history") != std::string::npos);

  const std::string content = readFile(data + "/smash_extended.oscar");
  for (const std::size_t length : {content.size() - 1, content.rfind("# event 2 ensemble 1 end"),
                                   content.find(" 2212 2112 1 0") + 3}) {
    TempFile cut("cut.oscar", content.substr(0, length));
    CHECK(!errorOf([&] {
             SmashReader r(cut.name);
             readAll(r);
           }).empty());
  }
}

//_________________
static void testJam(const std::string& data) {
  JamReader reader(data + "/jam_phase.dat", data + "/jam.inp");
  const std::vector<GenEvent> events = readAll(reader);
  CHECK(events.size() == 2);
  if (events.size() != 2) return;
  const GenEvent& event = events[0];
  CHECK(event.number == 1 && near(event.b, 2.5) && event.npart == 320 && event.ncoll == 450);
  CHECK(event.comment == "npart=330 ncoll=900 ncollBB=200" && event.interacted);
  CHECK(!events[1].interacted);
  CHECK(event.particles.size() == 2);  // the dead particle is skipped
  if (event.particles.size() != 2) return;
  const GenParticle& p = event.particles[0];
  CHECK(p.pdg == 202112 && p.status == 1 && p.mate == -1 && p.parent == -1);
  CHECK(near(p.px, 0.1) && near(p.pz, 0.3) && near(p.e, 1.7));
  CHECK(near(p.x, 1) && near(p.z, 3) && near(p.t, 4));

  const GenRun& run = reader.run();
  CHECK(run.generator == "JAM2" && run.comment.find("202112") != std::string::npos);
  CHECK(run.aProj == 197 && run.zProj == 79 && run.aTarg == 63 && run.zTarg == 29);
  CHECK(near(run.bMin, 1) && near(run.bMax, 3.4));
  const double m = 0.938, s = 2 * m * m + 2 * m * (10.7 + m);  // eLab has priority
  CHECK(near(run.pProj, std::sqrt(s / 4 - m * m)) && near(run.pTarg, -run.pProj));

  int a = 0, z = 0;
  parseJamBeam("p+", a, z);
  CHECK(a == 1 && z == 1);
  parseJamBeam("d", a, z);
  CHECK(a == 2 && z == 1);
  parseJamBeam("1000791970", a, z);
  CHECK(a == 197 && z == 79);
  CHECK(!errorOf([&] { parseJamBeam("7Xx", a, z); }).empty());

  const std::string content = readFile(data + "/jam_phase.dat");
  TempFile cut("cut.dat", content.substr(0, content.size() - 30));
  CHECK(!errorOf([&] {
           JamReader r(cut.name);
           readAll(r);
         }).empty());
  TempFile zipped("phase.dat.gz", gzipped(content, "b.gz"));
  JamReader zippedReader(zipped.name);
  CHECK(readAll(zippedReader).size() == 2);
}

//_________________
static bool rejected(std::vector<const char*> argv) {
  try {
    parseOptions(static_cast<int>(argv.size()), argv.data());
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

static void testOptions() {
  CHECK(defaultOutputName("a.f13") == "a.mcDst.root");
  CHECK(defaultOutputName("d.x/a.f14.gz") == "d.x/a.mcDst.root");
  CHECK(defaultOutputName("phase.dat.gz") == "phase.mcDst.root");
  CHECK(defaultOutputName("particle_lists.oscar") == "particle_lists.mcDst.root");
  CHECK(defaultOutputName("events.txt") == "events.txt.mcDst.root");

  const char* old[] = {"urqmd2mc", "input.f14", "1000"};
  const ConverterOptions options = parseOptions(3, old);
  CHECK(options.input == "input.f14" && options.maxEvents == 1000);
  CHECK(options.output == "input.mcDst.root" && !options.keepElastic);
  const char* all[] = {"x", "-n", "5", "-o", "o.root", "--config", "c", "--table", "t",
                       "--keep-elastic", "in"};
  const ConverterOptions full = parseOptions(11, all);
  CHECK(full.maxEvents == 5 && full.output == "o.root" && full.config == "c");
  CHECK(full.table == "t" && full.keepElastic && full.input == "in");
  CHECK(rejected({"x"}));
  CHECK(rejected({"x", "in", "-1"}));
  CHECK(rejected({"x", "in", "-n", "-3"}));
  CHECK(rejected({"x", "in", "ten"}));
  CHECK(rejected({"x", "in", "10a"}));
  CHECK(rejected({"x", "in", "-o", "in"}));
  CHECK(rejected({"x", "in", "-o"}));
  CHECK(rejected({"x", "--wrong", "in"}));
}

//_________________
int main(int argc, char* argv[]) {
  if (argc != 3) {
    std::cerr << "Usage: " << argv[0] << " TEST_DATA_DIR INPUT_DIR\n";
    return 2;
  }
  const std::string data = argv[1], input = argv[2];
  try {
    testNumbers();
    testTables(input);
    testUrqmd34(data, input);
    testSteps(data, input);
    testUrqmd40(data, input);
    testUrqmdErrors(data, input);
    testGzip(data, input);
    testGzipFiles();
    testSmash(data);
    testJam(data);
    testOptions();
  } catch (const std::exception& error) {
    std::cerr << "unexpected exception: " << error.what() << "\n";
    return 1;
  }
  if (nFailures != 0) {
    std::cerr << nFailures << " checks FAILED\n";
    return 1;
  }
  std::cout << "All tests passed\n";
  return 0;
}
