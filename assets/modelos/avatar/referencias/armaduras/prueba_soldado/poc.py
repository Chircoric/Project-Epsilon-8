# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Prueba: soldado entero de Tripo -> piezas modulares ajustadas al cuerpo, reducidas y con relieve horneado.
#   blender -b --python poc.py
import bpy, bmesh, numpy as np, math, os, time
from mathutils import Vector, Matrix

SOL = 'C:/Users/Admin/Downloads/sci-fi soldier 3d model humano.glb'
AV = 'C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar/avatar.blend'
OUT = 'C:/Users/Admin/Desktop/PROYECTO EPLSILON-0/EpsilonEngine/assets/modelos/avatar/referencias/armaduras/prueba_soldado'
os.makedirs(OUT, exist_ok=True)
T0 = time.time()
def log(*a): print('L %5.0fs' % (time.time() - T0), *a, flush=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

# ---------- cuerpo del juego ----------
with bpy.data.libraries.load(AV) as (a, b):
    b.objects = ['cuerpo']
body = bpy.data.objects['cuerpo']
sc.collection.objects.link(body)
def verts(o):
    n = len(o.data.vertices)
    c = np.empty(n * 3); o.data.vertices.foreach_get('co', c)
    c = c.reshape(-1, 3)
    m = np.array(o.matrix_world)
    return c @ m[:3, :3].T + m[:3, 3]
BV = verts(body)
log('cuerpo', len(BV), BV.min(0).round(3), BV.max(0).round(3))

# ---------- soldado: figura frontal ----------
bpy.ops.import_scene.gltf(filepath=SOL)
todas = [o for o in sc.objects if o.type == 'MESH' and o.name != 'cuerpo']
frontal = []
for o in todas:
    p = verts(o)
    if (p[:, 0].min() + p[:, 0].max()) / 2 < -0.2:
        frontal.append(o)
    else:
        bpy.data.objects.remove(o)
brazo_obj = None
for o in frontal:
    p = verts(o)
    if o.name == 'tripo_part_13': brazo_obj = o
CX, S, Z0 = -0.363, 2.95, 0.029
M = Matrix.Translation((0, 0, Z0)) @ Matrix.Scale(S, 4) @ Matrix.Translation((-CX, 0, 0))
for o in frontal:
    o.data.transform(M @ o.matrix_world)
    o.matrix_world = Matrix()
brazo_sol = verts(brazo_obj)
bpy.ops.object.select_all(action='DESELECT')
for o in frontal: o.select_set(True)
sc.view_layers[0].objects.active = frontal[0]
bpy.ops.object.join()
sol = bpy.context.view_layer.objects.active
log('soldado unido', len(sol.data.polygons))
bm = bmesh.new(); bm.from_mesh(sol.data)
bmesh.ops.triangulate(bm, faces=bm.faces[:])
bm.to_mesh(sol.data); bm.free()
mod = sol.modifiers.new('d', 'DECIMATE'); mod.ratio = 0.35
bpy.ops.object.modifier_apply(modifier='d')
log('decimado', len(sol.data.polygons))

SV = verts(sol)
nf = len(sol.data.polygons)
F = np.empty(nf * 3, dtype=np.int64); sol.data.polygons.foreach_get('vertices', F); F = F.reshape(-1, 3)
FC = SV[F].mean(axis=1)   # centro de cada cara

# ---------- ejes del brazo (soldado y cuerpo) ----------
def eje(P, vueltas=0):
    d0 = None
    Q = P
    for _ in range(vueltas + 1):
        m = Q.mean(0)
        w, v = np.linalg.eigh(np.cov((Q - m).T))
        d = v[:, -1]
        if d[2] > 0: d = -d
        if vueltas:
            rel = P - m
            Q = P[np.linalg.norm(rel - np.outer(rel @ d, d), axis=1) < 0.075]
    t = (P - m) @ d
    return m, d, t.max()
HB = 1.79 - 0.029
LA = 0.44 * HB
ab = BV[(BV[:, 0] > 0.3) & (BV[:, 2] > 0.85) & (BV[:, 2] < 1.40)]
mb, db, tb = eje(ab, 4)
Fb = mb + db * tb
ms, ds, ts = eje(brazo_sol)
Fs = ms + ds * ts
log('brazo cuerpo dir', db.round(3), 'punta', Fb.round(3), '| brazo soldado dir', ds.round(3), 'punta', Fs.round(3))
E_Q, W_Q = -LA * (1 - 0.423), -LA * (1 - 0.755)   # metros desde la punta de los dedos

# ---------- cortes ----------
def extraer(mask, nombre):
    idx = np.where(mask)[0]
    usados, inv = np.unique(F[idx].ravel(), return_inverse=True)
    mesh = bpy.data.meshes.new(nombre)
    mesh.vertices.add(len(usados))
    mesh.vertices.foreach_set('co', SV[usados].ravel())
    mesh.loops.add(len(idx) * 3)
    mesh.loops.foreach_set('vertex_index', inv)
    mesh.polygons.add(len(idx))
    mesh.polygons.foreach_set('loop_start', np.arange(len(idx)) * 3)
    mesh.polygons.foreach_set('loop_total', np.full(len(idx), 3))
    mesh.update(); mesh.validate()
    o = bpy.data.objects.new(nombre, mesh)
    sc.collection.objects.link(o)
    return o

def recortar(o, planos, regla):
    """Corta por planos (queda un borde limpio) y se queda con las caras que cumplan la regla."""
    bm = bmesh.new(); bm.from_mesh(o.data)
    for co, no in planos:
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-7,
                               plane_co=tuple(co), plane_no=tuple(no))
    bm.faces.ensure_lookup_table()
    cen = np.array([f.calc_center_median()[:] for f in bm.faces])
    malas = [f for f, ok in zip(bm.faces, regla(cen)) if not ok]
    bmesh.ops.delete(bm, geom=malas, context='FACES')
    sueltos = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=sueltos, context='VERTS')
    bm.to_mesh(o.data); bm.free(); o.data.update()
    return o

