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
check: wandsim.out
	./wandsim.out --check
.PHONY: check
