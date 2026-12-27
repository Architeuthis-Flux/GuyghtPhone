#!/bin/sh
# ONE-SHOT, armed by arm.sh as the user's "@reboot" line. Both USB ports were made device ports
# (/boot/firmware/overlays/hubba-usb-either.dtbo). If no computer has found the board on either of them five minutes
# after a start, the boot file of before (the header's port alone) goes back and the board restarts.
# Either way this takes itself away: its line in the crontab, then this file.
B=/boot/firmware/extlinux
[ -f "$B/extlinux.conf.before-usb-either" ] || exit 0
was=; n=0; found=
while [ $n -lt 60 ]; do
  state=$(for u in /sys/class/udc/*; do echo "${u##*/} $(cat $u/state)"; done 2>/dev/null | tr '\n' ';')
  [ "$state" = "$was" ] || { echo "$(date +%T) either: ${state:-no device port}" >> "$HOME/usb-trial.log"; was=$state; }
  case $state in *configured*) found=1; break;; esac
  n=$((n+1)); sleep 5
done
crontab -r
if [ -n "$found" ]; then
  echo "$(date) either: a computer found the board ($state): kept" >> "$HOME/usb-trial.log"
else
  echo "$(date) either: nobody found the board in five minutes (${state:-no device port}): the boot file of before goes back, and a restart" >> "$HOME/usb-trial.log"
  cp "$B/extlinux.conf.before-usb-either" "$B/extlinux.conf" && sync && echo reboot >> /run/hubba/say
fi
rm -f "$0"
