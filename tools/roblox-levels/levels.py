"""Reads Roblox place files, the binary and the old XML kind, and writes small binary ones with only what Aordos uses.
   Needs nothing but Python 3.  Format: https://dom.rojo.space/binary.html

   py levels.py info level.rbxl              what is in it
   py levels.py pack level.rbxl small.rbxl   a small binary file with only what Aordos uses, also from the old text format.
                                             It looks large, but the build packs it well: Crossroads from 290 KB to 25 KB
"""
import math, re, struct, sys, collections
import xml.etree.ElementTree as ET

# ---- LZ4 blocks ----
def unpack(src, size):
    out = bytearray(); i = 0
    while i < len(src):
        step = src[i]; i += 1; n = step >> 4
        if n == 15:
            while True:
                b = src[i]; i += 1; n += b
                if b != 255: break
        out += src[i:i + n]; i += n
        if i >= len(src): break
        back = src[i] | src[i + 1] << 8; i += 2; n = step & 15
        if n == 15:
            while True:
                b = src[i]; i += 1; n += b
                if b != 255: break
        n += 4; start = len(out) - back
        if back >= n: out += out[start:start + n]
        else:
            for k in range(n): out.append(out[start + k])
    assert len(out) == size, 'damaged piece'
    return bytes(out)
def pack_lz4(src):
    """Looks for the longest repetition among the last places with the same 4 bytes."""
    n = len(src); out = bytearray(); seen = collections.defaultdict(list); i = start = 0
    def length(v):
        while v >= 255: out.append(255); v -= 255
        out.append(v)
    def step(lit, back, more):
        a = len(lit); m = more - 4 if back else 0
        out.append(min(a, 15) << 4 | min(m, 15))
        if a >= 15: length(a - 15)
        out.extend(lit)
        if back:
            out.extend((back & 255, back >> 8))
            if m >= 15: length(m - 15)
    while i < n - 12:
        key = src[i:i + 4]; best = 0; where = 0
        for p in reversed(seen[key][-32:]):
            if i - p > 65535: break
            k = 4
            while i + k < n - 5 and src[p + k] == src[i + k]: k += 1
            if k > best: best, where = k, p
        if best >= 4:
            step(src[start:i], i - where, best)
            for k in range(i, min(i + best, n - 4)): seen[src[k:k + 4]].append(k)
            i += best; start = i
        else: seen[key].append(i); i += 1
    step(src[start:], 0, 0)
    return bytes(out)

class Node:
    def __init__(self, cls): self.cls, self.props, self.children, self.parent, self.id = cls, {}, [], None, 0
    def walk(self):
        yield self
        for c in self.children: yield from c.walk()

