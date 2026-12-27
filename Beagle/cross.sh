#!/bin/sh
# Hubba for the board, compiled on the Mac and linked on the board (Kevin, 2026-12-20: "let's cross compile this on the
# mac to make uploads faster"). clang here, for aarch64 Linux, against the board's own headers (a copy of them in
# .cross/sysroot); the board's g++ only links, and runs the checks. A file is a second or two here; hubba.cpp was two
# and a half minutes there.
#
#   ./cross.sh sysroot     fetch the board's headers (once; again after the board's system is upgraded)
#   ./cross.sh             compile, send the sources and the objects, link there, run check_tmag and check_desk there
#                          (check_desk once more if it failed: its timing checks do under load), and put hubba in place
#                          if both passed. The program that was there stays beside it as hubba.before-cross.
#   ./cross.sh nocheck     the same without the checks on the board (run `make check` here first)
#
# BOARD (user@host) and DIR (the tree on the board) say where; SSH the ssh command. The flags are the Makefile's
# (CXXFLAGS, TOP, FIT_FLAGS): change them there and here. Testolomew's own objects (MagLocator.o and the rest) are
# the board's, built there from its copy of Testolomew: this stops if that copy is not the one here.
# After it: `echo reboot >> /run/hubba/say` on the board, or a restart from Settings, runs the new program.
set -e
cd "$(dirname "$0")"
BOARD=${BOARD:-${BOARD_USER:-debian}@fe80::647:7ff:fe2d:c6af%en14}
DIR=${DIR:-Hubba/Beagle}
SSH=${SSH:-ssh -o BatchMode=yes -o LogLevel=ERROR -o ConnectTimeout=8}
SYS=.cross/sysroot
OBJ=.cross/obj
T=../../Testolomew/src
OURS="MagLocator.o ZeroAudit.o MagOffsetFilter.o MagFit.o MagTracker.o TipModel.o SurfaceMap.o MmcFrame.o ProbeLeds.o"
# (the sources those nine are made of, and the headers fit.cpp takes from them: the same list on both machines)
SUM='cat $(find '$T'/magfit '$T'/common '$T'/mmclink '$T'/magarray '$T'/attiny_mmc '$T'/jos '$T'/board locator magarray probeled -type f \( -name "*.h" -o -name "*.cpp" -o -name "*.c" \) | LC_ALL=C sort) | cksum'

if [ "$1" = sysroot ]; then
  rm -rf $SYS && mkdir -p $SYS
  # (-h: the kernel's headers are links into /usr/lib/linux there, which would lead nowhere here)
  $SSH "$BOARD" 'tar czhf - -C / usr/include usr/lib/gcc/aarch64-linux-gnu/14/include usr/lib/gcc/aarch64-linux-gnu/14/crtbegin.o usr/lib/gcc/aarch64-linux-gnu/14/crtend.o usr/lib/gcc/aarch64-linux-gnu/14/crtbeginS.o usr/lib/gcc/aarch64-linux-gnu/14/crtendS.o 2>/dev/null' | tar xzf - -C $SYS
  echo "the board's headers are in $SYS: $(find $SYS -type f | wc -l | tr -d ' ') files"
  exit 0
fi
[ -d $SYS/usr/include ] || { echo "no headers yet: ./cross.sh sysroot"; exit 1; }

mkdir -p $OBJ
rm -f $OBJ/*.o
# rsync's way to the board: a script that takes whatever host rsync names for the board (the Mac's rsync cannot be
# given an address with colons in it, as the board's own on its USB network is)
printf '#!/bin/sh\n[ "$1" = "-l" ] && shift 2\nshift\nexec %s "%s" "$@"\n' "$SSH" "$BOARD" > .cross/rsh && chmod +x .cross/rsh
CXX="clang++ --target=aarch64-linux-gnu --sysroot=$SYS -std=c++17 -O2 -Wall -Wno-format -pthread"
TOP="-DHUBBA_TOP_KBPS=28000 -DHUBBA_UPRIGHT -Iboard -I../src"
FIT="-Ilocator -Imagarray -I$T/magfit -I$T/common -I$T/mmclink -I$T/magarray -I$T/attiny_mmc -I$T/jos -I$T/board -Iprobeled"
$CXX $TOP -c hubba.cpp -o $OBJ/hubba.o &
$CXX $FIT -c fit.cpp -o $OBJ/fit.o &
$CXX $FIT -c check_tmag.cpp -o $OBJ/check_tmag.o &
$CXX $TOP -c check_desk.cpp -o $OBJ/check_desk.o &
wait
for o in hubba fit check_tmag check_desk; do [ -s $OBJ/$o.o ] || { echo "$o did not compile"; exit 1; }; done
echo "compiled: $(ls -l $OBJ/*.o | awk '{s += $5} END {printf "%.1f MB", s / 1e6}')"

here=$(eval "$SUM")
there=$($SSH "$BOARD" "cd $DIR && $SUM")
[ "$here" = "$there" ] || { echo "Testolomew on the board is not the one here ($there, here $here): its objects would not fit these. Build there (make) or push Testolomew first."; exit 1; }

rsync -rc -e .cross/rsh --include='*.cpp' --include='*.h' --include='desk/' --include='desk/*.py' --include='desk/session' --include='desk/set' --exclude='*' ./ "board:$DIR/"
rsync -cz -e .cross/rsh $OBJ/hubba.o $OBJ/fit.o $OBJ/check_tmag.o $OBJ/check_desk.o "board:$DIR/x/"
$SSH "$BOARD" "cd $DIR && sh -s $1" <<EOF
set -e
g++ -pthread x/hubba.o x/fit.o $OURS -o hubba.new
if [ "\$1" != nocheck ]; then
  g++ -pthread x/check_tmag.o $OURS -o x/check_tmag
  g++ -pthread x/check_desk.o x/fit.o $OURS -o x/check_desk
  # (one after the other: check_desk's timing checks fail while check_tmag has a core beside them, as they did on the first run of this)
  nice ./x/check_tmag > /tmp/cross.check_tmag.txt 2>&1 || true
  tail -1 /tmp/cross.check_tmag.txt > /tmp/cross.check_tmag.end
  nice ./x/check_desk > /tmp/cross.check_desk.txt 2>&1 || true
  grep -q "passed" /tmp/cross.check_desk.txt || { grep "FAIL  " /tmp/cross.check_desk.txt | cut -c1-120; echo "check_desk once more:"; nice ./x/check_desk > /tmp/cross.check_desk.txt 2>&1 || true; }
  echo "check_tmag: \$(cat /tmp/cross.check_tmag.end)   check_desk: \$(tail -1 /tmp/cross.check_desk.txt)"
  grep -q "passed" /tmp/cross.check_tmag.end && grep -q "passed" /tmp/cross.check_desk.txt || { grep "FAIL  " /tmp/cross.check_tmag.txt /tmp/cross.check_desk.txt | cut -c1-160; echo "A CHECK FAILED: hubba.new is left beside, the program in place is untouched"; exit 1; }
fi
cp -p hubba hubba.before-cross && mv hubba.new hubba && sync
echo "IN PLACE: \$(md5sum hubba | cut -c1-8), \$(ls -l hubba | awk '{print \$5}') bytes"
EOF
