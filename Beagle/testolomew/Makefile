# testolomew: the Testolomew firmware's screen as a 135 x 160 X11 program (README.md).
#
#   nice -n 15 make -j1                 the X11 program, ./testolomew (needs /usr/include/X11/Xlib.h)
#   nice -n 15 make -j1 X=0             no X at all: ./testolomew-nox, --headless only
#   make check [X=0]                    10 s of it headless: a frame drawn and the probe found; then --probe's files
#   make TESTOLOMEW=/path/to/Testolomew O=/elsewhere/build BIN=/elsewhere/testolomew
#
# The Testolomew tree is only READ: its src/, its tools/hostsim/ (the host stubs and sim.cpp) and Adafruit GFX
# under .pio/libdeps/. Every object goes under $(O). The source list and the flags are tools/hostsim/Makefile's.
# The tree's path must have no spaces in it.

# no built-in rules: with them make tries to LINK each included build/*.d file from a "live-x0.d.o"
MAKEFLAGS += --no-builtin-rules
.SUFFIXES:

TESTOLOMEW ?= $(HOME)/Testolomew
S := $(TESTOLOMEW)/src
H := $(TESTOLOMEW)/tools/hostsim
G ?= $(TESTOLOMEW)/.pio/libdeps/testolomew/Adafruit GFX Library
B ?= $(TESTOLOMEW)/.pio/libdeps/testolomew/Adafruit BusIO
O ?= build
X ?= $(if $(wildcard /usr/include/X11/Xlib.h),1,0)
BIN ?= testolomew$(if $(filter 1,$(X)),,-nox)
CXX ?= g++
OPT ?= -O1
# The panel: 135 across, 160 down. The default block of src/display/ST7789.h does not rotate, so its "long"
# side is simply the width. The boot zero check on, as hostsim's own sim has it: the simulated sensors' true
# zero is nothing, not the bench's compiled-in one.
# LCD_SPI_HZ is the frame rate's knob: the firmware draws a frame as soon as the last one is off the (pretend)
# SPI wire, 83 a second at the real panel's 50 MHz; a 135 x 160 frame is 345,600 bits, so $(SPI_HZ) Hz holds it
# to about 30 (the View's footer shows the rate it reaches).
SPI_HZ ?= 12000000
CXXFLAGS = -std=c++11 $(OPT) -w -DARDUINO=10808 -DLCD_LONG=135 -DLCD_SHORT=160 -DLCD_SPI_HZ=$(SPI_HZ) -DMAGLOC_BOOT_ZERO_CHECK=1 -MMD -MP
LDLIBS = $(if $(filter 1,$(X)),-lX11,)
# The text. Testolomew's screens were laid out for 240 x 240 with size-2 text (UI_TEXT 2 in src/ui/UiLayout.h:
# 12 x 16 px characters, eleven to a line at 135: three items of the Settings menu to a screen). Here it is size
# 1, 6 x 8 px, 22 to a line. That header sets the number with a plain #define and the tree is only read, so every
# firmware source (the stubs and live.cpp too) is compiled with $(O)/small.h in front of it (-include): it takes
# the tree's UiLayout.h in first, as it is, and then changes that ONE number. The header's own guard keeps it from
# being read again, and the sizes made from the number (UI_CHAR_W, UI_LINE_H, the menu's rows) are macros, so they
# follow. One more line is changed, in the View (at its rule below). UI_NARROW (under 200 px wide) stays as it
# is: it also picks the short wordings and the hints on two lines, and those are still needed at 135. So does
# UI_SHORT (under 200 px tall): it puts things where a low panel has room, which this is. The Home grid and the
# help pane were size 1 already and take their columns from the width. UI_TEXT=2 is the text as Testolomew has it.
UI_TEXT ?= 1
SMALL = -include $(O)/small.h
INC = -I $(H) -I $(S) $(patsubst %,-I $(S)/%,common jos console magarray magfit rowcount display probeled ui play settings apps board mmclink attiny_mmc desk usbhost) -I "$(G)" -I "$(B)"

# Every firmware source but the ones the stubs replace (and the RP2350's twins of them).
DEVICE_ONLY = $(S)/board/BoardPins.cpp $(S)/display/ST7789.cpp $(S)/console/SerialDma.cpp $(S)/magarray/MagSampler.cpp $(S)/probeled/LedStrip.cpp $(S)/probeled/LedStripDark.cpp $(S)/display/Lcd2.cpp $(wildcard $(S)/*/*_rp2.cpp)
FW_SRC = $(filter-out $(DEVICE_ONLY),$(wildcard $(S)/*.cpp $(S)/*/*.cpp))
STUBS = SimGlobals LedStripStub MagSamplerStub St7789Stub Lcd2Stub
COMMON = $(patsubst $(S)/%.cpp,$(O)/fw/%.o,$(FW_SRC)) $(STUBS:%=$(O)/stub/%.o) $(O)/gfx/Adafruit_GFX.o
LIVE = $(O)/live-x$(X).o $(if $(filter 1,$(X)),$(O)/xwin.o,)

