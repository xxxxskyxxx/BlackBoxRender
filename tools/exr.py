# EXR 안의 빛 채널을 더해 최종 그림과 비교한다: python tools/exr.py 파일.exr
import sys, struct, zlib, numpy as np
b = open(sys.argv[1], 'rb').read(); o = 8; A = {}
def z(o): e = b.index(0, o); return b[o:e].decode(), e + 1
while b[o]:
    n, o = z(o); t, o = z(o); s, = struct.unpack_from('<i', b, o); o += 4; A[n] = b[o:o + s]; o += s
o += 1; ch = []; c = A['channels']; p = 0
while c[p]: e = c.index(0, p); ch.append((c[p:e].decode(), struct.unpack_from('<i', c, e + 1)[0])); p = e + 17
x0, y0, x1, y1 = struct.unpack('<4i', A['dataWindow']); W, H = x1 - x0 + 1, y1 - y0 + 1; cp = A['compression'][0]; nl = {0: 1, 1: 1, 2: 1, 3: 16}[cp]; nb = (H + nl - 1) // nl; off = struct.unpack_from('<%dQ' % nb, b, o)
sz = [2 if t == 1 else 4 for _, t in ch]; I = {n: np.zeros((H, W), np.float32) for n, _ in ch}
for q in off:
    y, s = struct.unpack_from('<ii', b, q); d = b[q + 8:q + 8 + s]; rows = min(nl, H - (y - y0)); want = rows * W * sum(sz)
    if cp and s < want:
        r = np.frombuffer(zlib.decompress(d), np.uint8).astype(np.int64); r = (np.cumsum(np.concatenate([r[:1], r[1:] - 128])) & 255).astype(np.uint8); h = (len(r) + 1) // 2; u = np.empty(len(r), np.uint8); u[0::2] = r[:h]; u[1::2] = r[h:]; d = u.tobytes()
    p = 0
    for r in range(rows):
        for (n, t), k in zip(ch, sz): I[n][y - y0 + r] = np.frombuffer(d, np.float16 if t == 1 else np.float32, W, p); p += W * k
L = ['diffuse_direct', 'diffuse_gi', 'specular', 'reflection', 'refraction', 'translucency', 'sss', 'emission', 'background']; print(W, H, sorted({n.rsplit('.', 1)[0] for n in I}))
g = lambda n: np.stack([I[(n + '.' if n else '') + c] for c in 'RGB'], -1)
if all(n + '.R' in I for n in L):
    S = sum(g(n) for n in L); F = g(''); print('sum vs final: max rel', float(np.max(np.abs(S - F) / (F + 1e-2))), 'mean', float(F.mean()), float(S.mean()))
if 'raw_light.R' in I:
    D = g('diffuse_color'); m = D > .02; P = (g('raw_light') + g('raw_gi')) * D; Q = g('diffuse_direct') + g('diffuse_gi'); print('raw x color vs diffuse: max rel', float(np.max((np.abs(P - Q) / (Q + 1e-2))[m])))
