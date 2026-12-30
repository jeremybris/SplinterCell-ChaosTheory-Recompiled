"""Takes most of the first player's health in a slot's running campaign and lifts him, so that the fall kills him. usage: poke.py <slot> [health]; poke.py <slot> pos only tells where he is;
poke.py <slot> goto <x> <y> <z> [yaw] puts him there; poke.py <slot> elite makes it an Elite mission"""
import ctypes as C, struct, subprocess, sys
from ctypes import wintypes as W
slot = sys.argv[1]; what = sys.argv[2] if len(sys.argv) > 2 else '1'; pos = what == 'pos'; health = int(what) if what.isdigit() else 1
ps = f"(Get-Process SplinterCellCT_Campaign | Where-Object {{ $_.Path -like '*SplinterCellCT\\out\\sweep\\{slot}\\*' }}).Id"
pid = int(subprocess.check_output(['powershell', '-NoProfile', '-Command', ps]).split()[0])
k = C.WinDLL('kernel32', use_last_error=True)
class M(C.Structure): _fields_ = [('b', C.c_ulonglong), ('ab', C.c_ulonglong), ('ap', W.DWORD), ('pt', W.DWORD), ('n', C.c_ulonglong), ('st', W.DWORD), ('pr', W.DWORD), ('ty', W.DWORD), ('p2', W.DWORD)]
k.OpenProcess.restype = C.c_void_p
h = C.c_void_p(k.OpenProcess(0x438, False, pid))
k.VirtualQueryEx.argtypes = [C.c_void_p, C.c_ulonglong, C.c_void_p, C.c_size_t]
k.ReadProcessMemory.argtypes = [C.c_void_p, C.c_ulonglong, C.c_void_p, C.c_size_t, C.c_void_p]
k.WriteProcessMemory.argtypes = k.ReadProcessMemory.argtypes
def rd(a, n):
    b = C.create_string_buffer(n); return b.raw if k.ReadProcessMemory(h, a, b, n, None) else b''
a = 0; m = M(); base = None
while k.VirtualQueryEx(h, a, C.byref(m), C.sizeof(m)):
    if m.st == 0x1000 and rd(m.b, 4) == b'XBEH':
        t = m.b - 0x10000
        g = rd(t + 0x624F00, 4)
        if g and struct.unpack('<I', g)[0]: base = t; break
    a = m.b + m.n
print('base', base and hex(base))
u = lambda v: struct.unpack('<I', rd(base + v, 4))[0]
eng = u(u(0x624F00) + 0x34); player = u(u(u(u(eng + 0x44) + 0x2C)) + 0x30); pawn = u(player + 0x2B4)
print('at %.0f %.0f %.0f' % struct.unpack('<3f', rd(base + pawn + 0xE8, 12)))
if pos: print('yaw', struct.unpack('<i', rd(base + player + 0xF8, 4))[0]); sys.exit()
wr = lambda v, b: k.WriteProcessMemory(h, base + v, b, len(b), None)
if what == 'elite': wr(u(player + 0x584) + 0x84, b'\5'); sys.exit()
if what == 'goto':
    a = [float(v) for v in sys.argv[3:]]
    if len(a) > 3: wr(player + 0xF4, struct.pack('<3i', 0, int(a[3]), 0)); wr(pawn + 0xF8, struct.pack('<i', int(a[3])))
    wr(pawn + 0xE8, struct.pack('<3f', *a[:3])); sys.exit()
print('health was', u(pawn + 0x420)); k.WriteProcessMemory(h, base + pawn + 0x420, struct.pack('<i', health), 4, None); print('now', u(pawn + 0x420))
z = struct.unpack('<f', rd(base + pawn + 0xF0, 4))[0]; k.WriteProcessMemory(h, base + pawn + 0xF0, struct.pack('<f', z + 1800), 4, None)