# ---- Reading the binary kind. Values are (kind, value); the kinds have the numbers they have in the file ----
TEXT, BOOL, INT, FLOAT, NUMBER, BRICK, COLOR, VECTOR2, VECTOR3, CFRAME, ENUM, REF, COLOR8 = 1, 2, 3, 4, 5, 0xB, 0xC, 0xD, 0xE, 0x10, 0x12, 0x13, 0x1A
WAYS = [(1, 0, 0), (0, 1, 0), (0, 0, 1), (-1, 0, 0), (0, -1, 0), (0, 0, -1)]
def turn(i):
    x, y = WAYS[(i - 1) // 6], WAYS[(i - 1) % 6]; z = (x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0])
    return (x[0], y[0], z[0], x[1], y[1], z[1], x[2], y[2], z[2])
TURNS = {}
for _i in range(1, 37):
    if (_i - 1) // 6 % 3 != (_i - 1) % 6 % 3: TURNS[turn(_i)] = _i
def whole(b, n): return [b[i] << 24 | b[i + n] << 16 | b[i + 2 * n] << 8 | b[i + 3 * n] for i in range(n)]
def signed(b, n): return [(v >> 1) ^ -(v & 1) for v in whole(b, n)]
def floats(b, n): return [struct.unpack('>f', struct.pack('>I', v >> 1 | (v & 1) << 31))[0] for v in whole(b, n)]
def sums(v):
    a = 0; out = []
    for x in v: a += x; out.append(a)
    return out
def read_binary(data):
    assert data[:8] == b'<roblox!', 'not a place file'
    groups, by_id, roots, p = {}, {}, [], 32
    while True:
        name = data[p:p + 4]; packed, full = struct.unpack('<II', data[p + 4:p + 12]); p += 16; n = packed or full; b = data[p:p + n]; p += n
        if packed: assert b[:4] != b'\x28\xb5\x2f\xfd', 'packed with zstd'; b = unpack(b, full)
        if name == b'END\0': break
        if name == b'INST':
            g, l = struct.unpack('<II', b[:8]); cls = b[8:8 + l].decode(); q = 9 + l; c = struct.unpack('<I', b[q:q + 4])[0]; q += 4
            nodes = []
            for i in sums(signed(b[q:], c)): o = Node(cls); o.id = i; by_id[i] = o; nodes.append(o)
            groups[g] = nodes
        elif name == b'PROP':
            g, l = struct.unpack('<II', b[:8]); prop = b[8:8 + l].decode(); kind = b[8 + l]; B = b[9 + l:]; nodes = groups[g]; c = len(nodes); v = None
            if kind == TEXT:
                v, k = [], 0
                for _ in range(c): L = struct.unpack('<I', B[k:k + 4])[0]; v.append(B[k + 4:k + 4 + L]); k += 4 + L
            elif kind == BOOL: v = [x != 0 for x in B[:c]]
            elif kind == INT: v = signed(B, c)
            elif kind == FLOAT: v = floats(B, c)
            elif kind == NUMBER: v = list(struct.unpack('<%dd' % c, B[:8 * c]))
            elif kind in (BRICK, ENUM): v = whole(B, c)
            elif kind == REF: v = sums(signed(B, c))
            elif kind == VECTOR2: v = list(zip(floats(B, c), floats(B[4 * c:], c)))
            elif kind in (COLOR, VECTOR3): v = list(zip(floats(B, c), floats(B[4 * c:], c), floats(B[8 * c:], c)))
            elif kind == COLOR8: v = [(B[i], B[c + i], B[2 * c + i]) for i in range(c)]
            elif kind == CFRAME:
                turns, k = [], 0
                for _ in range(c):
                    t = B[k]; k += 1
                    if t: turns.append(turn(t))
                    else: turns.append(struct.unpack('<9f', B[k:k + 36])); k += 36
                v = list(zip(turns, zip(floats(B[k:], c), floats(B[k + 4 * c:], c), floats(B[k + 8 * c:], c))))
            if v is not None:
                for o, x in zip(nodes, v): o.props[prop] = (kind, x)
        elif name == b'PRNT':
            c = struct.unpack('<I', b[1:5])[0]
            for a, d in zip(sums(signed(b[5:], c)), sums(signed(b[5 + 4 * c:], c))):
                o = by_id[a]; o.parent = by_id.get(d); (o.parent.children if o.parent else roots).append(o)
    for o in by_id.values():
        for k, (kind, v) in o.props.items():
            if kind == REF: o.props[k] = (REF, by_id.get(v))
    return roots

# ---- Reading the XML kind ----
def read_xml(data):
    data = re.sub(rb'&#(x[0-8bcefBCEF]|x1[0-9a-fA-F]|[0-8]|1[124-9]|2[0-9]|3[01]);', b'', data)
    root = ET.fromstring(data); by_ref, roots = {}, []
    def num(t):
        t = (t or '0').strip()
        try: v = float(t)
        except ValueError: v = float('inf') if 'INF' in t.upper() and '-' not in t else 0.0
        return max(-1e30, min(1e30, v)) if v == v else 0.0
    def item(e, parent):
        o = Node(e.get('class')); o.parent = parent; by_ref[e.get('referent')] = o
        props = e.find('Properties')
        for q in props if props is not None else []:
            n, t = q.get('name'), q.tag; f = lambda k: num(q.findtext(k)); v = None
            if t in ('string', 'ProtectedString', 'Content', 'BinaryString'): v = (TEXT, ''.join(q.itertext()).encode())
            elif t == 'bool': v = (BOOL, (q.text or '').strip().lower() == 'true')
            elif t in ('int', 'int64'): v = (BRICK if n == 'BrickColor' else INT, int(num(q.text)))
            elif t == 'BrickColor': v = (BRICK, int(num(q.text)))
            elif t == 'float': v = (FLOAT, num(q.text))
            elif t == 'double': v = (NUMBER, num(q.text))
            elif t == 'token': v = (ENUM, int(num(q.text)))
            elif t == 'Ref': v = (REF, (q.text or '').strip())
            elif t == 'Vector3': v = (VECTOR3, (f('X'), f('Y'), f('Z')))
            elif t == 'Vector2': v = (VECTOR2, (f('X'), f('Y')))
            elif t == 'Color3uint8': c = int(num(q.text)); v = (COLOR8, (c >> 16 & 255, c >> 8 & 255, c & 255))
            elif t == 'Color3': v = (COLOR, (f('R'), f('G'), f('B'))) if q.find('R') is not None else (COLOR, tuple((int(num(q.text)) >> s & 255) / 255 for s in (16, 8, 0)))
            elif t in ('CoordinateFrame', 'CFrame'): v = (CFRAME, (tuple(f('R%d%d' % (i, j)) for i in range(3) for j in range(3)), (f('X'), f('Y'), f('Z'))))
            if v and n: o.props[n] = v
        for c in e.findall('Item'): o.children.append(item(c, o))
        return o
    for e in root.findall('Item'): roots.append(item(e, None))
    for r in roots:
        for o in r.walk():
            for k, (kind, v) in o.props.items():
                if kind == REF: o.props[k] = (REF, by_ref.get(v))
    return roots
def read(path):
    data = open(path, 'rb').read()
    return read_binary(data) if data[:8] == b'<roblox!' else read_xml(data)

# ---- Writing the binary kind ----
DEFAULT = { TEXT: b'', BOOL: False, INT: 0, FLOAT: 0.0, NUMBER: 0.0, BRICK: 194, COLOR: (1, 1, 1), VECTOR2: (0, 0), VECTOR3: (0, 0, 0), CFRAME: (turn(2), (0, 0, 0)), ENUM: 0, REF: None, COLOR8: (163, 162, 165) }
# What a property is when a file does not mention it. Every object of a class must have every property in the file, so this fills the holes
MISSING = { 'shape': 1, 'Shape': 1, 'Material': 256, 'size': (4, 1.2, 2), 'Size': (4, 1.2, 2), 'CanCollide': True, 'CanTouch': True, 'CanQuery': True, 'Enabled': True, 'Archivable': True, 'archivable': True, 'RequiresHandle': True, 'CanBeDropped': True,
            'MaxHealth': 100.0, 'Health': 100.0, 'Health_XML': 100.0, 'WalkSpeed': 16.0, 'JumpPower': 50.0, 'Range': 60.0, 'BlastRadius': 4.0, 'MaxActivationDistance': 32.0, 'Volume': 0.5, 'Scale': (1, 1, 1), 'MeshType': 0 }
def put_whole(v): b = [struct.pack('>I', x & 0xFFFFFFFF) for x in v]; return bytes(x[k] for k in range(4) for x in b)
def put_signed(v): return put_whole([(x << 1) ^ (x >> 31) for x in v])
def put_floats(v):
    out = []
    for x in v: i = struct.unpack('>I', struct.pack('>f', x))[0]; out.append((i << 1 | i >> 31) & 0xFFFFFFFF)
    return put_whole(out)
def put_ids(v): return put_signed([b - a for a, b in zip([0] + v, v)])
def write(roots, path, defaults={}, plain=False):   # plain: the pieces are not packed, because aordos.ps1 packs the whole file, which saves more
    nodes = [o for r in roots for o in r.walk()]; groups = collections.OrderedDict(); there = set(nodes)
    for o in nodes: groups.setdefault(o.cls, []).append(o)
    k = 0
    for g in groups.values():
        for o in g: o.id = k; k += 1
    out = bytearray(b'<roblox!\x89\xff\x0d\x0a\x1a\x0a\0\0' + struct.pack('<ii8x', len(groups), len(nodes)))
    def piece(name, b):
        small = b if plain else pack_lz4(b); use = small if len(small) < len(b) else b
        out.extend(name + struct.pack('<III', 0 if use is b else len(small), len(b), 0) + use)
    text = lambda s: struct.pack('<I', len(s)) + s
    for i, (cls, g) in enumerate(groups.items()): piece(b'INST', struct.pack('<I', i) + text(cls.encode()) + b'\0' + struct.pack('<I', len(g)) + put_ids([o.id for o in g]))
    for i, (cls, g) in enumerate(groups.items()):
        for name in sorted({n for o in g for n in o.props}):
            kind = next(o.props[name][0] for o in g if name in o.props)
            v = [o.props[name][1] if name in o.props and o.props[name][0] == kind else defaults.get((cls, name), MISSING.get(name, DEFAULT[kind])) for o in g]
            if kind == TEXT: b = b''.join(text(x) for x in v)
            elif kind == BOOL: b = bytes(v)
            elif kind == INT: b = put_signed(v)
            elif kind == FLOAT: b = put_floats(v)
            elif kind == NUMBER: b = struct.pack('<%dd' % len(v), *v)
            elif kind in (BRICK, ENUM): b = put_whole(v)
            elif kind == REF: b = put_ids([x.id if x in there else -1 for x in v])   # what was left out cannot be pointed to
            elif kind in (COLOR, VECTOR2, VECTOR3): b = b''.join(put_floats([x[a] for x in v]) for a in range(len(v[0])))
            elif kind == COLOR8: b = bytes(x[a] for a in range(3) for x in v)
            elif kind == CFRAME:
                b = b''
                for r, p in v: t = TURNS.get(tuple(round(x) for x in r)) if all(abs(x - round(x)) < 1e-4 for x in r) else None; b += bytes([t]) if t else b'\0' + struct.pack('<9f', *r)
                b += b''.join(put_floats([x[1][a] for x in v]) for a in range(3))
            piece(b'PROP', struct.pack('<I', i) + text(name.encode()) + bytes([kind]) + b)
    piece(b'PRNT', b'\0' + struct.pack('<I', len(nodes)) + put_ids([o.id for o in nodes]) + put_ids([o.parent.id if o.parent else -1 for o in nodes]))
    out.extend(b'END\0' + struct.pack('<III', 0, 9, 0) + b'</roblox>')
    open(path, 'wb').write(out)
    return len(out)

# ---- Leaving out what Aordos does not use ----
def known():
    """The classes and properties that the engine has, read from its own source code"""
    import os, glob
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'firmware', 'aordos', 'src', 'engine'); text = ''.join(open(p, encoding='utf-8').read() for p in glob.glob(folder + '/objects/*.cpp') + glob.glob(folder + '/objects/*.h') + [folder + '/place/place.cpp'])
    props = set(re.findall(r'(?:STORED|ENUMERATED|WORKED_OUT|REFERENCE|FRAMED|LOOKS|LOOKU|LOOKE)\([^"]*"(\w+)"', text)) | set(re.findall(r'Member::PROPERTY, "(\w+)"', text))
    names = re.search(r'FILE_NAMES\[\]\[2\] = \{(.*?)\};', text, re.S).group(1); props |= set(re.findall(r'\{ "(\w+)"', names))
    classes = set(re.findall(r'(?:CLASS|PLAIN)\(\w+, "(\w+)"', text)) | set(re.findall(r'\bX\((\w+)\)', text)) | set(re.findall(r'VALUE\((\w+),', text)) | set(re.findall(r'Class \w+ = \{ "(\w+)"', text))
    relatives = re.search(r'RELATIVES\[\]\[2\] = \{(.*?)\};', text, re.S).group(1); classes |= set(re.findall(r'\{ "(\w+)", "', relatives))
    missing = { 'CFrame', 'Size', 'size', 'shape', 'Anchored', 'BrickColor', 'PrimaryPart', 'Part0', 'Part1', 'C0', 'C1', 'Source', 'Value', 'Name', 'TopSurface', 'Grip', 'Disabled' } - props; assert not missing, 'the class table is written in a way this does not understand: %s' % missing
    return props - { 'Position', 'Orientation', 'Rotation', 'AssemblyLinearVelocity', 'AssemblyAngularVelocity' }, classes
