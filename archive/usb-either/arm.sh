#!/bin/sh
# As the board's user, after install.sh has been run with sudo:   sh ~/Hubba/Beagle/usb-either/arm.sh
# Puts the both-ports overlay in the boot file's Hubba entry, in the header-only overlay's place (nothing takes effect
# before the next start), with trial.sh armed first: no computer on either port in five minutes, and today's boot file
# (the header's port alone) is back.
set -e
B=/boot/firmware; D=$(cd "$(dirname "$0")" && pwd); T=/tmp/usbeither; mkdir -p $T
[ "$(systemctl is-enabled hubba-usb-either.service 2>/dev/null)" = enabled ] && cmp -s "$D/hubba-usb-either" /usr/local/sbin/hubba-usb-either \
  || { echo "NOT ARMED: hubba-usb-either is not installed as it is here (sudo sh $D/install.sh)"; exit 1; }
grep -q "^    fdtoverlays .*/overlays/hubba-usb-header.dtbo" $B/extlinux/extlinux.conf || { echo "NOT ARMED: the boot file does not name the header overlay"; exit 1; }
dtc -@ -I dts -O dtb -o $T/hubba-usb-either.dtbo "$D/hubba-usb-either.dtso"
cp "$D/trial.sh" "$HOME/usb-either-trial.sh"; chmod +x "$HOME/usb-either-trial.sh"
echo "@reboot $HOME/usb-either-trial.sh" | crontab -
cp $T/hubba-usb-either.dtbo $B/overlays/hubba-usb-either.dtbo
cp -p $B/extlinux/extlinux.conf $B/extlinux/extlinux.conf.before-usb-either
sed -i 's|^\(    fdtoverlays .*\)/overlays/hubba-usb-header.dtbo|\1/overlays/hubba-usb-either.dtbo|' $B/extlinux/extlinux.conf
sync
echo "crontab: $(crontab -l)"
grep -n "^    fdtoverlays" $B/extlinux/extlinux.conf
echo "lines that differ from the file of before: $(diff $B/extlinux/extlinux.conf.before-usb-either $B/extlinux/extlinux.conf | grep -c '^[<>]')"
# the very files the boot will use, tried on a copy of the device tree
cp $B/ti/k3-am62-pocketbeagle2.dtb $T/base.dtb
fdtoverlay -i $T/base.dtb -o $T/tried.dtb $(sed -n '/^label hubba/,$p' $B/extlinux/extlinux.conf | grep "^    fdtoverlays" | sed 's|^    fdtoverlays ||; s|/overlays/|'$B'/overlays/|g')
echo "with them: usb0 $(fdtget -t s $T/tried.dtb /bus@f0000/dwc3-usb@f900000/usb@31000000 dr_mode), usb1 $(fdtget -t s $T/tried.dtb /bus@f0000/dwc3-usb@f910000/usb@31100000 dr_mode) $(fdtget -t s $T/tried.dtb /bus@f0000/dwc3-usb@f910000/usb@31100000 maximum-speed)"
