#!/bin/bash
# Claude's (2026-12-23): this board's card, raw, to standard output, compressed, for a clone written on the Mac
# (clone_card.py there reads it). Root.
#
#   clone.sh             the whole card. Hubba and the desktop must be stopped first (/tmp is on the card); both are
#                        started again at the end. The root file system is FROZEN while the card is read, so the copy
#                        is of one moment and needs no repair; it is thawed at the end, at any failure here, and by a
#                        guard after four hours whatever happens (the guard leaves /run/clone.guard-fired: a copy it
#                        cut into is not of one moment). While frozen nothing can be written to the card and no new
#                        login gets in: a pulled plug then loses nothing (all of it was flushed at the freeze).
#   clone.sh --slice N   a rehearsal: the first N blocks of 4 MiB, nothing stopped or frozen.
#
# Its sum of what it read: /run/clone.sha256; its commands' results: /run/clone.done ("0 0 0" is good).
set -u
exec 3>&1 1>&2                      # only the card's bytes may reach the stream
dev=/dev/mmcblk1
rm -f /run/clone.sha256 /run/clone.done
stream() { dd if=$dev bs=4M "$@" status=none | tee >(sha256sum | cut -d' ' -f1 > /run/clone.sha256) | zstd -9 -T2 -q -c >&3; rc="${PIPESTATUS[*]}"; }

if [ "${1:-}" = --slice ]; then
  stream count="$2"; echo "$rc" > /run/clone.done; [ "$rc" = "0 0 0" ]; exit
fi

for s in hubba-desk hubba; do
  systemctl is-active -q $s && { echo "clone.sh: $s is running: stop it first"; exit 2; }
done
timers="dpkg-db-backup.timer logrotate.timer"      # the two that would fall due inside the read, and hang on a frozen root
thaw() { fsfreeze -u / 2>/dev/null; mount -o remount,rw /boot/firmware 2>/dev/null; }
after() { thaw; journalctl --flush; systemctl start $timers hubba.service hubba-desk.service; }
trap after EXIT
rm -f /run/clone.guard-fired
setsid bash -c 'sleep 14400; : > /run/clone.guard-fired; fsfreeze -u /; mount -o remount,rw /boot/firmware' > /dev/null 2>&1 < /dev/null &
guard=$!
systemctl stop $timers
journalctl --relinquish-var         # the journal to memory, so journald does not hang on the frozen root
sync
mount -o remount,ro /boot/firmware || { echo "clone.sh: the boot partition would not go read-only"; kill -- -$guard; exit 3; }
fsfreeze -f / || { echo "clone.sh: the root would not freeze"; kill -- -$guard; exit 4; }
stream
kill -- -$guard 2>/dev/null
[ -e /run/clone.guard-fired ] && rc="$rc guard-fired"
echo "$rc" > /run/clone.done
trap - EXIT; after
[ "$rc" = "0 0 0" ]
