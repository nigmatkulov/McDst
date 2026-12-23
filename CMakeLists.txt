# Build McDst with CMake:
#   cmake -S . -B build          (configure)
#   cmake --build build -j       (compile)
#   ctest --test-dir build       (run the tests)
#   cmake --install build --prefix /some/where   (optional)
cmake_minimum_required(VERSION 3.16)

project(McDst VERSION 1.1.0 LANGUAGES CXX)

# Optimized build with debug symbols, unless the user asked for another type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Type of build" FORCE)
endif()

# ------------------------------------------------------------ dependencies ---

# ROOT (run "source /path/to/root/bin/thisroot.sh" if it is not found).
#   RIO, Tree: files and trees    Hist: histograms     MathCore: TMath
#   GenVector: needed by the header of TLorentzVector
#   Physics: TLorentzVector       EG: TDatabasePDG, TParticle
list(APPEND CMAKE_PREFIX_PATH $ENV{ROOTSYS})
find_package(ROOT REQUIRED COMPONENTS Core RIO Tree Hist MathCore GenVector Physics EG)
message(STATUS "ROOT ${ROOT_VERSION} found at ${ROOT_BINDIR}")
# Defines the function root_generate_dictionary()
include(${ROOT_USE_FILE})

# zlib: the converters can read compressed (.gz) files
find_package(ZLIB REQUIRED)

# ------------------------------------------------------------ C++ standard ---

# The code must be compiled with the same C++ standard as ROOT itself
set(mcdst_cxx_standard 17)
if(ROOT_CXX_STANDARD)
  set(mcdst_cxx_standard ${ROOT_CXX_STANDARD})
elseif(ROOT_CXX_FLAGS MATCHES "-std=(c|gnu)\\+\\+([0-9]+)")
  set(mcdst_cxx_standard ${CMAKE_MATCH_2})
endif()
if(mcdst_cxx_standard LESS 17)
  set(mcdst_cxx_standard 17)
endif()
set(CMAKE_CXX_STANDARD ${mcdst_cxx_standard})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")

# ------------------------------------------------------------ installation ---

include(GNUInstallDirs)
set(mcdst_install_input ${CMAKE_INSTALL_DATADIR}/McDst/input)
# rpath: installed programs find the library relative to their own location
if(APPLE)
  set(mcdst_origin "@loader_path")
else()
  set(mcdst_origin "$ORIGIN")
endif()
set(CMAKE_INSTALL_RPATH "${mcdst_origin}/../${CMAKE_INSTALL_LIBDIR}")
# ... and the ROOT libraries at the place used during the build
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

# ----------------------------------------------------------------- library ---

# Names only: they are found through the include directory of the target
set(MCDST_HEADERS
  McArrays.h
  McDst.h
  McDstCut.h
  McDstReader.h
  McEvent.h
  McParticle.h
  McPIDConverter.h
  McRun.h
  McUtils.h
)

