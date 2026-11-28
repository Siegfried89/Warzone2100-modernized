"""mklnk.py ZIEL.exe ARBEITSORDNER BESCHREIBUNG AUSGABE.lnk - minimale Windows-Verknuepfung (MS-SHLLINK, LinkInfo + Unicode-Strings)"""
import struct, sys
target, workdir, desc, out = sys.argv[1:5]
attrs = 0x10 if (len(sys.argv) > 5 and sys.argv[5] == "dir") else 0x20
HasLinkInfo, HasName, HasWorkingDir, HasIconLocation, IsUnicode = 0x2, 0x4, 0x10, 0x40, 0x80
flags = HasLinkInfo | HasName | HasWorkingDir | IsUnicode | (0 if (len(sys.argv) > 5 and sys.argv[5] == "dir") else HasIconLocation)
clsid = bytes.fromhex("0114020000000000c000000000000046")
hdr = struct.pack("<I16sII", 0x4C, clsid, flags, attrs) + b"\0" * 24 + struct.pack("<IiIHHII", 0, 0, 1, 0, 0, 0, 0)
assert len(hdr) == 76
label = b"\0"
volid = struct.pack("<IIII", 16 + len(label), 3, 0, 16) + label
base = target.encode("mbcs" if sys.platform == "win32" else "latin-1") + b"\0"
suffix = b"\0"
hsz = 0x1C
vol_off = hsz; base_off = vol_off + len(volid); suf_off = base_off + len(base)
li_size = suf_off + len(suffix)
linkinfo = struct.pack("<IIIIIII", li_size, hsz, 1, vol_off, base_off, 0, suf_off) + volid + base + suffix
def s(t): return struct.pack("<H", len(t)) + t.encode("utf-16-le")
data = hdr + linkinfo + s(desc) + s(workdir) + (s(target) if attrs == 0x20 else b"") + b"\0\0\0\0"
open(out, "wb").write(data)
print(len(data), "Bytes")
