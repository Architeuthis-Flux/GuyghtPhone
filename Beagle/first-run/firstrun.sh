#!/bin/sh
# Claude's: Hubba's own report every second for a minute with the pictures back to back at rate 90, and top's
# threads. Puts the rate back as it was, however it ends.   firstrun.sh LABEL   -> /tmp/firstrun-LABEL.txt
out=/tmp/firstrun-$1.txt
was=$(cat /run/hubba/desk)
set -- $was
[ $# -eq 4 ] || { echo "the desk file is not four words: '$was'"; exit 1; }
trap 'echo "$was" > /run/hubba/desk' EXIT INT TERM
pid=$(pidof hubba) || { echo "no hubba"; exit 1; }
sleep 6
{
echo "=== $(date) $(md5sum ~/Hubba/Beagle/hubba | cut -c1-8) boot $(cat /proc/sys/kernel/random/boot_id) desk was '$was'"
echo "$1 $2 $3 90" > /run/hubba/desk
python3 /tmp/b2b.py 75 > /tmp/b2b.out 2>&1 &
sleep 5
top -H -b -n 2 -d 30 -p $pid > /tmp/firstrun.top 2>&1 &
i=0; while [ $i -lt 60 ]; do echo "--- $i"; cat /tmp/hubba-status; i=$((i + 1)); sleep 1; done
wait
echo "=== b2b: $(cat /tmp/b2b.out)"
echo "=== top -H, the second 30 s"; awk '/^top/{n++} n==2' /tmp/firstrun.top | head -24
echo "=== cpufreq"; cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq | tr '\n' ' '; echo
echo "=== threads"; ps -L -o tid,psr,cls,rtprio,pcpu,comm -p $pid
} > $out 2>&1
echo "$was" > /run/hubba/desk
echo "done: $out, desk file again '$(cat /run/hubba/desk)'"
