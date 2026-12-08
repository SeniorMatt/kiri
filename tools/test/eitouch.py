#!/usr/bin/env python3
# Real touchscreen input for tools/test-mode.sh: touches go through KWin's EIS (libei), the path a touchscreen takes.
# stdin commands: "d ID X Y" (finger down), "m ID X Y" (move), "u ID" (finger up), "w MS" (wait). Coordinates are logical pixels.
# Exits with 2 when libei or python-gi is missing or KWin offers no touch device.
import ctypes, select, sys, time
try:
    from gi.repository import Gio, GLib
    L = ctypes.CDLL("libei.so.1")
except Exception:
    sys.exit(2)
vp = ctypes.c_void_p
for n in ("ei_new_sender", "ei_get_event", "ei_event_get_seat", "ei_event_get_device", "ei_device_ref", "ei_device_touch_new"):
    getattr(L, n).restype = vp
L.ei_event_get_type.restype = ctypes.c_int
L.ei_device_has_capability.restype = ctypes.c_bool
for n in ("ei_event_get_seat", "ei_event_get_device", "ei_device_ref", "ei_event_get_type", "ei_event_unref", "ei_get_event", "ei_dispatch", "ei_get_fd", "ei_device_touch_new"):
    getattr(L, n).argtypes = [vp]
L.ei_setup_backend_fd.argtypes = [vp, ctypes.c_int]
L.ei_seat_bind_capabilities.argtypes = [vp, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, vp]
L.ei_device_has_capability.argtypes = [vp, ctypes.c_int]
L.ei_device_start_emulating.argtypes = [vp, ctypes.c_uint32]
L.ei_device_frame.argtypes = [vp, ctypes.c_uint64]
L.ei_touch_down.argtypes = [vp, ctypes.c_double, ctypes.c_double]
L.ei_touch_motion.argtypes = [vp, ctypes.c_double, ctypes.c_double]
L.ei_touch_up.argtypes = [vp]
TOUCH = 8
DEBUG = bool(__import__("os").environ.get("EIDEBUG"))
try:
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    res, fdl = bus.call_with_unix_fd_list_sync("org.kde.KWin", "/org/kde/KWin/EIS/RemoteDesktop", "org.kde.KWin.EIS.RemoteDesktop",
        "connectToEIS", GLib.Variant("(i)", (7,)), GLib.VariantType("(hi)"), Gio.DBusCallFlags.NONE, 5000, None, None)
except Exception:
    sys.exit(2)
ei = L.ei_new_sender(None)
L.ei_setup_backend_fd(ei, fdl.get(res.unpack()[0]))
dev = None
def pump():
    global dev
    L.ei_dispatch(ei)
    while True:
        ev = L.ei_get_event(ei)
        if not ev:
            break
        t = L.ei_event_get_type(ev)
        if DEBUG:
            print("ei event", t, file=sys.stderr, flush=True)
        if t == 3:  # seat added
            L.ei_seat_bind_capabilities(L.ei_event_get_seat(ev), TOUCH, 0, 0, 0, 0, None)
        elif t == 5:  # device added
            d = L.ei_device_ref(L.ei_event_get_device(ev))
            if L.ei_device_has_capability(d, TOUCH):
                dev = d
        elif t == 8:  # device resumed
            L.ei_device_start_emulating(L.ei_event_get_device(ev), 1)
        L.ei_event_unref(ev)
def wait(ms):
    end = time.monotonic() + ms / 1000
    while True:
        left = end - time.monotonic()
        if left <= 0:
            break
        select.select([L.ei_get_fd(ei)], [], [], min(left, 0.02))
        pump()
t0 = time.monotonic()
while dev is None and time.monotonic() - t0 < 5:
    wait(50)
if dev is None:
    sys.exit(2)
wait(300)
touches = {}
def frame():
    L.ei_device_frame(dev, int(time.monotonic() * 1e6))
    wait(8)
for line in sys.stdin:
    p = line.split()
    if not p:
        continue
    if p[0] == "d":
        t = L.ei_device_touch_new(dev)
        touches[p[1]] = t
        L.ei_touch_down(t, float(p[2]), float(p[3]))
        frame()
    elif p[0] == "m":
        L.ei_touch_motion(touches[p[1]], float(p[2]), float(p[3]))
        frame()
    elif p[0] == "u":
        L.ei_touch_up(touches.pop(p[1]))
        frame()
    elif p[0] == "w":
        wait(int(p[1]))
wait(200)
