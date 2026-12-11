# mkicon.py - AESBuilder's icon: the space bee of GemX's boot screen (GemX's doc/images/gemx-boot.png)
#
#   py -I tools\mkicon.py [BOOT.png] [OUT.ico] [PREVIEW.png]
#
# The bee is cut out of the picture, the black of space around it made transparent (the dark pixels reached from
# the cut's edges; then the shapes apart from the bee: stars), made square and scaled to each
# of Windows' icon sizes (the small ones the head alone) (each pixel the area-weighted average of the ones it covers, alpha premultiplied).  The .ico
# holds each size as a PNG (Windows Vista and later read those).  src\aesbuilder.ico is this script's, committed:
# the build needs neither GemX nor this script (src\aesbuilder.rc puts it in AESBuilder.exe).
import os, struct, sys, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
BOOT = r'D:\claudelocal\wt\GemX\doc\images\gemx-boot.png'
CROP = (628, 372, 422, 290)     # the bee in gemx-boot.png (1536x1024): x, y, width, height (the trail's end out)
HEAD = (812, 420, 148, 124)     # its helmeted head: the small sizes' (the whole bee a blur at 16)
SMALL = 24                      # this size and smaller: the head
DARK = 24                       # a pixel this dark (its brightest channel) is space, when reached from the edges
NEAR = 6                        # a shape this near (pixels) the bee's biggest, or one kept, is the bee's; the rest stars
SIZES = (256, 64, 48, 40, 32, 24, 20, 16)


def decode_png(data):
    """width, height, rows of RGBA bytes: an 8-bit RGB or RGBA PNG, not interlaced"""
    assert data[:8] == b'\x89PNG\r\n\x1a\n', 'not a PNG'
    pos, idat = 8, b''
    while pos < len(data):
        n, kind = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b'IHDR':
            w, h, depth, ctype, _, _, inter = struct.unpack('>IIBBBBB', body)
            assert depth == 8 and ctype in (2, 6) and not inter, 'an 8-bit RGB(A) PNG, not interlaced'
        elif kind == b'IDAT':
            idat += body
        pos += 12 + n
    bpp = 4 if ctype == 6 else 3
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b, c = prev[i], prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        if bpp == 3:
            line = bytearray(b for i in range(w) for b in (line[3 * i], line[3 * i + 1], line[3 * i + 2], 255))
        rows.append(line)
    return w, h, rows


def encode_png(w, h, px):
    """px: w*h (r, g, b, a) -> a PNG's bytes"""
    raw = b''.join(b'\0' + bytes(v for p in px[y * w:(y + 1) * w] for v in p) for y in range(h))
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def cut(rows, crop):
    """the bee (or its head): a square of (r, g, b, a), space transparent"""
    x0, y0, cw, ch = crop
    px = [list(rows[y0 + j][4 * (x0 + i):4 * (x0 + i) + 4]) for j in range(ch) for i in range(cw)]
    space = [False] * (cw * ch)
    todo = [k for k in range(cw * ch) if k % cw in (0, cw - 1) or k // cw in (0, ch - 1)]
    while todo:                                 # the dark reached from the edges
        k = todo.pop()
        if space[k] or max(px[k][:3]) > DARK:
            continue
        space[k] = True
        x, y = k % cw, k // cw
        todo += [k - 1] * (x > 0) + [k + 1] * (x < cw - 1) + [k - cw] * (y > 0) + [k + cw] * (y < ch - 1)
    shape, size = [-1] * (cw * ch), {}          # the rest's shapes (its dark outlines part the bee in several)
    for s in range(cw * ch):
        if space[s] or shape[s] >= 0:
            continue
        todo, n = [s], 0
        shape[s] = s
        while todo:
            k = todo.pop()
            n += 1
            x, y = k % cw, k // cw
            for m in [k - 1] * (x > 0) + [k + 1] * (x < cw - 1) + [k - cw] * (y > 0) + [k + cw] * (y < ch - 1):
                if not space[m] and shape[m] < 0:
                    shape[m] = s
                    todo.append(m)
        size[s] = n
    keep = {max(size, key=size.get)}            # the biggest, then each shape near one kept (stars stay apart)
    grown = True
    while grown:
        grown = False
        near = set()
        for k in range(cw * ch):
            if shape[k] in keep:
                x, y = k % cw, k // cw
                for v in range(max(0, y - NEAR), min(ch, y + NEAR + 1)):
                    for u in range(max(0, x - NEAR), min(cw, x + NEAR + 1)):
                        m = shape[v * cw + u]
                        if m >= 0 and m not in keep:
                            near.add(m)
        if near:
            keep |= near
            grown = True
    side = max(cw, ch)
    out = [(0, 0, 0, 0)] * (side * side)
    dx, dy = (side - cw) // 2, (side - ch) // 2
    for k in range(cw * ch):
        if shape[k] in keep:
            out[(dy + k // cw) * side + dx + k % cw] = tuple(px[k])
    return side, out


def scale(side, px, n):
    """area-weighted average, alpha premultiplied: side x side -> n x n"""
    def weights(i):
        a, b = i * side / n, (i + 1) * side / n
        return [(s, min(b, s + 1) - max(a, s)) for s in range(int(a), min(side, int(b) + 1)) if min(b, s + 1) > max(a, s)]
    pre = [(r * a, g * a, b * a, a) for r, g, b, a in px]
    rowsum = []                                 # horizontally first
    cols = [weights(i) for i in range(n)]
    for y in range(side):
        line = pre[y * side:(y + 1) * side]
        rowsum.append([tuple(sum(line[s][c] * w for s, w in ws) for c in range(4)) for ws in cols])
    out = []
    for j in range(n):
        ws = weights(j)
        for i in range(n):
            v = [sum(rowsum[s][i][c] * w for s, w in ws) for c in range(4)]
            area = (side / n) ** 2
            a = v[3] / area
            out.append((0, 0, 0, 0) if a < 1 else tuple(min(255, round(v[c] / v[3])) for c in range(3)) + (min(255, round(a)),))
    return out


def main():
    boot = sys.argv[1] if len(sys.argv) > 1 else BOOT
    ico = sys.argv[2] if len(sys.argv) > 2 else os.path.join(REPO, 'src', 'aesbuilder.ico')
    w, h, rows = decode_png(open(boot, 'rb').read())
    bee, head = cut(rows, CROP), cut(rows, HEAD)
    images = [(n, encode_png(n, n, scale(*(head if n <= SMALL else bee), n))) for n in SIZES]
    head = struct.pack('<HHH', 0, 1, len(images))
    pos, dirs, body = 6 + 16 * len(images), b'', b''
    for n, png in images:
        dirs += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(png), pos)
        pos += len(png)
        body += png
    open(ico, 'wb').write(head + dirs + body)
    print('wrote', ico, ', '.join(str(n) for n in SIZES))
    if len(sys.argv) > 3:
        open(sys.argv[3], 'wb').write(images[0][1])


if __name__ == '__main__':
    main()
