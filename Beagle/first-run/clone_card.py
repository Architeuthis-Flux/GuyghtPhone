#!/usr/bin/python3
"""Claude's (2026-12-23): the board's card, whole, onto the microSD card in the Mac's reader (Kevin: "i just put in
another microsd card, copy it to there directly").

    clone_card.py disk5          the real thing (caffeinate -i in front keeps the Mac awake for it)
    clone_card.py --rehearse N   the same loop and sums on the card's first N blocks of 4 MiB, into a scratch file:
                                 nothing stopped or frozen on the board, no card touched

It refuses any disk that is not the blank 62,537,072,640-byte removable USB card looked at beforehand. The Mac asks
Kevin (authopen's own dialog) before the card can be written: nothing here runs as root. Then Hubba and the desktop are
stopped on the board, the board streams its card (clone_board.sh there: frozen, compressed), this writes it, reads all
of it back, and compares three sums: the board's of what it read, this one's of what it wrote, and of what the card
gives back. The board starts Hubba and the desktop again itself when its stream ends.
"""
import fcntl, hashlib, os, plistlib, socket, subprocess, sys, time

S = "/private/tmp/claude-501/s/320866150441/scratchpad"
CH = 4 << 20
rehearse = sys.argv[1] == "--rehearse"
SIZE = int(sys.argv[2]) * CH if rehearse else 62537072640      # the board's card, and the new one, to the byte
disk = None if rehearse else sys.argv[1]


