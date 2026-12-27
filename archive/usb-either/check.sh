#!/bin/sh
# The check of hubba-usb-either, on a pretend tree (any machine, no root):   sh check.sh
T=$(mktemp -d); D=$(cd "$(dirname "$0")" && pwd); trap 'rm -rf "$T"' EXIT
mkdir -p $T/g/g_multi/strings/0x409 $T/g/g_multi/configs/c.1 $T/u/31100000.usb
for f in idVendor idProduct bcdDevice bcdUSB bDeviceClass bDeviceSubClass bDeviceProtocol strings/0x409/manufacturer strings/0x409/product; do echo "$f" > $T/g/g_multi/$f; done
echo SER > $T/g/g_multi/strings/0x409/serialnumber; : > $T/g/g_multi/UDC; : > $T/g/g_multi/configs/c.1/ncm.usb0
one=$(G=$T/g U=$T/u WAIT=0 sh "$D/hubba-usb-either" 2>/dev/null)
[ "$one" = "one device port: nothing to do" ] && [ ! -s $T/g/g_multi/UDC ] && [ ! -d $T/g/g_usbc ] || { echo "FAILED: one device port and it did something"; exit 1; }
mkdir $T/u/31000000.usb
G=$T/g U=$T/u WAIT=0 sh "$D/hubba-usb-either" >/dev/null 2>&1
[ "$(cat $T/g/g_multi/UDC)" = 31100000.usb ] && [ "$(cat $T/g/g_usbc/UDC)" = 31000000.usb ] && [ -L $T/g/g_usbc/configs/c.1/ncm.usb1 ] \
  && [ "$(cat $T/g/g_usbc/strings/0x409/serialnumber)" = SERC ] && [ "$(cat $T/g/g_usbc/idVendor)" = idVendor ] || { echo "FAILED: two device ports"; exit 1; }
echo bound > $T/g/g_multi/UDC; G=$T/g U=$T/u WAIT=0 sh "$D/hubba-usb-either" >/dev/null 2>&1   # a second run leaves what is bound
[ "$(cat $T/g/g_multi/UDC)" = bound ] || { echo "FAILED: it rebound a bound gadget"; exit 1; }
echo ok
