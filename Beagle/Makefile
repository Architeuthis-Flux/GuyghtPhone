# Hubba on the PocketBeagle 2. README.md says what is what.
#
# Anywhere:      make              the program (on the board: and both PRU firmwares)
#                make check        the program against a model of the PRUs, and the fit against a made-up magnet
# On the Mac:    make push         copy the source to the board (BEAGLE=user@host)
# On the board:  sudo make install the firmwares into /lib/firmware
#                sudo make check-pins   what the firmwares put on the pins (nothing wired to them)
#                sudo ./hubba      run it
#                sudo make service      run it now and at every start of the board (make no-service undoes it)
CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wno-format -pthread
# The menu's top data rate (../src/menu.h has the RP2350's 25,000): PRU0's least is 9 cycles a
# symbol, 27.8 Mbit/s, and a rate is never faster than asked, so 28,000 is what reaches it
TOP = -DHUBBA_TOP_KBPS=28000
# The panel stands on its side: the picture is 135 x 160, upright (../src/pixels.h). `make UPRIGHT=` for a panel lying down
UPRIGHT ?= -DHUBBA_UPRIGHT
TOP += $(UPRIGHT)
BEAGLE ?= GuyghtPhone@guyghtphone.local
# The fit is Testolomew's, compiled where it lies
TESTOLOMEW ?= ../../Testolomew
T := $(TESTOLOMEW)/src
# ...and so is the locator that runs it (magfit/MagLocator.cpp, with its zero audit and its zeros' filter). What it asks
# of the rest of Testolomew's firmware stands in locator/, found first: Arduino.h, Console.h, config.h, and MagArray.h, the
# sixteen TMAG5273s as the array it reads. No -Iboard here, ever: Hubba's board layer and these must not see each other
# (locator/Arduino.h), and board/pico/ would tell Testolomew's Platform.h that this is an RP2350.
FIT_FLAGS := -Ilocator -Imagarray -I$(T)/magfit -I$(T)/common -I$(T)/mmclink -I$(T)/magarray -I$(T)/attiny_mmc -I$(T)/jos -I$(T)/board -Iprobeled
LOCATOR := locator/Arduino.h locator/Console.h locator/config.h locator/MagArray.h magarray/MagArrayConfig.h tmag_pins.h magarray/MagLocator.h
FIT := fit.o MagLocator.o ZeroAudit.o MagOffsetFilter.o MagFit.o MagTracker.o TipModel.o SurfaceMap.o MmcFrame.o ProbeLeds.o
# The probe's light is Testolomew's too (probeled/ProbeLeds.cpp), but its LED arrays are sized for a breadboard's 512
# LEDs by a #define that cannot be set from outside, and the picture has 68 x 80 cells (fit.cpp: CELL). So the two
# files are COPIED here, that one number raised, every time Testolomew's change; nothing else of them is touched.
GLOW_LEDS := 5440
FIRMWARE := pru/hubba-data.out pru/hubba-scan.out
LINK := board/link.h pru/layout.h
MAIN := $(wildcard ../src/*.h) ../src/main.cpp board/Arduino.h $(LINK) fit.h desk.h toy.h toy_pins.h click.h

all: hubba $(if $(shell which clpru),$(FIRMWARE))

hubba: hubba.cpp $(MAIN) $(FIT)
	$(CXX) $(CXXFLAGS) $(TOP) -Iboard -I../src hubba.cpp $(FIT) -o $@
fit.o: fit.cpp fit.h tmag.h tmag_pins.h tilt.h toy_pins.h probeled/ProbeLeds.h $(LOCATOR)
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c fit.cpp
# Testolomew's MagArrayConfig.h has the levels, times and weights its locator goes by (which are to be Testolomew's, as
# they are) in one file with its own board's pins, sensor drivers and table (which are not Hubba's: locator/MagArray.h has
# the sixteen). So it is COPIED here less those, every time Testolomew's changes: three #include lines and the table, from
# its first line to its closing brace. The greps stop the build if any of the four is no longer there to take out, or
# if a row of the table is left.
CONFIG_TABLE := static const MagSensorPlace magSensorPlaces\[ MAG_SENSOR_COUNT \] = {
magarray/MagArrayConfig.h: $(T)/magarray/MagArrayConfig.h Makefile
	mkdir -p magarray
	grep -q '^#include "BoardPins.h"$$' $< && grep -q '^#include "MMC56x3.h"$$' $< && grep -q '^#include "TMAG5273.h"$$' $< && grep -q '^$(CONFIG_TABLE)$$' $<
	sed -e '/^#include "BoardPins.h"$$/d' -e '/^#include "MMC56x3.h"$$/d' -e '/^#include "TMAG5273.h"$$/d' -e '/^$(CONFIG_TABLE)$$/,/^};$$/d' $< > $@
	! grep -q 'PIN_MAG_SCL' $@
# Testolomew's locator PACES its cold starts (the search over the whole board when there is no track to start from): a
# slice of one every 25 ms, and after two that were refused none for 400 ms (2 s after four). That is for its own board's
# supply and its LCD's backlight (MagLocator.h says so), not for the fit. Here it made the pointer late: on the recorded
# sessions of 2026-12-12 a probe coming in was shown 0.1 to 0.6 s after the fit that was here before showed it. This
# board has the time (timed on it, the second recording replayed: a round 1.3 ms on average with the probe there, 1.8 ms
# when no fit holds and a slice runs every round; a round is 10 ms): a slice every round, no wait. Two #defines
# that cannot be set from outside, so the two files are COPIED, as ProbeLeds' are; the greps stop the build if a line is gone.
# A third change in the copy, Hubba's own: surfaceAt() also asks a function what a dense grid of the glass adds there
# (fit.cpp, "The glass, dense": locator.surfaceMore). Until 2026-12-13 that was typed into the copy, and this rule,
# run again because the Makefile had changed, took it out: the build then stops at fit.cpp, which is the better end.
SURFACE_AT := float surfaceAt( float x, float y ) const { return boardZ + surfaceMapOffset( &surfaceMap, x, y );
magarray/MagLocator.h: $(T)/magfit/MagLocator.h Makefile
	mkdir -p magarray && sed -e 's/^#define MAGLOC_COLD_SLICE_MS 25$$/#define MAGLOC_COLD_SLICE_MS 0/' -e 's/^#define MAGLOC_COLD_RETRY_MS 400$$/#define MAGLOC_COLD_RETRY_MS 0/' \
	  -e 's/$(SURFACE_AT)/float ( *surfaceMore )( float x, float y ) = nullptr; float surfaceAt( float x, float y ) const { return boardZ + surfaceMapOffset( \&surfaceMap, x, y ) + ( surfaceMore ? surfaceMore( x, y ) : 0.0f );/' $< > $@
	grep -q '^#define MAGLOC_COLD_SLICE_MS 0$$' $@ && grep -q '^#define MAGLOC_COLD_RETRY_MS 0$$' $@ && grep -q 'surfaceMore ? surfaceMore( x, y )' $@
magarray/MagLocator.cpp: $(T)/magfit/MagLocator.cpp
	mkdir -p magarray && cp $< $@
MagLocator.o: magarray/MagLocator.cpp $(LOCATOR)
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
ZeroAudit.o: $(T)/magfit/ZeroAudit.cpp $(T)/magfit/ZeroAudit.h
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
MagOffsetFilter.o: $(T)/magfit/MagOffsetFilter.cpp $(T)/magfit/MagOffsetFilter.h
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
# Two more numbers of it are raised in the copy (Kevin, 2026-12-13: "widen the choices so we can pick crazy large ones
# for things like spot by speed and sparkle"): the widest a spot may be, along and across, four times Testolomew's (on a
# breadboard a spot wider than three rows is no pointer; on a panel of 135 by 160 it is a look). NOT raised: how many
# hundreds of mm/s "spot by speed" counts (PROBELED_SPOT_SPEED_MAX, 4). At ten times that, for an hour of 2026-12-13,
# the spot he already had (spot 0.2, by speed 3.4) went on widening past 400 mm/s, to three times its width in a fast
# sweep, at the boost's full brightness, with no lever touched; with it at 4 and the levers where they were, nothing
# is wider than it was, and "spot by speed" at 40 still reaches the widest. The greps stop the build if a line is no
# longer there to change.
probeled/ProbeLeds.h: $(T)/probeled/ProbeLeds.h Makefile
	mkdir -p probeled && sed -e 's/^#define PROBELED_MAX 512$$/#define PROBELED_MAX $(GLOW_LEDS)/' \
	  -e 's/^#define PROBELED_MAX_SIGMA_ROWS 3.0f/#define PROBELED_MAX_SIGMA_ROWS 12.0f/' -e 's/^#define PROBELED_MAX_SIGMA_ACROSS_MM 7.0f/#define PROBELED_MAX_SIGMA_ACROSS_MM 28.0f/' $< > $@
	grep -q '^#define PROBELED_MAX $(GLOW_LEDS)$$' $@ && grep -q '^#define PROBELED_MAX_SIGMA_ROWS 12.0f' $@ && grep -q '^#define PROBELED_MAX_SIGMA_ACROSS_MM 28.0f' $@ && grep -q '^#define PROBELED_SPOT_SPEED_MAX 4.0f' $@
probeled/ProbeLeds.cpp: $(T)/probeled/ProbeLeds.cpp
	mkdir -p probeled && cp $< $@
ProbeLeds.o: probeled/ProbeLeds.cpp probeled/ProbeLeds.h
	$(CXX) $(CXXFLAGS) -c $< -o $@
MagFit.o: $(T)/magfit/MagFit.cpp
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
MmcFrame.o: $(T)/mmclink/MmcFrame.cpp
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
MagTracker.o: $(T)/magfit/MagTracker.cpp $(T)/magfit/MagTracker.h
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
TipModel.o: $(T)/magfit/TipModel.cpp
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<
SurfaceMap.o: $(T)/magfit/SurfaceMap.cpp $(T)/magfit/SurfaceMap.h
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) -c $<

pru/hubba-%.out: pru/%.asm pru/layout.h pru/pru.cmd
	cd pru && clpru -v3 --endian=little --output_file=$*.obj $*.asm && clpru -v3 -z --entry_point=main --disable_auto_rts -o hubba-$*.out pru.cmd $*.obj
install: $(FIRMWARE)
	cp $(FIRMWARE) /lib/firmware/

check_model: check_model.cpp $(MAIN)
	$(CXX) $(CXXFLAGS) $(TOP) -Iboard -I../src check_model.cpp -o $@
check_fit: check_fit.cpp $(FIT)
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) check_fit.cpp $(FIT) -o $@
check_pins: check_pins.cpp $(LINK)
	$(CXX) $(CXXFLAGS) check_pins.cpp -o $@
check_desk: check_desk.cpp $(MAIN) $(FIT)
	$(CXX) $(CXXFLAGS) $(TOP) -Iboard -I../src check_desk.cpp $(FIT) -o $@
check_tmag: check_tmag.cpp fit.cpp fit.h tmag.h tmag_pins.h tilt.h toy_pins.h $(FIT)
	$(CXX) $(CXXFLAGS) $(FIT_FLAGS) check_tmag.cpp $(filter-out fit.o,$(FIT)) -o $@ # (it has fit.cpp in it: check_tmag.cpp says why)
check: check_model check_fit check_desk check_tmag
	./check_model
	./check_fit
	./check_desk
	./check_tmag
check-fit: check_fit
	./check_fit
check-pins: check_pins install
	./check_pins

# -c and no -t: the board's clock is not the Mac's, and make goes by the files' times
push:
	rsync -rc --exclude=.DS_Store --exclude='*.o' --exclude='*.obj' --exclude='*.out' --exclude=data --exclude=hubba --exclude=check_model --exclude=check_fit --exclude=check_desk --exclude=check_tmag --exclude=check_pins --exclude=testolomew/build --exclude=probeled --exclude=magarray --exclude=desk/mlvwm ../src ../Beagle ../tools $(BEAGLE):GuyghtPhone/
	cd $(TESTOLOMEW) && rsync -rc --relative src/magfit/MagFit.cpp src/magfit/MagFit.h src/magfit/MagTracker.cpp src/magfit/MagTracker.h src/magfit/TipModel.cpp src/magfit/TipModel.h src/magfit/SurfaceMap.cpp src/magfit/SurfaceMap.h src/common/Vec3.h src/mmclink/MmcFrame.cpp src/mmclink/MmcFrame.h \
	  src/magarray/MMC56x3Codes.h src/attiny_mmc/MmcBench.h src/probeled/ProbeLeds.cpp src/probeled/ProbeLeds.h \
	  src/magfit/MagLocator.cpp src/magfit/MagLocator.h src/magfit/MagProbeFix.h src/magfit/ZeroAudit.cpp src/magfit/ZeroAudit.h src/magfit/MagOffsetFilter.cpp src/magfit/MagOffsetFilter.h \
	  src/magarray/MagArrayConfig.h src/jos/JumperlOS.h src/board/Platform.h $(BEAGLE):Testolomew/

# All of Testolomew that testolomew/ builds from (its whole UI, through its tools/hostsim): on the Mac
push-testolomew:
	cd $(TESTOLOMEW) && rsync -rc --relative --exclude=.DS_Store --exclude='build*' --exclude=sim --exclude='sim-*' --exclude='*.o' --exclude='*.d' --exclude='*.png' --exclude='out*' --exclude=__pycache__ \
	  --exclude=drawtest --exclude=navtest --exclude=pencil --exclude=sensors --exclude=soak \
	  src tools/hostsim ".pio/libdeps/testolomew/Adafruit GFX Library" ".pio/libdeps/testolomew/Adafruit BusIO" $(BEAGLE):Testolomew/

# Hubba at every start of the board (as root, on the board), and not
service: hubba install
	-systemctl disable hubba.service 2>/dev/null
	sed 's|@DIR@|$(CURDIR)|g' hubba.service > /etc/systemd/system/hubba.service
	systemctl daemon-reload
	systemctl mask --now serial-getty@ttyGS0.service
	systemctl enable hubba.service
	systemctl restart hubba.service
no-service:
	-systemctl disable --now hubba.service
	rm -f /etc/systemd/system/hubba.service
	systemctl unmask serial-getty@ttyGS0.service
	systemctl daemon-reload

# The desktop on the panel (desk/README.md), on the board. mlvwm, the window manager, is built
# from the source kept in desk/mlvwm-src, with its title bars at about half height (the menu bar is its own 20 pixels)
MLVWM := -DTITLE_HEIGHT=11 -DBOXSIZE=7 -DVERSION='"0.9.4"' -DCONFIGNAME='".mlvwmrc"' -DMLVWMLIBDIR='"/usr/local/lib/mlvwm"'
DESK_USER ?= $(shell stat -c %U . 2>/dev/null)
desk: desk/mlvwm
desk/mlvwm: $(wildcard desk/mlvwm-src/mlvwm/*.c desk/mlvwm-src/mlvwm/*.h)
	cd desk/mlvwm-src/mlvwm && $(CC) -O2 -std=gnu89 -fpermissive -w $(MLVWM) *.c -o ../../mlvwm -lXpm -lXext -lX11
desk-packages: # (as root, with the internet: README says how the board borrows the Mac's)
	apt-get install -y --no-install-recommends xvfb xfonts-base x11-utils x11-apps xterm xdotool python3-xlib libx11-dev libxext-dev libxpm-dev
desk-service: desk/mlvwm
	sed -e 's|@DIR@|$(CURDIR)|g' -e 's|@USER@|$(DESK_USER)|g' -e 's|@HOME@|$(shell getent passwd $(DESK_USER) | cut -d: -f6)|g' desk/guyghtos.service > /etc/systemd/system/guyghtos.service
	systemctl daemon-reload
	systemctl enable guyghtos.service
	systemctl restart guyghtos.service
no-desk-service:
	-systemctl disable --now guyghtos.service
	rm -f /etc/systemd/system/guyghtos.service
	systemctl daemon-reload

# the desktop's logo pictures and the start-up pictures, from desk/art/ (on the Mac: it needs PIL)
desk/boot.bin: desk/art.py desk/art/mark.png desk/art/wordmark.png
	python3 desk/art.py

# the wiring drawings, from the pin table
wiring.html: wiring.py board/link.h
	python3 wiring.py > $@
tmag-wiring.html: tmag_wiring.py tmag_pins.h
	python3 tmag_wiring.py > $@
controls-wiring.html: controls_wiring.py toy_pins.h board/link.h
	python3 controls_wiring.py > $@
power-guide.html: power_guide.py wiring.py controls_wiring.py toy_pins.h board/link.h $(wildcard power-guide/*.jpg)
	python3 power_guide.py > $@
# every Python part of the desktop that checks itself (no X server, no board): the probe's rules, the list apps, Paint and the toys
check-desk-apps:
	@for f in probe battery listapp settings files diag calibrate warm paint picker sand bricks dream glow lightsdk tools motion buttons; do python3 desk/$$f.py --check || exit 1; done
	@$(MAKE) -s -C sand check | tail -1

clean:
	rm -rf hubba check_model check_fit check_desk check_tmag check_pins *.o pru/*.obj pru/*.out probeled magarray

.PHONY: all install check check-fit check-pins push push-testolomew clean service no-service desk desk-packages desk-service no-desk-service