# Some scripts are only links to Roblox's website. For the usual weapons there are our own in the folder 'weapons'
OURS = { b'1014475': 'sword', b'1014654': 'rocket', b'1014611': 'trowel', b'1014618': 'timebomb', b'1014651': 'slingshot' }
def fill_links(roots):
    import os
    for r in roots:
        for o in list(r.walk()):
            link = o.props.get('LinkedSource', (0, b''))[1]
            if not link or o.props.get('Source', (0, b''))[1].strip(): continue
            name = OURS.get(link.split(b'id=')[-1])
            if name: o.props['Source'] = (TEXT, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'weapons', name + '.luau'), 'rb').read().replace(b'\r', b'')); print('our own script for', o.parent.props['Name'][1].decode())
            else: print('left out, only a link:', o.parent.props['Name'][1].decode() + '.' + o.props['Name'][1].decode()); o.parent.children.remove(o)
USELESS = { 'Camera', 'Geometry', 'Debris', 'TweenService', 'RunService', 'UserInputService', 'ContextActionService', 'ContentProvider', 'InsertService', 'BadgeService', 'GamePassService', 'JointsService', 'MarketplaceService', 'TeleportService', 'PhysicsService', 'Chat', 'TestService', 'PointsService', 'GuiService', 'CollectionService', 'HttpService' }
def strip(roots):
    props, classes = known(); usual = { k: v for k, v in MISSING.items() }; usual.update(Anchored=False, Transparency=0.0, Disabled=False, Locked=None, Elasticity=0.5, Friction=0.3, Name=None)
    def keep(o):
        o.children = [c for c in o.children if keep(c)]
        if o.cls == 'HopperBin' and not any('Script' in c.cls for c in o.walk()): return False   # a tool of Roblox's own old editor
        if (o.cls not in classes or o.cls in USELESS) and not (o.children and o.cls in classes): return False
        o.props = { k: v for k, v in o.props.items() if k in props and not (k == 'Name' and v[1].decode('latin1') == o.cls) and not (k in ('Locked', 'Archivable', 'archivable', 'AttributesSerialize', 'Tags')) and not (k in usual and usual[k] is not None and v[1] == usual[k]) and not (v[0] == VECTOR3 and k in ('Velocity', 'RotVelocity') and v[1] == (0, 0, 0)) }
        for k in [k for k, v in o.props.items() if v[0] == REF and (v[1] is None or v[1].cls in USELESS)]: del o.props[k]
        if 'CFrame' in o.props and 'CoordinateFrame' in o.props: del o.props['CoordinateFrame']
        if 'Color3uint8' in o.props and 'BrickColor' in o.props: del o.props['Color3uint8' if o.props['BrickColor'][1] else 'BrickColor']
        return True
    return [r for r in roots if keep(r)]

if __name__ == '__main__':
    what, path = sys.argv[1:3]; roots = read(path); nodes = [o for r in roots for o in r.walk()]
    if what == 'info':
        print(len(nodes), 'objects'); print(', '.join('%s %d' % x for x in collections.Counter(o.cls for o in nodes).most_common()))
        src = [o.props['Source'][1] for o in nodes if 'Source' in o.props and o.props['Source'][1]]; print(len(src), 'scripts,', sum(map(len, src)), 'characters, different ones:', len(set(src)))
    elif what == 'pack': fill_links(roots); print(write(strip(roots), sys.argv[3], plain=True), 'bytes')
