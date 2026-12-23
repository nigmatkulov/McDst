# Build the analysis programs of this directory.
# First build the library (CMake in ../build, or "make" in ..), then: make

CXX = $(shell root-config --cxx)

# Path to McDst (either absolute or relative)
MCDSTPATH = ..

# root-config --cflags sets the C++ standard of ROOT: do not set another one
CXXFLAGS = $(shell root-config --cflags) -I$(MCDSTPATH)/include -O2 -Wall -Wextra

# The library can be in ../build (CMake) or in .. (Makefile)
LIBDIRS = $(abspath $(MCDSTPATH)/build) $(abspath $(MCDSTPATH))
LIBS = $(addprefix -L,$(LIBDIRS)) $(addprefix -Wl$(comma)-rpath$(comma),$(LIBDIRS)) \
       -lMcDst $(shell root-config --libs) -lEG
comma := ,

PROGRAMS = processMcDstStandalone spectraFromMcDst

all: $(PROGRAMS)

%: %.cpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LIBS)

.PHONY: all clean distclean

clean:
	rm -f *.o

distclean: clean
	rm -f $(PROGRAMS)