add_library(McDst SHARED
  src/McArrays.cxx
  src/McDst.cxx
  src/McDstCut.cxx
  src/McDstReader.cxx
  src/McEvent.cxx
  src/McParticle.cxx
  src/McPIDConverter.cxx
  src/McRun.cxx
  src/McUtils.cxx
)
target_include_directories(McDst PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(McDst PUBLIC
  ROOT::Core ROOT::RIO ROOT::Tree ROOT::Hist ROOT::MathCore ROOT::GenVector ROOT::Physics ROOT::EG)
target_compile_options(McDst PRIVATE -Wall -Wextra)

# Where the particle tables are searched if the variable $MCDST is not set.
# For an installation that must work without the source tree, configure with
# -DMCDST_INPUT_DIR=<prefix>/share/McDst/input
set(MCDST_INPUT_DIR "${PROJECT_SOURCE_DIR}/input" CACHE PATH
    "Directory with the particle code tables")
set(mcdst_input_definition "MCDST_INPUT_DIR=\"${MCDST_INPUT_DIR}\"")
# A property of one source file, so that the dictionary does not get it.
# Note: the second path uses the prefix known at configuration time.
set_source_files_properties(src/McPIDConverter.cxx PROPERTIES COMPILE_DEFINITIONS
  "${mcdst_input_definition};MCDST_INSTALL_INPUT_DIR=\"${CMAKE_INSTALL_PREFIX}/${mcdst_install_input}\"")

# The ROOT dictionary (needed to store our classes in files). It creates
# libMcDst_rdict.pcm and libMcDst.rootmap next to the library; hadd and ROOT
# macros use them. The dictionary remembers the include directory above; if it
# is moved, set the environment variable ROOT_INCLUDE_PATH.
root_generate_dictionary(G__McDst ${MCDST_HEADERS}
  MODULE McDst
  LINKDEF include/McDstLinkDef.h
  NOINSTALL NO_CXXMODULE)

# ---------------------------------------------------------------- programs ---

# mcdst_add_program(name source [extra libraries...])
function(mcdst_add_program name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE McDst ${ARGN})
  target_compile_options(${name} PRIVATE -Wall -Wextra)
  install(TARGETS ${name} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endfunction()

# Converters from the output of event generators to McDst.
# hijing2mc is not built: it needs the libraries of the STAR experiment.
set(MCDST_CONVERTERS urqmd2mc urqmd40_2mc smash2mc jam2mc)
foreach(converter IN LISTS MCDST_CONVERTERS)
  mcdst_add_program(${converter} converters/${converter}.cpp ZLIB::ZLIB)
  target_include_directories(${converter} PRIVATE ${PROJECT_SOURCE_DIR}/converters)
  target_compile_definitions(${converter} PRIVATE "${mcdst_input_definition}"
    "MCDST_INSTALL_INPUT_DIR=\"${CMAKE_INSTALL_PREFIX}/${mcdst_install_input}\"")
endforeach()

# Analysis programs
mcdst_add_program(spectraFromMcDst macros/spectraFromMcDst.cpp)
mcdst_add_program(processMcDstStandalone macros/processMcDstStandalone.cpp)

# Optional: generate events with PYTHIA 8 (pythia8-config must be in PATH)
option(MCDST_WITH_PYTHIA8 "Build pythia8gen (needs PYTHIA 8)" OFF)
if(MCDST_WITH_PYTHIA8)
  find_program(PYTHIA8_CONFIG pythia8-config)
  if(NOT PYTHIA8_CONFIG)
    message(FATAL_ERROR "pythia8-config not found")
  endif()
  execute_process(COMMAND ${PYTHIA8_CONFIG} --cxxflags
                  OUTPUT_VARIABLE pythia_flags OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(COMMAND ${PYTHIA8_CONFIG} --libs
                  OUTPUT_VARIABLE pythia_libs OUTPUT_STRIP_TRAILING_WHITESPACE)
  # Keep the C++ standard of ROOT, not the one of PYTHIA
  string(REGEX REPLACE "-std=[^ ]+" "" pythia_flags "${pythia_flags}")
  separate_arguments(pythia_flags UNIX_COMMAND "${pythia_flags}")
  separate_arguments(pythia_libs UNIX_COMMAND "${pythia_libs}")
  mcdst_add_program(pythia8gen converters/pythia8gen.cpp ${pythia_libs})
  target_compile_options(pythia8gen PRIVATE ${pythia_flags})
endif()

# ------------------------------------------------------------ install files ---

install(TARGETS McDst LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/libMcDst_rdict.pcm
  ${CMAKE_CURRENT_BINARY_DIR}/libMcDst.rootmap
  DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/McDst
  FILES_MATCHING PATTERN "*.h" PATTERN "*LinkDef*" EXCLUDE)
install(DIRECTORY input/ DESTINATION ${mcdst_install_input}
  FILES_MATCHING PATTERN "*.dat")

# ------------------------------------------------------------------- tests ---

include(CTest)   # defines the option BUILD_TESTING (ON by default)
if(BUILD_TESTING)
  set(test_data ${PROJECT_SOURCE_DIR}/tests/data)
  set(test_output ${PROJECT_BINARY_DIR}/tests)
  file(MAKE_DIRECTORY ${test_output})
  find_program(HADD_PROGRAM hadd HINTS ${ROOT_BINDIR})

  # Environment of the tests that use ROOT
  set(test_environment
    "MCDST=${PROJECT_SOURCE_DIR}"
    "ROOT_INCLUDE_PATH=${PROJECT_SOURCE_DIR}/include"
    "LD_LIBRARY_PATH=${PROJECT_BINARY_DIR}:$ENV{LD_LIBRARY_PATH}"
    "DYLD_LIBRARY_PATH=${PROJECT_BINARY_DIR}:$ENV{DYLD_LIBRARY_PATH}"
    "HADD=${HADD_PROGRAM}")

  # The readers of the generator files (no ROOT needed)
  add_executable(test_readers tests/test_readers.cpp)
  target_include_directories(test_readers PRIVATE ${PROJECT_SOURCE_DIR}/converters)
  target_link_libraries(test_readers PRIVATE ZLIB::ZLIB)
  target_compile_definitions(test_readers PRIVATE "${mcdst_input_definition}")
  target_compile_options(test_readers PRIVATE -Wall -Wextra)
  add_test(NAME readers
           COMMAND test_readers ${test_data} ${PROJECT_SOURCE_DIR}/input)

  # The McDst classes
  add_executable(test_mcdst tests/test_mcdst.cpp)
  target_link_libraries(test_mcdst PRIVATE McDst)
  target_compile_options(test_mcdst PRIVATE -Wall -Wextra)
  add_test(NAME mcdst COMMAND test_mcdst WORKING_DIRECTORY ${test_output})

  # mcdst_add_conversion_test(name converter input [extra arguments...])
  function(mcdst_add_conversion_test name converter input)
    add_test(NAME ${name}
             COMMAND ${converter} ${test_data}/${input}
                     -o ${test_output}/${name}.mcDst.root ${ARGN})
  endfunction()
  mcdst_add_conversion_test(convert_urqmd34 urqmd2mc urqmd34.f13)
  mcdst_add_conversion_test(convert_urqmd34_steps urqmd2mc urqmd34_steps.f14)
  mcdst_add_conversion_test(convert_urqmd40 urqmd40_2mc urqmd40.f13)
  mcdst_add_conversion_test(convert_smash smash2mc smash_extended.oscar
                            --config ${test_data}/smash_config.yaml)
  mcdst_add_conversion_test(convert_jam jam2mc jam_phase.dat
                            --config ${test_data}/jam.inp)

  # Merging of files with hadd
  add_test(NAME hadd
           COMMAND bash ${PROJECT_SOURCE_DIR}/tests/test_hadd.sh ${PROJECT_BINARY_DIR})

  set_tests_properties(mcdst convert_urqmd34 convert_urqmd34_steps
    convert_urqmd40 convert_smash convert_jam hadd
    PROPERTIES ENVIRONMENT "${test_environment}")
endif()