$(BIN): $(LIVE) $(COMMON)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)

# the firmware objects alone: they need no live.cpp (and no X)
fw: $(COMMON)

# The Settings menu's table as the firmware itself builds it (menudump.cpp): every page, item, range, choice and
# help text, written for the desktop's Settings app. Run again when Testolomew's menu changes.
$(O)/menudump: menudump.cpp $(COMMON)
	$(CXX) $(CXXFLAGS) $(SMALL) $(INC) menudump.cpp $(COMMON) -o $@
menu: $(O)/menudump
	$(O)/menudump > ../desk/testolomew.menu.new && mv ../desk/testolomew.menu.new ../desk/testolomew.menu

# (an #error, not a quiet size 2, if the tree's header stops defining the number)
$(O)/small.h:
	@mkdir -p $(dir $@)
	printf '%s\n' '#include "UiLayout.h"' '#ifndef UI_TEXT' '#error "UiLayout.h has no UI_TEXT any more: see the text size in Beagle/testolomew/Makefile"' '#endif' '#undef UI_TEXT' '#define UI_TEXT $(UI_TEXT)' > $@

# every object that is given it is built again when it is made: the objects of a build from before it too
$(filter-out %/Adafruit_GFX.o,$(COMMON)) $(O)/live-x$(X).o: $(O)/small.h

# The View's small figures (the magnet's x y z, the two lines at the bottom, the compass's degrees) are drawn at
# UI_TEXT / 2, which is no size at all at 1: they would be gone. So the View is compiled from a copy with the one
# line that says so changed: its line height, its small size and that size's line height as numbers, the ones
# they have in Testolomew (16, 1, 8), whatever UI_TEXT is. Its other text then follows UI_TEXT like every
# screen's. grep stops the build, before any copy is written, if the line is not there to change.
VIEW_SIZES = H = UI_LINE_H, S = UI_TEXT / 2, SH = UI_LINE_H / 2;
$(O)/AppView.cpp: $(S)/apps/AppView.cpp
	@mkdir -p $(dir $@)
	grep -qF '$(VIEW_SIZES)' $(S)/apps/AppView.cpp
	sed 's|$(VIEW_SIZES)|H = 16, S = 1, SH = 8;|' $(S)/apps/AppView.cpp > $@
$(O)/fw/apps/AppView.o: $(O)/AppView.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SMALL) $(INC) -c $(O)/AppView.cpp -o $@

$(O)/fw/%.o: $(S)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SMALL) $(INC) -c $< -o $@

$(O)/stub/%.o: $(H)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SMALL) $(INC) -c $< -o $@

# (the GFX path has spaces: no prerequisite, the library does not change)
$(O)/gfx/Adafruit_GFX.o:
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INC) -c "$(G)/Adafruit_GFX.cpp" -o $@

$(O)/live-x%.o: live.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(if $(filter 1,$(X)),,-DNO_X11) $(SMALL) $(INC) -c $< -o $@

# the window: Xlib alone, no firmware header (their names collide)
$(O)/xwin.o: xwin.cpp xwin.h
	@mkdir -p $(dir $@)
	$(CXX) -std=c++11 $(OPT) -c $< -o $@

# Then --probe (live.cpp's probeFromFile): PX 60.75 PY 60 of the picture is row 14, the third hole of the 1-30
# half, and 5 mm up is lifted; a line with OK 0 is no probe; so is a file gone stale. The first two files are dated
# years ahead, to be fresh however slow the run, the last years back. grep fails the check if the line is not there.
check: $(BIN)
	@rm -f $(O)/check-settings
	$(abspath $(BIN)) --headless 300 $(O)/check.ppm --settings $(O)/check-settings
	@printf '0 0 0 1 1 60.75 60 5 0 0 1 0\n' > $(O)/check-magnet && touch -t 203701010000 $(O)/check-magnet
	$(abspath $(BIN)) --headless 100 $(O)/check.ppm --probe $(O)/check-magnet | grep 'row 14 lifted'
	@printf '0 0 0 0 1 60.75 60 5 0 0 1 0\n' > $(O)/check-magnet && touch -t 203701010000 $(O)/check-magnet
	$(abspath $(BIN)) --headless 100 $(O)/check.ppm --probe $(O)/check-magnet | grep 'the firmware has none'
	@printf '0 0 0 1 1 60.75 60 5 0 0 1 0\n' > $(O)/check-magnet && touch -t 200001010000 $(O)/check-magnet
	$(abspath $(BIN)) --headless 100 $(O)/check.ppm --probe $(O)/check-magnet | grep 'the firmware has none'

clean:
	rm -rf $(O) testolomew testolomew-nox

-include $(shell find $(O) -name '*.d' 2>/dev/null)

.PHONY: fw menu check clean
