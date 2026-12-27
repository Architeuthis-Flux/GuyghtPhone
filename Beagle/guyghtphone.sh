#!/bin/sh
# guyghtphone.sh: the board's names, changed once (Kevin, 2026-12-18: "make everything guyghtphone except the
# app hubba"). On the board:
#
#   sh guyghtphone.sh                         looks only: what is there now, and what it would do
#   sudo sh guyghtphone.sh --go               does it: the board restarts twice, about two minutes
#
# What --go changes:
#   the user       the first user -> GuyghtPhone: its name, its group's name, its home (/home/GuyghtPhone). Same number,
#                  same ssh keys: every file stays its own. Its password becomes the one in PASSWORD (Kevin, 2026-12-18),
#                  as the last step, when everything else has stood: ssh and sudo take it.
#   the folder     ~/Hubba -> ~/GuyghtPhone (and ~/README.md becomes a link to its START-HERE.md)
#   the desktop    hubba-desk.service -> guyghtos.service. (Its settings are ~/.guyghtos already; the link that
#                  kept the old name, ~/.hubba-desk, goes.)
#   the hostname   Hubba -> guyghtphone, in /etc/hostname, /etc/hosts and the login banner (/etc/issue*)
#   Hubba itself   keeps its name: the program, hubba.service (only its folder changes), /run/hubba.
#
# A user that has a process cannot be renamed, and the desktop and every login are that user's, the one that
# runs this included. So --go does none of it: it leaves a unit that does the work at the board's next start,
# before the desktop and ssh, and restarts the board. That unit keeps the files it changes in /root first, and
# if a step fails it puts everything back and restarts: the old name works as it did, and
# /var/log/guyghtphone.log says why.
OLD=${OLD:-debian} NEW=GuyghtPhone HOST=guyghtphone PASSWORD=${PASSWORD:-change-me}
KEEP=/root/guyghtphone-before LOG=/var/log/guyghtphone.log HERE=/usr/local/sbin/guyghtphone-rename
UNIT=/etc/systemd/system/guyghtphone-rename.service
ACCOUNT="passwd shadow group gshadow subuid subgid hostname hosts issue issue.net"
PATH=/usr/sbin:/usr/bin:/sbin:/bin
oldhome=$(getent passwd $OLD | cut -d: -f6); newhome=/home/$NEW

units() { # the two unit files for a folder, a user and a home, into a folder ($4)
  sed "s|@DIR@|$1|g" "$1/hubba.service" > "$4/hubba.service" &&
    sed -e "s|@DIR@|$1|g" -e "s|@USER@|$2|g" -e "s|@HOME@|$3|g" "$1/desk/guyghtos.service" > "$4/guyghtos.service"
}

ready() { # what must be so before anything is changed; says what is not
  id $OLD > /dev/null 2>&1 || { echo "there is no user $OLD (done already?)"; return 1; }
  id $NEW > /dev/null 2>&1 && { echo "a user $NEW is there already"; return 1; }
  [ -d "$oldhome/Hubba/Beagle" ] && [ ! -e $newhome ] || { echo "$oldhome/Hubba/Beagle must be there, and $newhome not"; return 1; }
  [ -f "$oldhome/Hubba/Beagle/desk/guyghtos.service" ] || { echo "the new desktop's unit is not on the board yet (desk/guyghtos.service)"; return 1; }
  [ -f "$oldhome/.guyghtos" ] || { echo "the desktop's settings are not at ~/.guyghtos yet"; return 1; }
}

look() {
  echo "the user:      $(getent passwd $OLD || echo "no $OLD")"
  echo "its group:     $(getent group $OLD | cut -d: -f1,3)"
  echo "the hostname:  $(cat /etc/hostname), and in /etc/hosts: $(grep '^127\.0\.1\.1' /etc/hosts | tr '\t' ' ')"
  echo "the banner:    $(grep -h username /etc/issue.net)"
  echo "the units:     $(ls /etc/systemd/system/ | grep -i 'hubba\|guyght' | tr '\n' ' ')"
  echo "the settings:  $(ls -la "$oldhome/.guyghtos" "$oldhome/.hubba-desk" 2>&1 | cut -c1-11,40- | tr '\n' ';')"
  echo "of the user's, running now: $(pgrep -u $OLD -c) processes (none may be, when it is done: so it is done at the next start)"
  ready || return 1
  echo "the units it would write, with today's names put in, against those there now (only the desktop's Description may differ):"
  sed "s|@DIR@|$oldhome/Hubba/Beagle|g" "$oldhome/Hubba/Beagle/hubba.service" | diff - /etc/systemd/system/hubba.service | head -6
  sed "s|@DIR@|$oldhome/Hubba/Beagle|g; s|@USER@|$OLD|g; s|@HOME@|$oldhome|g" "$oldhome/Hubba/Beagle/desk/guyghtos.service" | diff - /etc/systemd/system/hubba-desk.service | head -6
  echo "ready: sudo sh $0 --go"
}

go() {
  [ "$(id -u)" = 0 ] || { echo "as root: sudo sh $0 --go"; exit 1; }
  ready || exit 1
  install -m 700 "$0" $HERE || exit 1
  cat > $UNIT <<EOF
[Unit]
Description=The board's names, once: the user, its folder, the desktop's unit, the hostname (guyghtphone.sh)
DefaultDependencies=no
After=local-fs.target
Before=hubba-desk.service ssh.service systemd-user-sessions.service getty.target
ConditionPathExists=$HERE

[Service]
Type=oneshot
ExecStart=/bin/sh $HERE --at-start
TimeoutStartSec=120

[Install]
WantedBy=multi-user.target
EOF
  systemctl daemon-reload && systemctl enable guyghtphone-rename.service || { rm -f $UNIT $HERE; systemctl daemon-reload; echo "could not leave the unit: nothing changed"; exit 1; }
  echo "Left for the next start. The board restarts now, and once more by itself: about two minutes."
  echo "Keep the wand away from the panel until the desktop is back (each start takes a new zero)."
  echo "Then: ssh $NEW@<the board>, password $PASSWORD. What was done, or why not: $LOG"
  sleep 5
  systemctl reboot
}

