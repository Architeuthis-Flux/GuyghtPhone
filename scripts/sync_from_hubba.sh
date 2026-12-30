#!/bin/sh
# Copy the sources from the working folder (~/Documents/GitHub/Hubba, where the device is developed and pushed
# from) into this repo, by allow-list. The working folder is only read. Run again after work there:
#     sh scripts/sync_from_hubba.sh
# What is copied: src/ (the firmware's shared sources, and the RP2350 build's), Beagle/ (the PocketBeagle's:
# hubba, the desktop, the wiring pages and their generators), tools/ (the computer's side), test/, platformio.ini,
# mech/ (the case: 3MF and STEP, not sliced prints).
# What is never copied: built programs and objects, the working logs (HANDOFF.md), backups of the card and of the
# board's home folder, other people's trees kept for reference (pocketbeagle-2-main, reference/), recordings
# (tablet_touch_data), the screenshot piles of Circuit and Semi, and anything named in the list below.
# The docs (but for docs/apps/ and docs/pictures/, which are copied), the site, the archive's README and media/
# (photos, the films of the screen, the case's pictures) are this repo's own and are not touched by this script.
set -e
# Two words this script takes out of the copy are not written here: the development card's first user and the
# password the device ships with. They come from scripts/local.env (two lines: DEV_USER=..., DEV_PASSWORD=...),
# which git does not keep.
. "$(dirname "$0")/local.env"
: "${DEV_USER:?scripts/local.env must set DEV_USER}" "${DEV_PASSWORD:?scripts/local.env must set DEV_PASSWORD}"
FROM=${HUBBA:-$HOME/Documents/GitHub/Hubba}
TO=$(cd "$(dirname "$0")/.." && pwd)
[ -d "$FROM/Beagle" ] || { echo "no $FROM/Beagle"; exit 1; }
COMMON="--exclude=.DS_Store --exclude=__pycache__ --exclude=*.o --exclude=*.obj --exclude=*.out --exclude=*.pyc --exclude=.remember"
rsync -rc --delete $COMMON "$FROM/src/" "$TO/src/"  # (panel.pio.h too, though pioasm makes it: Beagle's build includes it and has no pioasm)
rsync -rc --delete $COMMON "$FROM/tools/" "$TO/tools/"
rsync -rc --delete $COMMON "$FROM/test/" "$TO/test/"
rsync -c "$FROM/platformio.ini" "$TO/platformio.ini"
rsync -rc --delete --delete-excluded $COMMON \
  --exclude=/HANDOFF.md --exclude=/pocketbeagle-2-main --exclude=/tablet_touch_data --exclude=/known-good --exclude=/data \
  --exclude=/hubba --exclude='/hubba.before*' --exclude=/hubba.new --exclude=/hubba.o --exclude='/check_model' --exclude='/check_fit' --exclude='/check_desk' --exclude='/check_tmag' --exclude='/check_pins' \
  --exclude=/probeled --exclude=/magarray --exclude=/mspm0-firmware --exclude=/testolomew/build \
  --exclude=/sand/sand --exclude=/sand/check_sand --exclude=/semi/semi --exclude=/semi/check_semi --exclude=/circuit/circuit --exclude=/circuit/check_circuit --exclude=/circuit/check_kit \
  --exclude=/circuit/shots --exclude=/semi/shots --exclude=/circuit/his-page --exclude=/semi/his-page --exclude=/desk/mlvwm --exclude=/desk/boot.bin \
  --exclude=/.cross --include=/semi/examples/his/LICENSE.txt --exclude='/semi/examples/his/*' --exclude=/morning.html \
  --exclude=/QUICK-START.html --exclude=/power-wiring.html --exclude='/socket-check*' --exclude=/socket_check.py --exclude='/tmag-issues.*' --exclude=/tmag_issues.py --exclude=/tmag-status.js \
  --exclude='/testpoints*' --exclude=/JUMPERLOS-PLAN.md --exclude=/usb-either --exclude=/jumperlos-night.png --exclude='/first-run/firstrun-*.txt' --exclude='/first-run/quiet-*.txt' \
  "$FROM/Beagle/" "$TO/Beagle/"
# The older pages and plans: kept in archive/ (its README says what each was and what replaced it).
mkdir -p "$TO/archive" "$TO/docs/pictures"
for f in QUICK-START.html power-wiring.html socket-check.html socket_check.py tmag-issues.html tmag-issues.png tmag_issues.py tmag-status.js testpoints.html JUMPERLOS-PLAN.md; do
  rsync -c "$FROM/Beagle/$f" "$TO/archive/$f"
