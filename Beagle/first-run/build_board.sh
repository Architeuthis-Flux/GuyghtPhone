#!/bin/sh
# Claude's: build Hubba and its two checks on the board from the sources just pushed, run the checks one after the
# other, and put the new program in place only if all of it is good. The running Hubba is not restarted here.
#   sh build_board.sh STAGE      the program in place is kept first as hubba.before-STAGE (not written over if it is there)
# The new program is made BESIDE the one in place (hubba.new) and moved there whole, after the checks: on 2026-12-25
# the board lost power in the middle of a build that wrote `hubba` itself, the file came back empty, and the panel
# stayed dark until the kept copy was put back by hand. The Makefile is not changed: its command is run with
# another name to write to.
stage=${1:?a name for the program that is there now: hubba.before-NAME}
cd ~/Hubba/Beagle || exit 1
rm -f /tmp/build.done hubba.new
[ -e hubba.before-$stage ] || cp -p hubba hubba.before-$stage
{
date
if make -q hubba; then echo "hubba is as new as its sources: not made again"; mk=0
else
  make -n hubba | sed 's/ -o hubba$/ -o hubba.new/' > /tmp/build.cmds
  if grep -q -- ' -o hubba.new$' /tmp/build.cmds; then nice sh -ex /tmp/build.cmds 2>&1; mk=$?
  else echo "make's command for hubba is not the one this script knows:"; cat /tmp/build.cmds; mk=1; fi
fi
[ $mk -eq 0 ] && { nice make -j1 check_tmag check_desk 2>&1; mk=$?; }
echo "make rc=$mk"
ok=no
if [ $mk -eq 0 ]; then
  nice ./check_tmag > /tmp/check_tmag.txt 2>&1; echo "check_tmag: $(tail -1 /tmp/check_tmag.txt)"
  nice ./check_desk > /tmp/check_desk.txt 2>&1
  grep -q passed /tmp/check_desk.txt || { grep "FAIL  " /tmp/check_desk.txt | cut -c1-160; echo "check_desk once more:"; nice ./check_desk > /tmp/check_desk.txt 2>&1; }
  echo "check_desk: $(tail -1 /tmp/check_desk.txt)"
  tail -1 /tmp/check_tmag.txt | grep -q passed && grep -q passed /tmp/check_desk.txt && ok=yes
fi
if [ $ok = yes ]; then
  sync
  if [ -s hubba.new ]; then mv hubba.new hubba && sync; fi
  echo "BUILT AND CHECKED: $(md5sum hubba | cut -c1-8), $(ls -l hubba | awk '{print $5}') bytes (before: hubba.before-$stage, $(md5sum hubba.before-$stage | cut -c1-8))"
else
  grep "FAIL  " /tmp/check_tmag.txt /tmp/check_desk.txt 2>/dev/null | cut -c1-200
  [ -e hubba.new ] && mv hubba.new hubba.failed-$stage
  echo "NOT GOOD: the program in place was not touched ($(md5sum hubba | cut -c1-8))"
fi
sync; date
} > /tmp/build.log 2>&1
echo $ok > /tmp/build.done; sync
