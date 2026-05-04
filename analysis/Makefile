# Makefile for the MIDAS analyzer
# Derek Fujimoto
# Nov 2025

CXXFLAGS += -g -O2 -Wall -Wuninitialized -I. -std=c++11

# build with MIDAS
ifdef MIDASSYS
CXXFLAGS += -I$(MIDASSYS)/include -I$(MIDASSYS)/manalyzer -I$(MIDASSYS)/midasio -I$(MIDASSYS)/mvodb -I$(MIDASSYS)/mjson
LIBS += -L$(MIDASSYS)/lib -lmanalyzer_main -lmanalyzer -lmidas -lrt -lutil
endif

# add ROOT
ifdef ROOTSYS
CXXFLAGS += -DHAVE_ROOT $(shell root-config --cflags)
RLIBS    += -L$(ROOTSYS)/lib -lCore -lHist -lRIO -lGraf -lGui -lGpad -lRHTTP
endif

analyzer.exe: analyzer.o
	$(CXX) -o $@ $< $(CXXFLAGS) $(LIBS) $(RLIBS) -lm -lz -lpthread

analyzer.o: analyzer.cxx
	$(CXX) -o $@ $(CXXFLAGS) -c $<

clean:
	-rm *.o *.exe