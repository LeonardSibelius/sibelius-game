# word_mesh.py - a word as solid 3D letters, straight from a TrueType font: plain Python (no numpy, no
# Unreal), so it runs inside the editor's Python and can be checked outside it.
#
# Made for the theatre's SIBELIUS sign (theatre_sign.py) after Text3D letters, saved in the level,
# drew nothing in the game. The engine's own Roboto Bold Condensed (Apache 2.0) has the shapes.
#
# Space of the result, in cm: the word reads along +X, centred on X = 0; letters stand up along +Z
# from the baseline at Z = 0; the face is the plane Y = 0 looking toward +Y, and the letters are
# DEPTH deep toward -Y. front() is the face's triangles, body() the sides and back.
import math
import struct

FONT = "C:/Program Files/Epic Games/UE_5.7/Engine/Content/Slate/Fonts/Roboto-BoldCondensed.ttf"
CURVE_STEPS = 6


def _tables(data):
    n = struct.unpack(">H", data[4:6])[0]
    t = {}
    for i in range(n):
        tag, _, off, length = struct.unpack(">4sIII", data[12 + 16 * i:28 + 16 * i])
        t[tag.decode("latin-1")] = (off, length)
    return t


def _cmap(data, t):
    off = t["cmap"][0]
    n = struct.unpack(">H", data[off + 2:off + 4])[0]
    for i in range(n):
        plat, enc, sub = struct.unpack(">HHI", data[off + 4 + 8 * i:off + 12 + 8 * i])
        s = off + sub
        if plat == 3 and enc == 1 and struct.unpack(">H", data[s:s + 2])[0] == 4:
            segx2 = struct.unpack(">H", data[s + 6:s + 8])[0]
            seg = segx2 // 2
            ends = struct.unpack(f">{seg}H", data[s + 14:s + 14 + segx2])
            starts = struct.unpack(f">{seg}H", data[s + 16 + segx2:s + 16 + 2 * segx2])
            deltas = struct.unpack(f">{seg}h", data[s + 16 + 2 * segx2:s + 16 + 3 * segx2])
            ro_at = s + 16 + 3 * segx2
            ros = struct.unpack(f">{seg}H", data[ro_at:ro_at + segx2])

            def glyph(ch):
                c = ord(ch)
                for k in range(seg):
                    if starts[k] <= c <= ends[k]:
                        if ros[k] == 0:
                            return (c + deltas[k]) & 0xFFFF
                        a = ro_at + 2 * k + ros[k] + 2 * (c - starts[k])
                        g = struct.unpack(">H", data[a:a + 2])[0]
                        return (g + deltas[k]) & 0xFFFF if g else 0
                return 0
            return glyph
    raise ValueError("no unicode cmap")


