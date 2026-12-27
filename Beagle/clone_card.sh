#!/bin/bash
# Copy the board's microSD card to another, whole, with the Mac's card readers.
#
#   Beagle/clone_card.sh copy                       both cards in readers at once: old -> new
#   Beagle/clone_card.sh read  ~/hubba-card.img     one reader: the card in it -> a file
#   Beagle/clone_card.sh write ~/hubba-card.img     ...and the file -> the card in it
#
# Shut the board down first (sudo poweroff) and take its card out. Afterwards start the board
# from the new card; if that card is bigger, on the board:
#     sudo growpart /dev/mmcblk1 3 && sudo resize2fs /dev/mmcblk1p3
# The new card must be at least as big as the old. Everything on it is replaced.
# Keep the old card as it is until the board has started from the new one and looks right.
# It asks for your password (sudo): reading and writing a whole disk needs it.
set -euo pipefail
usage() { sed -n 2,14p "$0"; exit 2; }
[ $# -ge 1 ] || usage
case "$1" in copy) [ $# -eq 1 ] || usage ;; read | write) [ $# -eq 2 ] || usage ;; *) usage ;; esac
# The cards: physical disks that are removable media and no bigger than 300 GB, in a USB
# reader or the Mac's own SD slot (which macOS calls internal). Never the Mac's own disk: that is fixed.
disks=()
while read -r d; do
  info=$(diskutil info "$d")
  echo "$info" | grep -q "Removable Media: *Removable" || continue
  [ "$(echo "$info" | awk -F'[()]' '/Disk Size/ {print $2}' | awk '{print $1}')" -le 300000000000 ] || continue
  disks+=("$d")
done < <(diskutil list physical | awk '/^\/dev\/disk/ {print $1}')
bytes() { diskutil info "$1" | awk -F'[()]' '/Disk Size/ {print $2}' | awk '{print $1}'; }
gb() { echo $(($(bytes "$1") / 1000000000)); }

if [ "$1" = copy ]; then
  [ ${#disks[@]} -eq 2 ] || { echo "Expected two cards in readers, found ${#disks[@]}: ${disks[*]-none}" >&2; diskutil list physical >&2; exit 1; }
  a=${disks[0]} b=${disks[1]}
  # the old card is the smaller of the two: if they are the same size this cannot tell which is which
  [ "$(bytes "$a")" -ne "$(bytes "$b")" ] || { echo "Both cards are the same size: use read and write, one card at a time, so the direction is yours." >&2; exit 1; }
  if [ "$(bytes "$a")" -lt "$(bytes "$b")" ]; then from=$a to=$b; else from=$b to=$a; fi
  diskutil list "$from"
  diskutil list "$to"
  echo "FROM $from ($(gb "$from") GB, the smaller card: the board's)"
  echo "  TO $to ($(gb "$to") GB, the bigger card: EVERYTHING ON IT IS REPLACED)"
  read -r -p "Copy? [y/N] " yes
  [ "$yes" = y ] || exit 1
  diskutil unmountDisk "$from"
  diskutil unmountDisk "$to"
  sudo dd if="${from/disk/rdisk}" of="${to/disk/rdisk}" bs=4m status=progress
  sync
  echo "Comparing the first 512 MB of the two..."
  sudo cmp -n 536870912 "${from/disk/rdisk}" "${to/disk/rdisk}" && echo "...the same."
  diskutil eject "$from"
  diskutil eject "$to"
  echo "Done: both cards can come out. The bigger one goes in the board."
  exit 0
fi

image=$2
[ ${#disks[@]} -eq 1 ] || { echo "Expected one card in a reader, found ${#disks[@]}: ${disks[*]-none}" >&2; diskutil list physical >&2; exit 1; }
disk=${disks[0]} raw=${disks[0]/disk/rdisk}
diskutil list "$disk"
size=$(bytes "$disk")
if [ "$1" = read ]; then
  [ ! -e "$image" ] || { echo "$image is there already: move it or name another." >&2; exit 1; }
  echo "This reads whichever card is in the reader. The board's own card is about 32 GB with a 28.5 GB Linux part."
  read -r -p "Read all of $disk ($((size / 1000000000)) GB) into $image? [y/N] " yes
  [ "$yes" = y ] || exit 1
  diskutil unmountDisk "$disk"
  sudo dd if="$raw" of="$image" bs=4m status=progress
  sudo chown "$(id -un)" "$image"
else
  need=$(stat -f %z "$image")
  [ "$size" -ge "$need" ] || { echo "The card ($size bytes) is smaller than the image ($need bytes)." >&2; exit 1; }
  read -r -p "REPLACE everything on $disk ($((size / 1000000000)) GB) with $image? [y/N] " yes
  [ "$yes" = y ] || exit 1
  diskutil unmountDisk "$disk"
  sudo dd if="$image" of="$raw" bs=4m status=progress
  sync
fi
diskutil eject "$disk"
echo "Done: the card can come out."
