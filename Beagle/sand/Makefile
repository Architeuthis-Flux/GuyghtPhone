# sand: the falling-sand toy (sand.h the world, screen.h what it shows, sand.cpp the app on the X screen).
#
#   nice -n 15 make     ./sand (needs /usr/include/X11/Xlib.h: the board)
#   make check          the world's rules, the light and the picture, without X: on the Mac as well
CXXFLAGS ?= -std=c++17 -O2 -Wall

sand: sand.cpp sand.h screen.h ../boot_font.h
	$(CXX) $(CXXFLAGS) sand.cpp -o sand -lX11

check_sand: check_sand.cpp sand.h screen.h ../boot_font.h
	$(CXX) $(CXXFLAGS) check_sand.cpp -o check_sand

check: check_sand
	./check_sand

clean:
	rm -f sand check_sand

.PHONY: check clean