def _outline(data, t, loc_long, gid):
    """The glyph's contours as lists of (x, y) font units, curves flattened."""
    lo = t["loca"][0]
    if loc_long:
        a, b = struct.unpack(">II", data[lo + 4 * gid:lo + 4 * gid + 8])
    else:
        a, b = (2 * v for v in struct.unpack(">HH", data[lo + 2 * gid:lo + 2 * gid + 4]))
    if a == b:
        return []
    g = t["glyf"][0] + a
    nc = struct.unpack(">h", data[g:g + 2])[0]
    if nc < 0:
        raise ValueError(f"glyph {gid} is composite")
    ends = struct.unpack(f">{nc}H", data[g + 10:g + 10 + 2 * nc])
    npts = ends[-1] + 1
    p = g + 10 + 2 * nc
    p += 2 + struct.unpack(">H", data[p:p + 2])[0]
    flags = []
    while len(flags) < npts:
        f = data[p]; p += 1
        flags.append(f)
        if f & 8:
            r = data[p]; p += 1
            flags.extend([f] * r)
    xs, ys = [], []
    for coords, short, same in ((xs, 2, 16), (ys, 4, 32)):
        v = 0
        for f in flags:
            if f & short:
                d = data[p]; p += 1
                v += d if f & same else -d
            elif not f & same:
                v += struct.unpack(">h", data[p:p + 2])[0]; p += 2
            coords.append(v)
    contours, start = [], 0
    for e in ends:
        pts = [(xs[i], ys[i], bool(flags[i] & 1)) for i in range(start, e + 1)]
        start = e + 1
        # Quadratic B-splines: two off-curve points in a row imply an on-curve point between them.
        full = []
        for i, q in enumerate(pts):
            prev = pts[i - 1]
            if not q[2] and not prev[2]:
                full.append(((q[0] + prev[0]) / 2.0, (q[1] + prev[1]) / 2.0, True))
            full.append(q)
        k0 = next(i for i, q in enumerate(full) if q[2])
        full = full[k0:] + full[:k0]
        out, i, n = [], 0, len(full)
        while i < n:
            a0 = full[i]
            b0 = full[(i + 1) % n]
            if b0[2]:
                out.append((a0[0], a0[1])); i += 1
            else:
                c0 = full[(i + 2) % n]
                for s in range(CURVE_STEPS):
                    u = s / CURVE_STEPS
                    out.append(((1 - u) ** 2 * a0[0] + 2 * (1 - u) * u * b0[0] + u * u * c0[0],
                                (1 - u) ** 2 * a0[1] + 2 * (1 - u) * u * b0[1] + u * u * c0[1]))
                i += 2
        contours.append(out)
    return contours


def _area(poly):
    return 0.5 * sum(poly[i - 1][0] * poly[i][1] - poly[i][0] * poly[i - 1][1] for i in range(len(poly)))


def _cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def _segments_cross(p, q, r, s):
    d1, d2, d3, d4 = _cross(r, s, p), _cross(r, s, q), _cross(p, q, r), _cross(p, q, s)
    return ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)) and d1 and d2 and d3 and d4


def _bridge(outer, hole, others):
    """Splice a hole into the outer ring through a segment that crosses no edge."""
    hi = max(range(len(hole)), key=lambda i: hole[i][0])
    m = hole[hi]
    edges = [(r[i - 1], r[i]) for r in [outer, hole] + others for i in range(len(r))]
    for oi in sorted(range(len(outer)), key=lambda i: (outer[i][0] - m[0]) ** 2 + (outer[i][1] - m[1]) ** 2):
        v = outer[oi]
        if not any(_segments_cross(m, v, a, b) for a, b in edges if v not in (a, b) and m not in (a, b)):
            return outer[:oi + 1] + hole[hi:] + hole[:hi + 1] + outer[oi:]
    raise ValueError("no bridge for a hole")


def _triangulate(ring):
    """Ear clipping of a counter-clockwise ring (bridged holes allowed): index triples into ring."""
    idx = list(range(len(ring)))
    tris = []
    guard = 0
    while len(idx) > 3 and guard < 10 * len(ring) ** 2:
        guard += 1
        n = len(idx)
        for k in range(n):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % n]
            a, b, c = ring[i0], ring[i1], ring[i2]
            if _cross(a, b, c) <= 1e-9:
                continue
            inside = False
            for j in idx:
                if j in (i0, i1, i2):
                    continue
                p = ring[j]
                if p in (a, b, c):
                    continue
                if _cross(a, b, p) >= 0 and _cross(b, c, p) >= 0 and _cross(c, a, p) >= 0:
                    inside = True
                    break
            if not inside:
                tris.append((i0, i1, i2))
                del idx[k]
                break
        else:
            break
    if len(idx) == 3:
        tris.append(tuple(idx))
    return tris


