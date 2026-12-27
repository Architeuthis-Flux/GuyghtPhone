#!/bin/sh
# Claude's: the Makefile's `push`, by hand, to the new board at its USB address while it is still the card's first user and
# ~/Hubba (the Makefile's own target is the renamed one). More is left out than `make push` leaves out: what the
# board never had and does not build from, and the Mac's own built files.   push_board.sh [-n]
cd "$(dirname "$0")/.." || exit 1
SSH="ssh -o BatchMode=yes -o LogLevel=ERROR -o ConnectTimeout=8 -o HostKeyAlias=fe80::647:7ff:fe2d:c6af%en14"
rsync -rc $1 --itemize-changes -e "$SSH" --exclude=.DS_Store --exclude='*.o' --exclude='*.obj' --exclude='*.out' --exclude=data --exclude=hubba \
  --exclude=check_model --exclude=check_fit --exclude=check_desk --exclude=check_tmag --exclude=check_pins --exclude=testolomew/build \
  --exclude=probeled --exclude=magarray --exclude=desk/mlvwm \
  --exclude=.cross --exclude=pocketbeagle-2-main --exclude=tablet_touch_data --exclude=known-good --exclude=__pycache__ \
  --exclude=check_sand --exclude=sand/sand --exclude='*.before-*' \
  --exclude=check_kit --exclude=check_circuit --exclude=circuit/circuit --exclude=check_semi --exclude=semi/semi --exclude=shots \
  ../src ../Beagle ../tools ${BOARD_USER:-debian}@${BBN_HOST:-192.168.9.2}:Hubba/
cd ../../Testolomew && rsync -rc $1 --itemize-changes --relative -e "$SSH" src/magfit/MagFit.cpp src/magfit/MagFit.h src/magfit/MagTracker.cpp src/magfit/MagTracker.h src/magfit/TipModel.cpp src/magfit/TipModel.h src/magfit/SurfaceMap.cpp src/magfit/SurfaceMap.h src/common/Vec3.h src/mmclink/MmcFrame.cpp src/mmclink/MmcFrame.h \
  src/magarray/MMC56x3Codes.h src/attiny_mmc/MmcBench.h src/probeled/ProbeLeds.cpp src/probeled/ProbeLeds.h \
  src/magfit/MagLocator.cpp src/magfit/MagLocator.h src/magfit/MagProbeFix.h src/magfit/ZeroAudit.cpp src/magfit/ZeroAudit.h src/magfit/MagOffsetFilter.cpp src/magfit/MagOffsetFilter.h \
  src/magarray/MagArrayConfig.h src/jos/JumperlOS.h src/board/Platform.h ${BOARD_USER:-debian}@${BBN_HOST:-192.168.9.2}:Testolomew/
