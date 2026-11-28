"""fbxread.py - kleiner Leser fuer binaere FBX-Dateien (nur Geometrie: Punkte, Polygone, UV). Ohne Fremdbibliotheken.
load_mesh(path) -> dict(V (n,3) float, F (m,3) int Dreiecke, UV (m,3,2) je Dreiecksecke, up_axis, unit)"""
import struct, zlib
import numpy as np


def _read_props(buf, off, n):
    props = []
    for _ in range(n):
        t = chr(buf[off]); off += 1
        if t == 'Y':
            props.append(struct.unpack_from('<h', buf, off)[0]); off += 2
        elif t == 'C':
            props.append(bool(buf[off])); off += 1
        elif t == 'I':
            props.append(struct.unpack_from('<i', buf, off)[0]); off += 4
        elif t == 'F':
            props.append(struct.unpack_from('<f', buf, off)[0]); off += 4
        elif t == 'D':
            props.append(struct.unpack_from('<d', buf, off)[0]); off += 8
        elif t == 'L':
            props.append(struct.unpack_from('<q', buf, off)[0]); off += 8
        elif t in 'fdlib':
            alen, enc, clen = struct.unpack_from('<III', buf, off); off += 12
            raw = buf[off:off + clen]; off += clen
            if enc == 1:
                raw = zlib.decompress(raw)
            dt = {'f': '<f4', 'd': '<f8', 'l': '<i8', 'i': '<i4', 'b': 'u1'}[t]
            props.append(np.frombuffer(raw, dtype=dt, count=alen))
        elif t in 'SR':
            ln = struct.unpack_from('<I', buf, off)[0]; off += 4
            props.append(bytes(buf[off:off + ln])); off += ln
        else:
            raise ValueError('FBX: unbekannter Typ %r' % t)
    return props


def _read_node(buf, off, wide):
    if wide:
        end, nprop, plen = struct.unpack_from('<QQQ', buf, off); off += 24
    else:
        end, nprop, plen = struct.unpack_from('<III', buf, off); off += 12
    nlen = buf[off]; off += 1
    if end == 0:
        return None, off
    name = bytes(buf[off:off + nlen]).decode('ascii', 'replace'); off += nlen
    props = _read_props(buf, off, nprop)
    off += plen
    kids = []
    null = 25 if wide else 13
    while off < end:
        if end - off == null:
            off = end
            break
        k, off = _read_node(buf, off, wide)
        if k is None:
            break
        kids.append(k)
    return {'name': name, 'props': props, 'kids': kids}, end


def parse(path):
    buf = memoryview(open(path, 'rb').read())
    assert bytes(buf[:20]) == b'Kaydara FBX Binary  ', 'keine binaere FBX-Datei'
    ver = struct.unpack_from('<I', buf, 23)[0]
    wide = ver >= 7500
    off = 27
    top = []
    while off < len(buf) - 200:
        n, off = _read_node(buf, off, wide)
        if n is None:
            break
        top.append(n)
    return {'version': ver, 'nodes': top}


def find(nodes, name):
    return [n for n in nodes if n['name'] == name]


def child(n, name):
    for k in n['kids']:
        if k['name'] == name:
            return k
    return None


def load_mesh(path):
    doc = parse(path)
    objs = find(doc['nodes'], 'Objects')[0]
    up, unit = 1, 1.0
    gs = find(doc['nodes'], 'GlobalSettings')
    if gs:
        p70 = child(gs[0], 'Properties70')
        for p in (p70['kids'] if p70 else []):
            if p['props'][0] == b'UpAxis':
                up = p['props'][-1]
            if p['props'][0] == b'UnitScaleFactor':
                unit = p['props'][-1]
    Vs, Fs, UVs = [], [], []
    base = 0
    for g in find(objs['kids'], 'Geometry'):
        vtx = child(g, 'Vertices')
        pvi = child(g, 'PolygonVertexIndex')
        if vtx is None or pvi is None:
            continue
        V = np.asarray(vtx['props'][0], float).reshape(-1, 3)
        idx = np.asarray(pvi['props'][0], np.int64)
        uvl = child(g, 'LayerElementUV')
        uv = uvi = None
        if uvl is not None:
            uv = np.asarray(child(uvl, 'UV')['props'][0], float).reshape(-1, 2)
            mp = child(uvl, 'MappingInformationType')['props'][0]
            rf = child(uvl, 'ReferenceInformationType')['props'][0]
            if rf in (b'IndexToDirect', b'Index'):
                uvi = np.asarray(child(uvl, 'UVIndex')['props'][0], np.int64)
            else:
                uvi = np.arange(len(idx)) if mp == b'ByPolygonVertex' else None
            if mp in (b'ByVertice', b'ByVertex'):
                uvi = ('vert', uvi)
        # Polygone -> Dreiecke (Faecher)
        ends = np.nonzero(idx < 0)[0]
        real = np.where(idx < 0, -idx - 1, idx)
        start = 0
        tris, tuv = [], []
        if np.all(np.diff(np.concatenate([[-1], ends])) == 3):     # schon alles Dreiecke
            F = real.reshape(-1, 3)
            corner = np.arange(len(idx)).reshape(-1, 3)
            tris = F
            if uv is not None:
                if isinstance(uvi, tuple):
                    tuv = uv[(uvi[1] if uvi[1] is not None else np.arange(len(V)))[F]]
                else:
                    tuv = uv[uvi[corner]]
        else:
            tl, cl = [], []
            for e in ends:
                poly = list(range(start, e + 1))
                for k in range(1, len(poly) - 1):
                    cl.append((poly[0], poly[k], poly[k + 1]))
                start = e + 1
            corner = np.array(cl)
            tris = real[corner]
            if uv is not None:
                if isinstance(uvi, tuple):
                    tuv = uv[(uvi[1] if uvi[1] is not None else np.arange(len(V)))[tris]]
                else:
                    tuv = uv[uvi[corner]]
        Vs.append(V); Fs.append(np.asarray(tris) + base)
        UVs.append(np.asarray(tuv) if uv is not None else np.zeros((len(tris), 3, 2)))
        base += len(V)
    return {'V': np.concatenate(Vs), 'F': np.concatenate(Fs), 'UV': np.concatenate(UVs), 'up_axis': up, 'unit': unit,
            'version': doc['version']}