def word(text, cap_height_cm, max_width_cm, depth_cm, tracking=0.04, font=FONT):
    """(front, body): each a (vertices, triangles) pair in the space described at the top."""
    data = open(font, "rb").read()
    t = _tables(data)
    head = t["head"][0]
    loc_long = struct.unpack(">h", data[head + 50:head + 52])[0] == 1
    upm = struct.unpack(">H", data[head + 18:head + 20])[0]
    n_hm = struct.unpack(">H", data[t["hhea"][0] + 34:t["hhea"][0] + 36])[0]
    glyph = _cmap(data, t)
    hm = t["hmtx"][0]
    cap = max(y for x, y in sum(_outline(data, t, loc_long, glyph("I")), []))
    pen, letters = 0.0, []
    for ch in text:
        gid = glyph(ch)
        adv = struct.unpack(">H", data[hm + 4 * min(gid, n_hm - 1):hm + 4 * min(gid, n_hm - 1) + 2])[0]
        letters.append([[(x + pen, y) for x, y in c] for c in _outline(data, t, loc_long, gid)])
        pen += adv + tracking * upm
    xs = [x for L in letters for c in L for x, y in c]
    scale = min(cap_height_cm / cap, max_width_cm / (max(xs) - min(xs)))
    mid = (max(xs) + min(xs)) / 2.0

    front_v, front_t, body_v, body_t = [], [], [], []
    for L in letters:
        rings = [[((x - mid) * scale, y * scale) for x, y in c] for c in L]
        outers = [r for r in rings if _area(r) < 0]      # TrueType: outer rings clockwise, holes not
        holes = [r for r in rings if _area(r) > 0]
        for o in outers:
            o = o[::-1]                                     # counter-clockwise for ear clipping
            mine = [h[::-1] for h in holes if _inside(h[0], o)]
            ring = o
            for h in sorted(mine, key=lambda h: -max(p[0] for p in h)):
                ring = _bridge(ring, h, [x for x in mine if x is not h])
            base = len(front_v)
            front_v += [(x, 0.0, z) for x, z in ring]
            front_t += [(base + a, base + c, base + b) for a, b, c in _triangulate(ring)]
        # Sides: a quad per edge from the face back DEPTH; the back: the face again, turned round.
        for r in rings:
            for i in range(len(r)):
                (x0, z0), (x1, z1) = r[i - 1], r[i]
                b = len(body_v)
                body_v += [(x0, 0.0, z0), (x1, 0.0, z1), (x1, -depth_cm, z1), (x0, -depth_cm, z0)]
                body_t += [(b, b + 2, b + 1), (b, b + 3, b + 2)]   # facing out of the letter
    nb = len(body_v)
    body_v += [(x, -depth_cm, z) for x, y, z in front_v]
    body_t += [(nb + a, nb + c, nb + b) for a, b, c in front_t]
    return (front_v, front_t), (body_v, body_t)


def _inside(p, ring):
    x, y, c = p[0], p[1], False
    for i in range(len(ring)):
        (x0, y0), (x1, y1) = ring[i - 1], ring[i]
        if (y0 > y) != (y1 > y) and x < (x1 - x0) * (y - y0) / (y1 - y0) + x0:
            c = not c
    return c


if __name__ == "__main__":
    # Check outside Unreal: draw the face's triangles.
    import sys
    from PIL import Image, ImageDraw
    (fv, ft), (bv, bt) = word("SIBELIUS", 54.0, 270.0, 8.0)
    xs, zs = [v[0] for v in fv], [v[2] for v in fv]
    print(f"face: {len(fv)} vertices, {len(ft)} triangles; body {len(bv)} / {len(bt)}; "
          f"x {min(xs):.1f}..{max(xs):.1f} z {min(zs):.1f}..{max(zs):.1f}")
    s = 4.0
    im = Image.new("RGB", (int((max(xs) - min(xs)) * s) + 40, int((max(zs) - min(zs)) * s) + 40), "black")
    d = ImageDraw.Draw(im)
    for a, b, c in ft:
        pts = [((fv[i][0] - min(xs)) * s + 20, (max(zs) - fv[i][2]) * s + 20) for i in (a, b, c)]
        d.polygon(pts, fill=(255, 190, 90), outline=(120, 60, 0))
    im.save(sys.argv[1] if len(sys.argv) > 1 else "word_preview.png")