back() { # a step failed: everything as it was, the old name working
  echo "FAILED: $1. Putting it all back."
  [ -d $newhome/GuyghtPhone ] && [ ! -e $newhome/Hubba ] && mv $newhome/GuyghtPhone $newhome/Hubba
  [ -d $newhome ] && [ ! -e "$oldhome" ] && mv $newhome "$oldhome"
  for f in $ACCOUNT; do [ -f $KEEP/$f ] && cp -p $KEEP/$f /etc/$f; done
  for f in $KEEP/sudoers.*; do [ -f $f ] || continue; n=${f##*/sudoers.}; [ $n = sudoers ] && cp -p $f /etc/sudoers || cp -p $f /etc/sudoers.d/$n; done
  rm -f /etc/systemd/system/guyghtos.service /etc/systemd/system/multi-user.target.wants/guyghtos.service
  cp -p $KEEP/hubba.service $KEEP/hubba-desk.service /etc/systemd/system/
  hostname "$(cat /etc/hostname)"
  systemctl daemon-reload; systemctl enable hubba.service hubba-desk.service
  echo "put back: $(getent passwd $OLD). Restarting: the desktop's unit was taken out of this start."
  systemctl --no-block reboot
}

at_start() { # the work, by the unit --go left: once, whatever comes of it
  exec >> $LOG 2>&1
  trap '' TERM HUP INT   # a power key pressed meanwhile asks the board to stop: this is not left half done for it
  echo "== $(date): the names"
  systemctl disable guyghtphone-rename.service; rm -f $UNIT $HERE
  ready || return 0
  if pgrep -u $OLD > /dev/null; then echo "the user has processes ($(pgrep -u $OLD -l | tr '\n' ' ')): nothing done"; return 0; fi
  mkdir -p -m 700 $KEEP || { echo "could not make $KEEP: nothing done"; return 0; }
  for f in $ACCOUNT; do [ -e /etc/$f ] || continue; cp -p /etc/$f $KEEP/ || { echo "could not keep /etc/$f: nothing done"; return 0; }; done
  [ -f $KEEP/passwd ] && [ -f $KEEP/shadow ] && [ -f $KEEP/group ] || { echo "the account files were not kept: nothing done"; return 0; }
  cp -p /etc/systemd/system/hubba.service /etc/systemd/system/hubba-desk.service $KEEP/ || { echo "could not keep the units: nothing done"; return 0; }

  usermod -l $NEW -d $newhome -m $OLD || usermod --badname -l $NEW -d $newhome -m $OLD || { back "the user's name"; return 0; }
  [ "$(getent passwd $NEW | cut -d: -f6)" = $newhome ] && [ -d $newhome/.ssh ] || { back "the home is not at $newhome with its .ssh"; return 0; }
  groupmod -n $NEW $OLD || sed -i "s/^$OLD:/$NEW:/" /etc/group /etc/gshadow
  getent group $NEW > /dev/null || { back "the group's name"; return 0; }
  for f in /etc/sudoers /etc/sudoers.d/*; do   # sudo, where it names the user and not a group
    grep -qw $OLD $f || continue
    cp -p $f $KEEP/sudoers.$(basename $f) && sed -i "s/\\b$OLD\\b/$NEW/g" $f
  done
  visudo -c > /dev/null || { back "sudo's rules"; return 0; }
  mv $newhome/Hubba $newhome/GuyghtPhone || { back "the folder"; return 0; }
  dir=$newhome/GuyghtPhone/Beagle
  [ -L $newhome/.hubba-desk ] && rm -f $newhome/.hubba-desk   # the link that kept the settings' old name
  ln -sfn GuyghtPhone/Beagle/START-HERE.md $newhome/README.md && chown -h $NEW:$NEW $newhome/README.md   # the guide, where a login lands

  systemctl disable hubba-desk.service; rm -f /etc/systemd/system/hubba-desk.service
  units $dir $NEW $newhome /etc/systemd/system && systemctl daemon-reload && systemctl enable hubba.service guyghtos.service || { back "the units"; return 0; }
  [ -x $dir/hubba ] && [ -x $dir/desk/session ] && systemd-analyze verify /etc/systemd/system/hubba.service /etc/systemd/system/guyghtos.service || { back "the units do not stand ($dir)"; return 0; }

  echo $HOST > /etc/hostname && hostname $HOST
  sed -i "s/^127\.0\.1\.1.*/127.0.1.1\t$HOST.localdomain\t$HOST/" /etc/hosts
  sed -i "s/\[$OLD\]/[$NEW]/" /etc/issue /etc/issue.net
  echo "$NEW:$PASSWORD" | chpasswd && echo "the password is set" || echo "THE PASSWORD WAS NOT SET: it is the old one still (sudo passwd $NEW)"
  echo "done: $(getent passwd $NEW), host $(cat /etc/hostname). As it was: $KEEP. Restarting."
  systemctl --no-block reboot
}

case "$1" in
  "") look ;;
  --go) go ;;
  --at-start) at_start ;;
  *) sed -n 2,6p "$0" ;;
esac
