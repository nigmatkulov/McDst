# Simple alternative to CMake. Run in this directory:
#   make               build libMcDst.so
#   make converters    build the converters (into converters/)
#   make test          build and run the tests
#   make clean         remove object files and the dictionary
#   make distclean     remove also the library and the programs
# Works on Linux and macOS. ROOT must be set up (root-config in PATH).
# Options: make debug (no optimization), make pythia2mc (needs PYTHIA 8)

CXX = $(shell root-config --cxx)

# Directories
SRC_DIR  := src
INC_DIR  := include
CONV_DIR := converters

SRC     := $(wildcard $(SRC_DIR)/*.cxx)
HEADERS := $(filter-out %LinkDef.h,$(wildcard $(INC_DIR)/*.h))
OBJ     := $(SRC:.cxx=.o)

# root-config --cflags sets the C++ standard of ROOT: do not set another one
OPTFLAGS = -O2 -g
CXXFLAGS = $(shell root-config --cflags) $(OPTFLAGS) -fPIC -Wall -Wextra \
           -I$(INC_DIR) -DMCDST_INPUT_DIR='"$(CURDIR)/input"'
LIBS     = $(shell root-config --libs) -lEG

# The library is called libMcDst.so also on macOS
MCDST    = libMcDst.so
DICT     = McDst_Dict
SOFLAGS  = -shared
ifeq ($(shell uname -s),Darwin)
  SOFLAGS += -Wl,-install_name,@rpath/$(MCDST)
endif

# Programs that use the library find it in this directory
MCDSTLIBS = -L. -lMcDst -Wl,-rpath,$(CURDIR)

CONVERTERS = urqmd2mc urqmd40_2mc smash2mc jam2mc
CONVERTER_PROGRAMS = $(addprefix $(CONV_DIR)/,$(CONVERTERS))

.PHONY: all debug optdebug converters $(CONVERTERS) pythia2mc test clean distclean

all: $(MCDST)

debug: OPTFLAGS = -O0 -g
debug: $(MCDST)
optdebug: $(MCDST)

$(MCDST): $(OBJ) $(DICT).o
	$(CXX) $(CXXFLAGS) $(SOFLAGS) $^ -o $@ $(LIBS)

%.o: %.cxx $(HEADERS)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# ROOT dictionary. Besides McDst_Dict.cxx it creates libMcDst_rdict.pcm and
# libMcDst.rootmap, which must stay next to the library (hadd needs them)
$(DICT).cxx: $(HEADERS) $(INC_DIR)/McDstLinkDef.h
	rootcling -f $@ -s $(MCDST) -rml $(MCDST) -rmf libMcDst.rootmap \
	  -I$(CURDIR)/$(INC_DIR) $(notdir $(HEADERS)) $(INC_DIR)/McDstLinkDef.h

$(DICT).o: $(DICT).cxx
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# ---------------------------------------------------------------- converters
converters: $(CONVERTER_PROGRAMS)
$(CONVERTERS): %: $(CONV_DIR)/%

$(CONVERTER_PROGRAMS): %: %.cpp $(wildcard $(CONV_DIR)/*.h) $(MCDST)
	$(CXX) $(CXXFLAGS) -I$(CONV_DIR) $< -o $@ $(MCDSTLIBS) $(LIBS) -lz

pythia2mc: $(CONV_DIR)/pythia8gen.cpp $(MCDST)
	$(CXX) $(CXXFLAGS) $(filter-out -std=%,$(shell pythia8-config --cflags)) $< \
	  -o $(CONV_DIR)/pythia8gen $(MCDSTLIBS) $(shell pythia8-config --libs) $(LIBS)

# --------------------------------------------------------------------- tests
tests/test_readers: tests/test_readers.cpp $(wildcard $(CONV_DIR)/*.h)
	$(CXX) $(CXXFLAGS) -I$(CONV_DIR) $< -o $@ -lz

tests/test_mcdst: tests/test_mcdst.cpp $(MCDST)
	$(CXX) $(CXXFLAGS) $< -o $@ $(MCDSTLIBS) $(LIBS)

test: converters tests/test_readers tests/test_mcdst
	tests/test_readers tests/data input
	mkdir -p build/tests
	cd build/tests && MCDST=$(CURDIR) $(CURDIR)/tests/test_mcdst
	MCDST=$(CURDIR) bash tests/test_hadd.sh $(CURDIR)

clean:
	rm -f $(SRC_DIR)/*.o $(DICT).o $(DICT).cxx

distclean: clean
	rm -f $(MCDST) libMcDst_rdict.pcm libMcDst.rootmap $(CONVERTER_PROGRAMS) \
	  $(CONV_DIR)/pythia8gen tests/test_readers tests/test_mcdst