done
rsync -c "$FROM"/Beagle/testpoints-*.png "$TO/archive/"
rsync -rc --delete $COMMON "$FROM/Beagle/socket-check/" "$TO/archive/socket-check/"
rsync -rc --delete $COMMON "$FROM/Beagle/usb-either/" "$TO/archive/usb-either/"
rsync -c "$FROM/HANDOFF.md" "$TO/archive/rp2350-handoff-2026-12-11.md"
rsync -rc --delete $COMMON "$FROM/pictures/" "$TO/docs/pictures/"
for f in "$TO"/archive/*.html; do
  sed -i '' -E 's#href="(wiring-guide|usb-guide|power-guide|mosfet-switch|wiring|tmag-wiring|controls-wiring)\.html#href="../Beagle/\1.html#g; s#href="morning\.html"#href="README.md"#g; s#href="HANDOFF\.md"#href="README.md"#g' "$f"
done
# ...and the current pages that point at one of them point into archive/
for f in "$TO"/Beagle/*.html "$TO"/Beagle/*.md "$TO"/Beagle/desk/README.md; do
  sed -i '' -E 's#\]\((QUICK-START|power-wiring|socket-check|tmag-issues|testpoints)\.html#](../archive/\1.html#g; s#href="(QUICK-START|power-wiring|socket-check|tmag-issues|testpoints)\.html#href="../archive/\1.html#g; s#\]\(JUMPERLOS-PLAN\.md#](../archive/JUMPERLOS-PLAN.md#g' "$f"
done
# The apps' help pages are the docs' app pages: one text for the device and for the web.
rsync -rc --delete "$FROM/Beagle/desk/help/" "$TO/docs/apps/"
mkdir -p "$TO/mech"
# (mech/README.md is this repo's own signpost, written here: it is kept through the copy)
rsync -rc --delete --filter='protect /README.md' --exclude=/README.md $COMMON --include='*.3mf' --include='*.step' --include='*.STEP' --include='*.stl' --include='*.f3d' --include='*.txt' --include='*.md' --exclude='*' "$FROM/mech/" "$TO/mech/"
# The working folder's helpers name the development card's first user and one Mac's folder: here they take the
# user from BOARD_USER (the user made when the card was written; "debian" on a stock image) and their own place.
for f in first-run/bbn first-run/push_board.sh cross.sh guyghtphone.sh; do
  sed -i '' -e "s/$DEV_USER@/\${BOARD_USER:-debian}@/g" -e "s/^OLD=$DEV_USER /OLD=\${OLD:-debian} /" -e "s/user $DEV_USER/the card's first user/g" -e "s/$DEV_USER -> GuyghtPhone/the first user -> GuyghtPhone/" \
    -e 's|^cd /Users/[^ ]*/Hubba/Beagle|cd "$(dirname "$0")/.."|' "$TO/Beagle/$f"
done
# The password the rename script sets and the start pages print is the builder's own business: a placeholder here.
sed -i '' -e "s/PASSWORD=$DEV_PASSWORD/PASSWORD=\${PASSWORD:-change-me}/" -e "s/Its password becomes \"$DEV_PASSWORD\"/Its password becomes the one in PASSWORD/" "$TO/Beagle/guyghtphone.sh"
sed -i '' -e "s|The password is <code>$DEV_PASSWORD</code>\\.|The password is the one the rename script set.|" "$TO/Beagle/guyght-usb.sh"
sed -i '' -e "s/the password is: $DEV_PASSWORD/the password is the one the rename script set/" "$TO/Beagle/START-HERE.md"
# ...and nothing of the kind may be left (the one match allowed is inside a picture's base64 in socket-check.html)
left=$(grep -r -i -l -E "$DEV_USER|/Users/[a-z]+/|BEGIN [A-Z ]*PRIVATE KEY|PASSWORD=$DEV_PASSWORD|password is: $DEV_PASSWORD|<code>$DEV_PASSWORD</code>" "$TO/src" "$TO/Beagle" "$TO/tools" "$TO/test" "$TO/archive" 2>/dev/null | grep -v -E 'archive/socket-check.html|archive/README.md' || true)
[ -z "$left" ] || { echo "NOT CLEAN, look at:"; echo "$left"; exit 1; }
echo "copied from $FROM"; du -sh "$TO/src" "$TO/Beagle" "$TO/tools" "$TO/mech" 2>/dev/null