x, y, z = FC[:, 0], FC[:, 1], FC[:, 2]
lim = lambda zz: 0.215 + np.maximum(0, zz - 1.33) * 1.3
q_f = (FC - Fs) @ ds
dist_f = np.linalg.norm((FC - Fs) - np.outer(q_f, ds), axis=1)
gruesas = {
    'pecho': (z > 1.03) & (z < 1.54) & (np.abs(x) < lim(z) + 0.05),
    'antebrazo': (q_f > E_Q - 0.03) & (q_f < W_Q + 0.03) & (dist_f < 0.13) & (x > 0.12),
    'bota': (z < 0.44) & (x > 0.0),
}
oblicuo = np.array([1.0, 0, -1.3]); oblicuo /= np.linalg.norm(oblicuo)
oblicuo2 = np.array([-1.0, 0, -1.3]); oblicuo2 /= np.linalg.norm(oblicuo2)
def regla_pecho(c):
    return (c[:, 2] > 1.05) & (c[:, 2] < 1.52) & (np.abs(c[:, 0]) < lim(c[:, 2]))
def regla_brazo(c):
    q = (c - Fs) @ ds
    dd = np.linalg.norm((c - Fs) - np.outer(q, ds), axis=1)
    return (q > E_Q) & (q < W_Q) & (dd < 0.11) & (c[:, 0] > 0.15)
def regla_bota(c): return (c[:, 2] < 0.42) & (c[:, 0] > 0.02)

