# Claude's: SCPI to the Siglent SDS1104X-E on the Mac's USB (USBTMC), with libusb through ctypes: nothing to install.
#   python3 scope.py shot OUT.bmp        the screen as it is (SCDP): changes nothing on the scope
#   python3 scope.py ask "C1:VDIV?" ...  queries, one answer a line
#   python3 scope.py set "TDIV 10MS" ... commands that change the scope (Kevin, 2026-12-26: "yes go ahead and set the scope")
#   python3 scope.py wave OUT.pkl C1 C2  the stored samples of those channels, in volts: (rate, {channel: [volts]}) pickled
# `shot` and `ask` change nothing on the scope; `set` does, and is for when he has said so.
import ctypes, struct, sys

VID, PID = 0xF4EC, 0xEE38
usb = ctypes.CDLL("/opt/homebrew/lib/libusb-1.0.dylib")
usb.libusb_open_device_with_vid_pid.restype = ctypes.c_void_p
usb.libusb_open_device_with_vid_pid.argtypes = [ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint16]
usb.libusb_claim_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
usb.libusb_release_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
usb.libusb_close.argtypes = [ctypes.c_void_p]
usb.libusb_bulk_transfer.argtypes = [ctypes.c_void_p, ctypes.c_ubyte, ctypes.c_void_p, ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.c_uint]
usb.libusb_control_transfer.argtypes = [ctypes.c_void_p, ctypes.c_uint8, ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint16, ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint]
usb.libusb_clear_halt.argtypes = [ctypes.c_void_p, ctypes.c_ubyte]

ctx = ctypes.c_void_p()
assert usb.libusb_init(ctypes.byref(ctx)) == 0
h = usb.libusb_open_device_with_vid_pid(ctx, VID, PID)
if not h:
    sys.exit("the scope is not there (f4ec:ee38)")

# its bulk endpoints, read off the configuration descriptor (the USBTMC interface: class 0xFE, subclass 3)
buf = (ctypes.c_ubyte * 512)()
n = usb.libusb_control_transfer(h, 0x80, 6, 2 << 8, 0, buf, 512, 1000)
raw, at, iface, ep_out, ep_in, tmc = bytes(buf[:max(n, 0)]), 0, 0, None, None, None
while at + 2 <= len(raw) and raw[at]:
    length, kind = raw[at], raw[at + 1]
    if kind == 4:
        iface, is_tmc = raw[at + 2], (raw[at + 5], raw[at + 6]) == (0xFE, 3)
        if is_tmc and tmc is None:
            tmc = iface
    elif kind == 5 and iface == tmc and raw[at + 3] & 3 == 2:
        if raw[at + 2] & 0x80:
            ep_in = ep_in or raw[at + 2]
        else:
            ep_out = ep_out or raw[at + 2]
    at += length
if tmc is None or not ep_out or not ep_in:
    sys.exit("no USBTMC interface found in its descriptor (%d bytes read)" % len(raw))
assert usb.libusb_claim_interface(h, tmc) == 0, "the interface could not be claimed (another program has the scope?)"
tag = [1]


def bulk(ep, data, size, timeout=3000):
    got = ctypes.c_int(0)
    b = (ctypes.c_ubyte * size)(*data) if data else (ctypes.c_ubyte * size)()
    rc = usb.libusb_bulk_transfer(h, ep, b, size, ctypes.byref(got), timeout)
    return rc, bytes(b[:got.value])


def send(text):
    data = text.encode() + b"\n"
    t = tag[0]
    tag[0] = t % 255 + 1
    msg = struct.pack("<BBBBIB3x", 1, t, ~t & 0xFF, 0, len(data), 1) + data
    msg += b"\0" * (-len(msg) % 4)
    rc, _ = bulk(ep_out, msg, len(msg))
    assert rc == 0, "sending %r failed (%d)" % (text, rc)


def read(timeout=5000):
    out = b""
    while True:
        t = tag[0]
        tag[0] = t % 255 + 1
        ask = struct.pack("<BBBBIB3x", 2, t, ~t & 0xFF, 0, 1 << 20, 0)
        rc, _ = bulk(ep_out, ask, len(ask))
        assert rc == 0, "asking for the answer failed (%d)" % rc
        rc, part = bulk(ep_in, None, (1 << 20) + 64, timeout)
        if rc or len(part) < 12:
            raise IOError("no answer (%d, %d bytes)" % (rc, len(part)))
        size, attr = struct.unpack_from("<IB", part, 4)
        data = part[12:12 + size]
        while len(data) < size:  # (the rest of this transfer, in further packets)
            rc, more = bulk(ep_in, None, (1 << 20) + 64, timeout)
            if rc or not more:
                raise IOError("the answer broke off (%d) after %d of %d bytes" % (rc, len(data), size))
            data += more[:size - len(data)]
        out += data
        if attr & 1:
            return out


try:
    if sys.argv[1] == "shot":
        send("SCDP")
        open(sys.argv[2], "wb").write(read(15000))
        print("the screen, %s" % sys.argv[2])
    elif sys.argv[1] == "set":
        for c in sys.argv[2:]:
            assert "?" not in c, "a command, not a query: %r" % c
            send(c)
            print("sent: %s" % c)
    elif sys.argv[1] == "wave":
        import pickle
        number = lambda q: float(ask_text(q).split()[-1].rstrip("VSsa/"))
        def ask_text(q):
            send(q)
            return read().decode("latin-1").strip()
        rate, out = number("SARA?"), {}
        for ch in sys.argv[3:]:
            vdiv, ofst = number(ch + ":VDIV?"), number(ch + ":OFST?")
            send(ch + ":WF? DAT2")
            raw = read(20000)
            at = raw.index(b"#")
            digits = int(raw[at + 1:at + 2])
            count = int(raw[at + 2:at + 2 + digits])
            data = raw[at + 2 + digits:at + 2 + digits + count]
            out[ch] = [(b - 256 if b > 127 else b) * vdiv / 25 - ofst for b in data]
            print("%s: %d samples at %g a second, %g V a division, offset %g V" % (ch, len(data), rate, vdiv, ofst))
        pickle.dump((rate, out), open(sys.argv[2], "wb"))
    else:
        for q in sys.argv[2:]:
            assert "?" in q, "queries only: %r" % q  # (a query may carry a word after its mark: "C1:PAVA? MEAN")
            send(q)
            print("%s  ->  %s" % (q, read().decode("latin-1").strip()))
finally:
    usb.libusb_release_interface(h, tmc)
    usb.libusb_close(h)
