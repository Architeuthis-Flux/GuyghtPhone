# The simulations the docs' films are made from (sim/README.md). On a computer, not the board:
#   make -C sim            wandsim.out (so named that no copy of the tree takes it along), against the fit's objects the top folder's `make check` leaves
#   make -C sim check      its check
CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wno-format -pthread
FIT := ../fit.o ../MagLocator.o ../ZeroAudit.o ../MagOffsetFilter.o ../MagFit.o ../MagTracker.o ../TipModel.o ../SurfaceMap.o ../MmcFrame.o ../ProbeLeds.o
wandsim.out: wandsim.cpp ../fit.h $(FIT)
	$(CXX) $(CXXFLAGS) wandsim.cpp $(FIT) -o $@
$(FIT):
	$(MAKE) -C .. $(notdir $@)
# Sand, Circuit and Semi with no X server (appsim.cpp): the films of those three need no device
all: wandsim.out sandsim.out circuitsim.out semisim.out
sandsim.out: appsim.cpp ../sand/sand.h ../sand/screen.h
	$(CXX) $(CXXFLAGS) -DAPP_SAND appsim.cpp -o $@
circuitsim.out: appsim.cpp $(wildcard ../circuit/*.h) ../kit.h
	$(CXX) $(CXXFLAGS) -DAPP_CIRCUIT appsim.cpp -o $@
semisim.out: appsim.cpp $(wildcard ../semi/*.h) ../kit.h
	$(CXX) $(CXXFLAGS) -DAPP_SEMI appsim.cpp -o $@
check: wandsim.out
	./wandsim.out --check
.PHONY: check all