# ---------- deformacion radial ----------
def empujar(P, B, O, d, u, v, tmin, tmax, hol=0.008, NA=48, NZ=24, rmax=0.3, tope=0.06, cero_arriba=None):
    def coords(X):
        rel = X - O
        t = rel @ d; xx = rel @ u; yy = rel @ v
        return t, (np.arctan2(yy, xx) / (2 * math.pi)) % 1.0 * NA, (t - tmin) / (tmax - tmin) * (NZ - 1), np.hypot(xx, yy), xx, yy
    t, a, h, r, _, _ = coords(B)
    ok = (t >= tmin) & (t <= tmax) & (r < rmax)
    torso = np.zeros((NZ, NA))
    np.maximum.at(torso, (np.rint(h[ok]).astype(int), np.floor(a[ok]).astype(int) % NA), r[ok])
    t, a, h, r, xx, yy = coords(P)
    coraza = np.full((NZ, NA), 9.0)
    hh = np.clip(np.rint(h).astype(int), 0, NZ - 1)
    np.minimum.at(coraza, (hh, np.floor(a).astype(int) % NA), r)
    falta = np.where((torso > 0) & (coraza < 9), np.maximum(0, torso + hol - coraza), 0)
    if cero_arriba is not None: falta[int(NZ * cero_arriba):] = 0
    falta = np.minimum(falta, tope)
    esp = (NA // 2 - np.arange(NA)) % NA
    for modo in ('max', 'max') + ('mean',) * 8:
        pila = []
        for di in (-1, 0, 1):
            f = falta[np.clip(np.arange(NZ) + di, 0, NZ - 1)]
            pila += [np.roll(f, dj, axis=1) for dj in (-1, 0, 1)]
        falta = np.max(pila, axis=0) if modo == 'max' else np.mean(pila, axis=0)
    aa = a - 0.5
    j = np.floor(aa).astype(int); w = aa - j
    hc = np.clip(h, 0, NZ - 1.001); i = np.floor(hc).astype(int); uu = hc - i
    dd = sum(falta[i + di, (j + dj) % NA] * (uu if di else 1 - uu) * (w if dj else 1 - w) for di in (0, 1) for dj in (0, 1))
    rr = np.where(r > 1e-4, r, 1)
    return (np.outer(xx / rr * dd, u) + np.outer(yy / rr * dd, v)), float(falta.max())

def rot_a_b(a, b):
    a = a / np.linalg.norm(a); b = b / np.linalg.norm(b)
    v = np.cross(a, b); c = float(a @ b)
    if np.linalg.norm(v) < 1e-8: return np.eye(3)
    vx = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + vx + vx @ vx / (1 + c)

def poner(o, P):
    o.data.vertices.foreach_set('co', P.ravel()); o.data.update()

piezas = {}
# --- pecho ---
o = extraer(gruesas['pecho'], 'pecho')
recortar(o, [((0, 0, 1.05), (0, 0, 1)), ((0, 0, 1.52), (0, 0, 1)), ((0.215, 0, 0), (1, 0, 0)), ((-0.215, 0, 0), (1, 0, 0)),
             ((0.215, 0, 1.33), oblicuo), ((-0.215, 0, 1.33), oblicuo2)], regla_pecho)
P = verts(o)
ok = (np.abs(BV[:, 0]) < 0.16)
d, mx = empujar(P, BV[ok], np.array([0, -0.045, 0]), np.array([0, 0, 1.0]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0]),
                P[:, 2].min(), P[:, 2].max(), cero_arriba=0.68)
poner(o, P + d); piezas['pecho'] = o
log('pecho', len(o.data.polygons), 'empuje max mm', round(mx * 1000))

# --- antebrazo: giro y escala del eje del soldado al del cuerpo ---
o = extraer(gruesas['antebrazo'], 'antebrazo')
recortar(o, [(Fs + ds * E_Q, ds), (Fs + ds * W_Q, ds)], regla_brazo)
P = verts(o)
R = rot_a_b(ds, db)
P = (P - Fs) @ R.T + Fb
u = np.cross(db, [0, 1, 0]); u /= np.linalg.norm(u); v = np.cross(db, u)
d, mx = empujar(P, ab, Fb, db, u, v, E_Q, W_Q, rmax=0.2, tope=0.04)
poner(o, P + d); piezas['antebrazo'] = o
log('antebrazo', len(o.data.polygons), 'empuje max mm', round(mx * 1000))

# --- bota ---
o = extraer(gruesas['bota'], 'bota')
recortar(o, [((0, 0, 0.42), (0, 0, 1)), ((0.02, 0, 0), (1, 0, 0))], regla_bota)
P = verts(o)
pie_b = BV[(BV[:, 0] > 0.01) & (BV[:, 2] > 0.2) & (BV[:, 2] < 0.4)]
pie_s = P[(P[:, 2] > 0.2) & (P[:, 2] < 0.4)]
desp = pie_b.mean(0) - pie_s.mean(0); desp[2] = 0
P = P + desp
pierna = BV[(BV[:, 0] > 0.01) & (BV[:, 2] < 0.42)]
O0 = np.array([pie_b.mean(0)[0], pie_b.mean(0)[1], 0.0])
d, mx = empujar(P, pierna, O0, np.array([0, 0, 1.0]), np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), 0.029, 0.42, rmax=0.25, tope=0.04, hol=0.006)
poner(o, P + d); piezas['bota'] = o
log('bota', len(o.data.polygons), 'empuje max mm', round(mx * 1000))

