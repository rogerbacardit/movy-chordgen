"""Drive the real ChordGen engine (build/chordgen-host.so) and return the notes it plays.
run({"mode":3,"rate":3}, hold=1.0, total=1.5) -> [(pitch, t_on, t_off, vel), ...] in seconds."""
import ctypes, os
HERE = os.path.dirname(os.path.abspath(__file__))
LIB = ctypes.CDLL(os.path.join(HERE, "..", "build", "chordgen-host.so"))
class API(ctypes.Structure):
    _fields_ = [("api_version", ctypes.c_uint32)] + [(n, ctypes.c_void_p) for n in
        ("create", "destroy", "process", "tick", "set_param", "get_param")]
LIB.move_midi_fx_init.restype = ctypes.POINTER(API)
LIB.move_midi_fx_init.argtypes = [ctypes.c_void_p]
A = LIB.move_midi_fx_init(None).contents
CREATE = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p)(A.create)
DESTROY = ctypes.CFUNCTYPE(None, ctypes.c_void_p)(A.destroy)
OUT = ctypes.c_uint8 * 3 * 16
PROC = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(OUT), ctypes.POINTER(ctypes.c_int * 16), ctypes.c_int)(A.process)
TICK = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.POINTER(OUT), ctypes.POINTER(ctypes.c_int * 16), ctypes.c_int)(A.tick)
SET = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p)(A.set_param)
SR, BLK = 44100, 128

def run(params, pad=40, hold=1.0, total=1.6, bpm=120, presses=None):
    S = CREATE(b".", None)
    SET(S, b"layout", b"2"); SET(S, b"bpm", str(bpm).encode())
    for k, v in params.items(): SET(S, k.encode(), str(v).encode())
    ev = []; t = [0.0]
    def collect(n, o):
        for i in range(n):
            st, nt, vel = o[i][0], o[i][1], o[i][2]
            if st & 0xF0 == 0x90 and vel: ev.append((t[0], nt, 1, vel))
            elif st & 0xF0 in (0x80, 0x90): ev.append((t[0], nt, 0, 0))
    o = OUT(); l = (ctypes.c_int * 16)()
    acts = []
    for a, b in (presses or [(0.0, hold)]): acts += [(a, 0x90), (b, 0x80)]
    acts.sort(); i = 0
    while t[0] < total:
        while i < len(acts) and t[0] >= acts[i][0]:
            n = PROC(S, bytes([acts[i][1], pad, 100 if acts[i][1] == 0x90 else 0]), 3, ctypes.byref(o), ctypes.byref(l), 16); collect(n, o); i += 1
        n = TICK(S, BLK, SR, ctypes.byref(o), ctypes.byref(l), 16); collect(n, o); t[0] += BLK / SR
    DESTROY(S)
    open_, notes = {}, []
    for tm, nt, on, vel in ev:
        if on: open_.setdefault(nt, []).append((tm, vel))
        elif open_.get(nt): t0, v = open_[nt].pop(0); notes.append((nt, t0, tm, v))
    for nt, lst in open_.items():
        for t0, v in lst: notes.append((nt, t0, total, v))
    return sorted(notes, key=lambda x: (x[1], x[0]))
if __name__ == "__main__":
    for m in range(6):
        print(m, [(p, round(a, 3), round(b, 3)) for p, a, b, v in run({"mode": m})][:8])
