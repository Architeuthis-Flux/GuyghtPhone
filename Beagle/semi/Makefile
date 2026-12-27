# semi: the semiconductor simulator (semi.h the world, the step and the file, examples.h the scenarios, screen.h
# the app's screens, semi.cpp the window on the X screen; ../kit.h and ../kitx.h are shared with ../circuit).
#
#   nice -n 15 make     ./semi (needs /usr/include/X11/Xlib.h: the board)
#   make check          the step against known answers, the file both ways, every example, the screens: no X, on the Mac as well (about a minute)
#   make shots          the screens as pictures, and an example file for his web page, in shots/
#   make examples       examples/*.semisim: every example at rest, as the app loads it (made on the Mac: do not make them on the board)
CXXFLAGS ?= -std=c++17 -O2 -Wall
HEADERS = semi.h examples.h screen.h ../kit.h ../boot_font.h

semi: semi.cpp $(HEADERS) ../kitx.h
	$(CXX) $(CXXFLAGS) semi.cpp -o semi -lX11

check_semi: check_semi.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) check_semi.cpp -o check_semi

# The examples as files, each already at rest (thousands of steps: seconds here, minutes on the board, so they are made here and shipped).
examples/.made: check_semi
	mkdir -p examples
	./check_semi --examples examples
	touch examples/.made

examples: examples/.made

check: check_semi examples/.made
	./check_semi

shots: check_semi examples/.made
	mkdir -p shots
	./check_semi shots

clean:
	rm -f semi check_semi

.PHONY: check shots clean examples