bpy.data.objects.remove(sol)

# ---------- reducir y hornear el relieve ----------
sc.render.engine = 'CYCLES'
sc.cycles.device = 'CPU'; sc.cycles.samples = 1
objetivo = {'pecho': 14000, 'antebrazo': 5000, 'bota': 8000}
bajas = {}
for n, alto in piezas.items():
    bpy.ops.object.select_all(action='DESELECT')
    bajo = alto.copy(); bajo.data = alto.data.copy(); bajo.name = n + '_bajo'
    sc.collection.objects.link(bajo)
    for p in bajo.data.polygons: p.use_smooth = True
    m = bajo.modifiers.new('d', 'DECIMATE'); m.ratio = min(1.0, objetivo[n] / len(alto.data.polygons))
    sc.view_layers[0].objects.active = bajo; bajo.select_set(True)
    bpy.ops.object.modifier_apply(modifier='d')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.015)
    bpy.ops.object.mode_set(mode='OBJECT')
    img = bpy.data.images.new(n + '_normal', 2048, 2048)
    img.colorspace_settings.name = 'Non-Color'
    mat = bpy.data.materials.new(n); mat.use_nodes = True
    nt = mat.node_tree
    tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = img
    nt.nodes.active = tex
    bajo.data.materials.append(mat)
    alto.select_set(True); bajo.select_set(True)
    sc.view_layers[0].objects.active = bajo
    bk = sc.render.bake
    bk.use_selected_to_active = True; bk.cage_extrusion = 0.012; bk.max_ray_distance = 0.04; bk.margin = 8
    bpy.ops.object.bake(type='NORMAL')
    nm = nt.nodes.new('ShaderNodeNormalMap')
    bsdf = next(nd for nd in nt.nodes if nd.type == 'BSDF_PRINCIPLED')
    nt.links.new(tex.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], bsdf.inputs['Normal'])
    bsdf.inputs['Base Color'].default_value = (0.62, 0.64, 0.66, 1)
    bsdf.inputs['Roughness'].default_value = 0.55; bsdf.inputs['Metallic'].default_value = 0.35
    img.pack()
    bajas[n] = bajo
    log('horneado', n, len(bajo.data.polygons), 'caras')

# ---------- exportar y renderizar ----------
for n, bajo in bajas.items():
    bpy.ops.object.select_all(action='DESELECT'); bajo.select_set(True)
    bpy.ops.export_scene.gltf(filepath=f'{OUT}/soldado_{n}.glb', use_selection=True)
for n in piezas: piezas[n].hide_render = True; piezas[n].hide_viewport = True

sk = bpy.data.materials.new('piel'); sk.use_nodes = True
next(nd for nd in sk.node_tree.nodes if nd.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (0.55, 0.32, 0.22, 1)
body.data.materials.clear(); body.data.materials.append(sk)
w = bpy.data.worlds.new('w'); w.use_nodes = True; sc.world = w
w.node_tree.nodes['Background'].inputs[0].default_value = (0.04, 0.04, 0.05, 1)
for loc, e in (((2, -3, 3), 3.0), ((-3, -2, 1), 1.0)):
    l = bpy.data.objects.new('l', bpy.data.lights.new('l', 'SUN')); l.data.energy = e
    l.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); sc.collection.objects.link(l)
cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.7
sc.cycles.samples = 24; sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 1200, 900
centro = Vector((0.15, 0, 0.95))
for nombre, dv in (('frente', (0, -1, 0)), ('tres', (0.8, -1, 0.15)), ('lado', (1, 0, 0))):
    dv = Vector(dv).normalized()
    cam.location = centro + dv * 6
    cam.rotation_euler = (-dv).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = f'{OUT}/prueba_{nombre}.png'
    bpy.ops.render.render(write_still=True)
log('listo')
