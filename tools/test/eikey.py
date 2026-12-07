#!/usr/bin/env python3
# Real keyboard input for tools/test-mode.sh: key events go through KWin's EIS (libei), the path a keyboard takes, not a debug hook.
# stdin commands: "k EVDEV_CODE 1|0" (press or release), "w MS" (wait). Exits with 2 when libei or python-gi is missing.
import ctypes, select, sys, time
try:
    from gi.repository import Gio, GLib
    L = ctypes.CDLL("libei.so.1")
except Exception:
    sys.exit(2)
for n in ("ei_new_sender", "ei_get_event", "ei_event_get_seat", "ei_event_get_device", "ei_device_ref"):
    getattr(L, n).restype = ctypes.c_void_p
L.ei_event_get_type.restype = ctypes.c_int
L.ei_device_has_capability.restype = ctypes.c_bool
for n in ("ei_event_get_seat", "ei_event_get_device", "ei_device_ref", "ei_event_get_type", "ei_event_unref", "ei_get_event", "ei_dispatch", "ei_get_fd"):
    getattr(L, n).argtypes = [ctypes.c_void_p]
L.ei_setup_backend_fd.argtypes = [ctypes.c_void_p, ctypes.c_int]
L.ei_seat_bind_capabilities.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_void_p]
L.ei_device_has_capability.argtypes = [ctypes.c_void_p, ctypes.c_int]
L.ei_device_start_emulating.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
L.ei_device_keyboard_key.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_bool]
L.ei_device_frame.argtypes = [ctypes.c_void_p, ctypes.c_uint64]
KEY = 4
try:
    bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    res, fdl = bus.call_with_unix_fd_list_sync("org.kde.KWin", "/org/kde/KWin/EIS/RemoteDesktop", "org.kde.KWin.EIS.RemoteDesktop",
        "connectToEIS", GLib.Variant("(i)", (7,)), GLib.VariantType("(hi)"), Gio.DBusCallFlags.NONE, 5000, None, None)
except Exception:
    sys.exit(2)
ei = L.ei_new_sender(None)
L.ei_setup_backend_fd(ei, fdl.get(res.unpack()[0]))
kbd = None
def pump():
    global kbd
    L.ei_dispatch(ei)
    while True:
        ev = L.ei_get_event(ei)
        if not ev:
            break
        t = L.ei_event_get_type(ev)
        if t == 3:  # seat added
            L.ei_seat_bind_capabilities(L.ei_event_get_seat(ev), KEY, 0, 0, 0, 0, None)
        elif t == 5:  # device added
            d = L.ei_device_ref(L.ei_event_get_device(ev))
            if L.ei_device_has_capability(d, KEY):
                kbd = d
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
while kbd is None and time.monotonic() - t0 < 5:
    wait(50)
if kbd is None:
    sys.exit(2)
wait(300)
for line in sys.stdin:
    p = line.split()
    if p and p[0] == "k":
        L.ei_device_keyboard_key(kbd, int(p[1]), p[2] == "1")
        L.ei_device_frame(kbd, int(time.monotonic() * 1e6))
        wait(5)
    elif p and p[0] == "w":
        wait(int(p[1]))
wait(200)
