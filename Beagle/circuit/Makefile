# circuit: the circuit simulator (circuit.h the sum and the file, parts.h the parts, screen.h the app's screens,
# circuit.cpp the window on the X screen; ../kit.h and ../kitx.h are shared with ../semi).
#
#   nice -n 15 make     ./circuit (needs /usr/include/X11/Xlib.h: the board)
#   make check          the kit, the sum against known answers, the file both ways, the screens: no X, on the Mac as well
#   make shots          the screens as pictures, in shots/
CXXFLAGS ?= -std=c++17 -O2 -Wall
HEADERS = circuit.h parts.h chips.h xml.h screen.h ../kit.h ../boot_font.h

circuit: circuit.cpp $(HEADERS) ../kitx.h
	$(CXX) $(CXXFLAGS) circuit.cpp -o circuit -lX11

check_circuit: check_circuit.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) check_circuit.cpp -o check_circuit

check_kit: ../check_kit.cpp ../kit.h ../boot_font.h
	$(CXX) $(CXXFLAGS) ../check_kit.cpp -o check_kit

check: check_kit check_circuit
	./check_kit
	./check_circuit

shots: check_kit check_circuit
	mkdir -p shots
	./check_kit shots
	./check_circuit shots

clean:
	rm -f circuit check_circuit check_kit

.PHONY: check shots clean
