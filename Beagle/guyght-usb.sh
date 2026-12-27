#!/bin/sh
# Guyght Phone: both USB sockets as device ports, each a network card (for Windows, a Mac and Linux), a serial port
# and a little drive that says how to get in (Kevin, 2026-12-20). Root's part of it, to be run ON THE BOARD:
#
#   sudo sh ~/Hubba/Beagle/guyght-usb.sh --go      install: nothing changes until the board is next started
#   sudo sh ~/Hubba/Beagle/guyght-usb.sh --undo    take it out again (the image's own gadget script from the next start)
#   sh ~/Hubba/Beagle/guyght-usb.sh                say what --go would do
#
# It puts in:
#   /usr/local/sbin/guyght-usb-gadgets    (beside this file; its head says what it makes and why)
#   a drop-in that has bb-usb-gadgets.service run that instead of the image's script
#   usb0.network to usb3.network           the four cards' networks: the board at 192.168.7.2 (the case socket, Windows),
#                                          .6.2 (the case socket, Mac and Linux), .8.2 and .9.2 (the board's own USB-C
#                                          socket), handing the computer an address on each, and no way out to the
#                                          internet through the board (no router, no DNS said). The image's usb0.network
#                                          is kept beside it as usb0.network.before-guyght.
#   /usr/local/share/guyght/start.img     the drive: usb-drive/ beside this file, with this board's name, this tree's
#                                          place and its user written into "START HERE.html". Made again at every --go:
#                                          run it again after the names change (guyghtphone.sh).
# It does NOT touch the device tree (hubba-usb-header.dtso; the boot folder is the user's to write). The overlay that
# makes both ports devices needs this in FIRST: without it the image's script finds two controllers and makes no gadget.
here=$(cd "$(dirname "$0")" && pwd)
dropin=/etc/systemd/system/bb-usb-gadgets.service.d/guyght.conf
net=/etc/systemd/network
img=/usr/local/share/guyght/start.img
PATH=/usr/sbin:/usr/bin:/sbin:/bin
case "$1" in
--go)
  [ "$(id -u)" = 0 ] || { echo "root does this: sudo sh $0 --go"; exit 1; }
  install -o root -g root -m 755 "$here/guyght-usb-gadgets" /usr/local/sbin/guyght-usb-gadgets || exit 1
  mkdir -p "$(dirname $dropin)"
  printf '[Unit]\nConditionFileIsExecutable=\nConditionFileIsExecutable=/usr/local/sbin/guyght-usb-gadgets\n\n[Service]\nExecStart=\nExecStart=/usr/local/sbin/guyght-usb-gadgets\nExecStop=\nExecStop=/usr/local/sbin/guyght-usb-gadgets stop\n' > $dropin
  [ -f $net/usb0.network.before-guyght ] || cp -p $net/usb0.network $net/usb0.network.before-guyght
  n=0
  for third in 7 6 8 9; do
    printf '[Match]\nName=usb%d\n\n[Link]\nRequiredForOnline=no\n\n[Network]\nAddress=192.168.%d.2/24\nDHCPServer=yes\nLinkLocalAddressing=ipv6\n\n[DHCPServer]\nPoolOffset=1\nPoolSize=4\nEmitDNS=no\nEmitRouter=no\nEmitTimezone=no\n' $n $third > $net/usb$n.network
    n=$((n + 1))
  done
  # the drive: a 4 MB FAT image with the page on it, the names put in
  user=$(stat -c %U "$here")
  pass="Ask Kevin for the password."
  [ "$user" = GuyghtPhone ] && pass='The password is the one the rename script set.'
  work=$(mktemp -d) && mkdir -p "$(dirname $img)" $work/mnt $work/files &&
    for f in "$here"/usb-drive/*; do
      sed -e "s|@HOST@|$(hostname | tr 'A-Z' 'a-z')|g" -e "s|@USER@|$user|g" -e "s|@TREE@|$here|g" -e "s|@PASS@|$pass|g" "$f" > "$work/files/$(basename "$f")"
    done &&
    truncate -s 4M $work/start.img && mkfs.vfat -n GUYGHT $work/start.img > /dev/null &&
    mount -o loop $work/start.img $work/mnt && cp "$work"/files/* $work/mnt/ && umount $work/mnt &&
    mv $work/start.img $img && chmod 644 $img && echo "the drive: $img ($(ls "$here/usb-drive" | wc -l) files, for $user at $(hostname | tr 'A-Z' 'a-z').local)" ||
    echo "THE DRIVE WAS NOT MADE: the gadgets will have none"
  rm -rf $work
  systemctl daemon-reload
  echo "in. Nothing has changed yet: the gadget that is running stays until the board is next started."
  systemctl cat bb-usb-gadgets.service | grep -E "^Exec|^Condition"
  ;;
--undo)
  [ "$(id -u)" = 0 ] || { echo "root does this: sudo sh $0 --undo"; exit 1; }
  rm -f $dropin /usr/local/sbin/guyght-usb-gadgets $net/usb1.network $net/usb2.network $net/usb3.network $img
  [ -f $net/usb0.network.before-guyght ] && mv $net/usb0.network.before-guyght $net/usb0.network
  rmdir "$(dirname $dropin)" "$(dirname $img)" 2>/dev/null
  systemctl daemon-reload
  echo "out: the image's own gadget script from the next start (with BOTH ports as devices in the device tree that makes none: take the overlay back first)."
  ;;
*)
  echo "would install $here/guyght-usb-gadgets as /usr/local/sbin/guyght-usb-gadgets, write $dropin, $net/usb0.network to usb3.network (the image's usb0.network kept beside it) and $img from $here/usb-drive, and reload systemd. Nothing changes until the next start. sudo sh $0 --go"
  ;;
esac
