#!/usr/bin/env python3
"""Makes a stand-in of the game to test the DLL in, without the game: the real DarkSoulsII.exe with its
start replaced. It loads harness.dll and waits, with all of the game's code at its real addresses.

    make.py DarkSoulsII.exe OUT.exe [plain|mod|unknown]

mod: as if the Baby Jump mod had changed the jump. unknown: as if it were another version.
Needs pefile. Never share what this makes: it's the game's own code.
"""
import struct
import sys

import pefile

src, dst, kind = sys.argv[1:4]
pe = pefile.PE(src)
x64 = pe.OPTIONAL_HEADER.Magic == 0x20B
base = pe.OPTIONAL_HEADER.ImageBase
data = bytearray(pe.__data__[:])
off = pe.get_offset_from_rva

# Only the imports that the test needs.
keep, fn = b"", {}
for d in pe.DIRECTORY_ENTRY_IMPORT:
    if d.dll.lower() in (b"kernel32.dll", b"xinput1_3.dll"):
        o = d.struct.get_file_offset()
        keep += data[o:o + 20]
        fn.update({i.name: i.address - base for i in d.imports if i.name})
imp = pe.OPTIONAL_HEADER.DATA_DIRECTORY[1]
data[off(imp.VirtualAddress):off(imp.VirtualAddress) + imp.Size] = keep.ljust(imp.Size, b"\0")

ep = pe.OPTIONAL_HEADER.AddressOfEntryPoint
load, sleep = fn[b"LoadLibraryA"], fn[b"Sleep"]
if x64:
    code = b"\x48\x83\xEC\x28" + b"\x48\x8D\x0D" + struct.pack("<i", 0x40 - 11)
    code += b"\xFF\x15" + struct.pack("<i", load - (ep + len(code) + 6))
    code += b"\xB9\xFF\xFF\xFF\xFF"
    code += b"\xFF\x15" + struct.pack("<i", sleep - (ep + len(code) + 6))
else:
    code = b"\xE8\0\0\0\0\x5B"  # call; pop ebx: ebx is ep + 5
    code += b"\x8D\x43" + bytes([0x40 - 5]) + b"\x50" + b"\xFF\x93" + struct.pack("<i", load - (ep + 5))
    code += b"\x6A\xFF" + b"\xFF\x93" + struct.pack("<i", sleep - (ep + 5))
code = code.ljust(0x40, b"\xCC") + b"harness.dll\0"
data[off(ep):off(ep) + len(code)] = code

if kind == "mod":
    at, new = (0x381E1C, b"\x49\xBA" + b"\x11" * 8 + b"\x41\xFF\xE2\x90\x90\x90") if x64 else (0x3A7364, b"\xE9" + b"\x11" * 4 + b"\x90\x90\x90")
    data[off(at):off(at) + len(new)] = new
if kind == "unknown":
    at = pe.OPTIONAL_HEADER.get_field_absolute_offset("SizeOfImage")
    struct.pack_into("<I", data, at, pe.OPTIONAL_HEADER.SizeOfImage + 0x1000)
open(dst, "wb").write(data)
