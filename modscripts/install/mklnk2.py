"""mklnk2.py ZIEL ARBEITSORDNER BESCHREIBUNG AUSGABE.lnk [dir] - Windows-Verknuepfung MIT Ziel-ID-Liste (wie mslink): Arbeitsplatz ->
Laufwerk -> Restpfad, dazu LinkInfo, Name, Arbeitsordner, Symbol. (16.11. 20:44: die alte Verknuepfung ohne ID-Liste startete nicht.)"""
import struct, sys
target, workdir, desc, out = sys.argv[1:5]
isdir = len(sys.argv) > 5 and sys.argv[5] == "dir"
HasIDList, HasLinkInfo, HasName, HasWorkingDir, HasIconLocation, IsUnicode = 0x1, 0x2, 0x4, 0x10, 0x40, 0x80
flags = HasIDList | HasLinkInfo | HasName | HasWorkingDir | IsUnicode | (0 if isdir else HasIconLocation)
attrs = 0x10 if isdir else 0x20
clsid = bytes.fromhex("0114020000000000c000000000000046")
hdr = struct.pack("<I16sII", 0x4C, clsid, flags, attrs) + b"\0" * 24 + struct.pack("<IiIHHII", 0, 0, 1, 0, 0, 0, 0)
assert len(hdr) == 76
def item(data): return struct.pack("<H", len(data) + 2) + data
root, leaf = target.split("\\", 1)
items = item(bytes.fromhex("1F50") + bytes.fromhex("E04FD020EA3A6910A2D808002B30309D"))      # Arbeitsplatz
drive = (b"\x2F" + (root + "\\").encode("ascii")).ljust(23, b"\0")                             # Laufwerk "C:\"
items += item(drive)
prefix = bytes.fromhex("31" if isdir else "32") + b"\0" * 11
items += item(prefix + leaf.encode("mbcs" if sys.platform == "win32" else "latin-1") + b"\0\0")
idlist = struct.pack("<H", len(items) + 2) + items + b"\0\0"
label = b"\0"
volid = struct.pack("<IIII", 16 + len(label), 3, 0, 16) + label
base = target.encode("latin-1") + b"\0"
suffix = b"\0"
hsz = 0x1C
vol_off = hsz; base_off = vol_off + len(volid); suf_off = base_off + len(base)
li_size = suf_off + len(suffix)
linkinfo = struct.pack("<IIIIIII", li_size, hsz, 1, vol_off, base_off, 0, suf_off) + volid + base + suffix
def s(t): return struct.pack("<H", len(t)) + t.encode("utf-16-le")
data = hdr + idlist + linkinfo + s(desc) + s(workdir) + (b"" if isdir else s(target)) + b"\0\0\0\0"
open(out, "wb").write(data)
print(len(data), "Bytes")