def say(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def board(cmd, root=False):
    """One command on the board; its output and result."""
    line = f"cat {S}/.bbpw | {S}/bbn 'sudo -S -p \"\" {cmd}'" if root else f"{S}/bbn '{cmd}'"
    r = subprocess.run(["/bin/bash", "-c", line], capture_output=True, text=True)
    return r.stdout.strip(), r.returncode


def info(d):
    return plistlib.loads(subprocess.run(["diskutil", "info", "-plist", d], capture_output=True, check=True).stdout)


if rehearse:
    fd = os.open(S + "/clone-rehearsal.img", os.O_RDWR | os.O_CREAT | os.O_TRUNC, 0o600)
    remote = f"bash /tmp/clone.sh --slice {sys.argv[2]}"
else:
    # 1. Is it the card that was looked at: blank, removable, USB, the same size as the board's?
    i, v = info(disk), info(disk + "s1")
    want = {"Size": SIZE, "Internal": False, "BusProtocol": "USB", "WholeDisk": True, "RemovableMedia": True,
            "VirtualOrPhysical": "Physical", "DeviceNode": "/dev/" + disk}
    bad = {k: i.get(k) for k in want if i.get(k) != want[k]}
    if bad:
        sys.exit(f"NOT WRITTEN: {disk} is not the card: {bad}")
    if v.get("VolumeName") != "Untitled" or v.get("FilesystemType") != "exfat" or v.get("ParentWholeDisk") != disk:
        sys.exit(f"NOT WRITTEN: {disk}s1 is not the blank volume seen before: {v.get('VolumeName')} {v.get('FilesystemType')}")
    if v.get("MountPoint"):
        st = os.statvfs(v["MountPoint"])
        used = (st.f_blocks - st.f_bfree) * st.f_frsize
        names = [n for n in os.listdir(v["MountPoint"]) if n not in (".fseventsd", ".Spotlight-V100", ".Trashes")]
        if names or used > 64 << 20:
            sys.exit(f"NOT WRITTEN: the card is not blank any more: {names[:5]} {used} bytes used")
    subprocess.run(["diskutil", "unmountDisk", "/dev/" + disk], check=True, capture_output=True)

    # 2. The Mac's own question to Kevin, and the card open for writing if he says yes.
    say(f"asking the Mac for /dev/r{disk} (a dialog for Kevin; twenty minutes to answer)")
    a, b = socket.socketpair()
    auth = subprocess.Popen(["/usr/libexec/authopen", "-stdoutpipe", "-o", str(os.O_RDWR), "/dev/r" + disk],
                            stdout=b.fileno(), stderr=subprocess.PIPE)
    b.close()
    a.settimeout(1200)
    try:
        _, fds, _, _ = socket.recv_fds(a, 16, 1)
    except OSError:
        fds = []
    if not fds:
        auth.kill()
        subprocess.run(["diskutil", "mountDisk", "/dev/" + disk], capture_output=True)
        sys.exit("NOT WRITTEN: the Mac did not hand over the card (the dialog refused, or not answered in twenty minutes)")
    fd = fds[0]
    if os.fstat(fd).st_rdev != os.stat("/dev/r" + disk).st_rdev:
        sys.exit("NOT WRITTEN: what the Mac handed over is not that card")
    out, rc = board("systemctl stop hubba-desk.service hubba.service", root=True)
    if rc:
        sys.exit(f"NOT WRITTEN: Hubba and the desktop would not stop on the board ({rc}): {out}")
    say("the card is open, Hubba and the desktop are stopped on the board")
    remote = "bash /tmp/clone.sh"

# 3. The board's card, as it streams.
say("starting the board's stream")
src = subprocess.Popen(["/bin/bash", "-c", f"set -o pipefail; cat {S}/.bbpw | {S}/bbn 'sudo -S -p \"\" {remote}' | zstd -dc"],
                       stdout=subprocess.PIPE, bufsize=0)
wrote, total, t0, last = hashlib.sha256(), 0, time.time(), time.time()
while True:
    buf = bytearray()
    while len(buf) < CH:
        part = src.stdout.read(CH - len(buf))
        if not part:
            break
        buf += part
    if not buf:
        break
    if len(buf) % 512:
        say(f"the stream ended off a block's edge ({len(buf)} bytes in the last piece): stopping")
        break
    off = 0
    while off < len(buf):
        off += os.write(fd, memoryview(buf)[off:])
    wrote.update(buf)
    total += len(buf)
    if time.time() - last > 120:
        last = time.time()
        say(f"written {total / 1e9:6.2f} of {SIZE / 1e9:.2f} GB ({100 * total / SIZE:5.1f} %), {total / 1e6 / (last - t0):5.1f} MB/s on the whole")
rc = src.wait()
try:
    fcntl.fcntl(fd, fcntl.F_FULLFSYNC)
except OSError as e:
    say(f"(the card would not take a full sync: {e}; the read-back below is the proof either way)")
say(f"the stream ended (its commands' result {rc}): {total} bytes written in {(time.time() - t0) / 60:.1f} min")
if rc != 0 or total != SIZE:
    os.close(fd)
    sys.exit(f"NOT A WHOLE COPY: {total} of {SIZE} bytes, result {rc}. The card is left as it is (not ejected).")

# 4. All of it read back, and the three sums.
os.lseek(fd, 0, os.SEEK_SET)
back, n, t1 = hashlib.sha256(), 0, time.time()
while n < total:
    part = os.read(fd, min(CH, total - n))
    if not part:
        break
    back.update(part)
    n += len(part)
os.close(fd)
if disk:
    subprocess.run(["diskutil", "eject", "/dev/" + disk], capture_output=True)
say(f"read back {n} bytes in {(time.time() - t1) / 60:.1f} min" + ("; the card is ejected" if disk else ""))
got = board("cat /run/clone.sha256; cat /run/clone.done; ls /run/clone.guard-fired 2>/dev/null")[0].split("\n")
say("the board's sum of what it read :", got[0] if got else "?", "| its commands:", got[1] if len(got) > 1 else "?", "| guard:", got[2:] or "not fired")
say("the sum of what was written     :", wrote.hexdigest())
say("the sum of what the card gives  :", back.hexdigest())
ok = n == total and len(got) == 2 and got[1] == "0 0 0" and got[0] == wrote.hexdigest() == back.hexdigest()
say("WHOLE AND THE SAME, BYTE FOR BYTE" if ok else "THE SUMS OR RESULTS DIFFER: NOT TO BE TRUSTED")
if disk:
    say("the board afterwards:", board("systemctl is-active hubba hubba-desk | tr \"\\n\" \" \"; systemctl --failed --no-legend | head -n 5; "
                                       "a=$(stat -c %Y /tmp/hubba-status); sleep 3; b=$(stat -c %Y /tmp/hubba-status); echo; echo status file ticks: $((b - a)) s in 3")[0])
sys.exit(0 if ok else 1)
