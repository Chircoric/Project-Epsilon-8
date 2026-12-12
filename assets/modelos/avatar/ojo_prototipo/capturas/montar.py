# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# blender --background --python montar.py -- salida.png x0 y0 w h escala fila1_a fila1_b [fila2_a fila2_b ...]
import bpy, sys, numpy as np
a = sys.argv[sys.argv.index("--") + 1:]
out, x0, y0, w, h, k = a[0], int(a[1]), int(a[2]), int(a[3]), int(a[4]), int(a[5])
files = a[6:]
def load(p):
    im = bpy.data.images.load(p)
    W, H = im.size
    px = np.array(im.pixels[:], dtype=np.float32).reshape(H, W, 4)[::-1]  # fila 0 arriba
    c = px[y0:y0 + h, x0:x0 + w]
    return np.repeat(np.repeat(c, k, 0), k, 1)
tiles = [load(f) for f in files]
rows = [np.concatenate([tiles[i], np.ones((h * k, 6, 4), np.float32), tiles[i + 1]], 1) for i in range(0, len(tiles), 2)]
sep = np.ones((6, rows[0].shape[1], 4), np.float32)
img = rows[0]
for r in rows[1:]:
    img = np.concatenate([img, sep, r], 0)
H, W = img.shape[:2]
o = bpy.data.images.new("m", W, H, alpha=True)
o.pixels[:] = img[::-1].ravel()
o.filepath_raw = out
o.file_format = "PNG"
o.save()
