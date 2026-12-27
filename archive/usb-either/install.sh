#!/bin/sh
# Kevin's to run, once:   sudo sh ~/Hubba/Beagle/usb-either/install.sh
# Puts hubba-usb-either in /usr/local/sbin and its unit in /etc/systemd/system, and turns the unit on. Nothing changes
# until the boot file names the hubba-usb-either overlay: with one device port the program says so and ends.
# To take it out again:   sudo systemctl disable hubba-usb-either; sudo rm /usr/local/sbin/hubba-usb-either /etc/systemd/system/hubba-usb-either.service
set -e
[ "$(id -u)" = 0 ] || { echo "run it with sudo"; exit 1; }
D=$(dirname "$0")
install -m 755 "$D/hubba-usb-either" /usr/local/sbin/hubba-usb-either
install -m 644 "$D/hubba-usb-either.service" /etc/systemd/system/hubba-usb-either.service
systemctl daemon-reload
systemctl enable hubba-usb-either.service
systemctl start hubba-usb-either.service
sleep 6
journalctl -u hubba-usb-either -n 3 --no-pager -o cat
echo "installed"
