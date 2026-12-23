#if defined(__CINT__) || defined(__CLING__)

#pragma link off all globals;
#pragma link off all classes;
#pragma link off all functions;

// '-' means that the Streamer is written by hand (see McRun.cxx)
#pragma link C++ class McRun-;
#pragma link C++ class McEvent+;
#pragma link C++ class McParticle+;
#pragma link C++ class McPIDConverter+;
#pragma link C++ class McDst+;
#pragma link C++ class McDstReader+;
#pragma link C++ class McUtils+;

#endif
