# Blender (headless): build the first cave test level mesh and its props.
# Chambers (ellipsoids) + tunnels (round tubes) are unioned with a voxel remesh,
# roughened with noise, floors flattened, normals flipped to face inward, and
# coloured per face. Also writes props (rock, stalagmite, glowstone) and a layout
# JSON in Unreal coordinates (cm, Y flipped) for the level build script.
# Usage: blender -b --python make_cave.py -- <outdir>
import bpy, bmesh, sys, os, math, json, random
from mathutils import Vector, Matrix, noise
from mathutils.bvhtree import BVHTree

args = sys.argv[sys.argv.index('--') + 1:]
outdir = args[0]
os.makedirs(outdir, exist_ok=True)
random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ---------------------------------------------------------------- layout (metres, Blender axes)
CHAMBERS = {
    #          centre        rx    ry   height
    'hub':    ((0, 0),      10.0, 9.0, 6.0),
    'east':   ((36, 6),      8.0, 7.0, 5.0),
    'south':  ((4, -36),     9.0, 8.0, 5.5),
    'west':   ((-36, -4),    8.0, 8.0, 5.0),
    'lair':   ((22, 38),    12.0, 10.0, 8.0),
    'pocket': ((31, -24),    5.0, 5.0, 4.0),
}
TUNNELS = [
    # radius, points
    (2.6, [(6, 1), (18, -2), (30, 5)]),                          # hub - east
    (2.4, [(2, -7), (-4, -18), (2, -29)]),                       # hub - south
    (2.5, [(-8, -1), (-20, 4), (-30, -2)]),                      # hub - west
    (2.8, [(36, 10), (33, 24), (26, 31)]),                       # east - lair
    (2.3, [(12, 41), (-6, 33), (-22, 22), (-34, 3)]),            # lair - west (long loop)
    (2.2, [(10, -36), (22, -32), (31, -24), (36, -12), (37, 0)]),# south - pocket - east
    (1.95, [(3, 8), (8, 20), (15, 31)]),                         # hub - lair crawl (tight shortcut)
]
CENTER_Z_FACTOR = 0.45   # tube centre height as a fraction of radius (floor is cut flat at z = 0)

def link(ob):
    scene.collection.objects.link(ob)
    return ob

def ellipsoid(name, c, rx, ry, h):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1)
    ob = bpy.context.active_object; ob.name = name
    rz = h / 1.35
    ob.scale = (rx, ry, rz)
    ob.location = (c[0], c[1], rz * 0.35)
    return ob

def tube(name, r, pts):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '3D'
    cu.bevel_depth = r; cu.bevel_resolution = 6; cu.use_fill_caps = True
    sp = cu.splines.new('BEZIER'); sp.bezier_points.add(len(pts) - 1)
    for bp, p in zip(sp.bezier_points, pts):
        bp.co = (p[0], p[1], r * CENTER_Z_FACTOR)
        bp.handle_left_type = bp.handle_right_type = 'AUTO'
    sp.resolution_u = 16
    ob = link(bpy.data.objects.new(name, cu))
    return ob

parts = [ellipsoid('ch_' + k, *v) for k, v in CHAMBERS.items()]
parts += [tube('tu_%d' % i, r, p) for i, (r, p) in enumerate(TUNNELS)]
# extend tunnel ends into the chambers with spheres so the joins are open
for r, pts in TUNNELS:
    for p in (pts[0], pts[-1]):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=r, location=(p[0], p[1], r * CENTER_Z_FACTOR))
        parts.append(bpy.context.active_object)

for ob in parts:
    for o in scene.objects: o.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    if ob.type == 'CURVE':
        bpy.ops.object.convert(target='MESH')
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

for o in scene.objects: o.select_set(o.type == 'MESH')
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
cave = bpy.context.active_object; cave.name = 'SM_Cave'
cave.data.remesh_voxel_size = 0.3
bpy.ops.object.voxel_remesh()
print("remeshed", len(cave.data.polygons))

# ---------------------------------------------------------------- rock surface
me = cave.data
me.calc_normals_split() if hasattr(me, 'calc_normals_split') else None
for v in me.vertices:
    p = v.co
    big = noise.fractal(p * 0.28, 0.5, 2.0, 4)                 # lumps (~3.5 m)
    ridge = noise.ridged_multi_fractal(p * 0.9, 0.7, 2.0, 3, 1.0, 2.0) * 0.25
    d = big * 0.75 + ridge
    v.co = p + v.normal * d
for v in me.vertices:   # flatten the floor, keep it a little uneven
    if v.co.z < 0.0:
        v.co.z = max(0.0, noise.fractal(v.co * 0.6, 0.5, 2.0, 2) * 0.08)

# smooth once, then decimate to a VR-friendly count and facet it
m = cave.modifiers.new('sm', 'SMOOTH'); m.iterations = 2; m.factor = 0.4
bpy.ops.object.modifier_apply(modifier='sm')
d = cave.modifiers.new('dec', 'DECIMATE'); d.ratio = min(1.0, 70000 / max(1, len(me.polygons))); d.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier='dec')
bm = bmesh.new(); bm.from_mesh(me)
bmesh.ops.triangulate(bm, faces=bm.faces[:])
bmesh.ops.reverse_faces(bm, faces=bm.faces[:])  # face inward: we're inside the rock
bm.to_mesh(me); bm.free()
me.update()
print("cave tris", len(me.polygons))

# ---------------------------------------------------------------- colours (per face, flat)
def srgb_to_lin(c):
    return tuple(((x + 0.055) / 1.055) ** 2.4 if x > 0.04045 else x / 12.92 for x in c)

FLOOR = (0.20, 0.17, 0.14); WALL = (0.30, 0.27, 0.24); CEIL = (0.16, 0.15, 0.15); MOSS = (0.13, 0.20, 0.15); VEIN = (0.16, 0.22, 0.30)
ca = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
for poly in me.polygons:
    c = poly.center; nz = poly.normal.z
    base = FLOOR if nz > 0.6 else (CEIL if nz < -0.5 else WALL)
    n = noise.noise(c * 0.35)
    col = [b * (0.8 + 0.35 * n) for b in base]
    if nz > 0.6 and noise.noise(c * 0.15 + Vector((5, 5, 5))) > 0.35:
        col = [a * 0.5 + b * 0.5 for a, b in zip(col, MOSS)]
    if -0.5 <= nz <= 0.6 and abs(noise.noise(c * 0.5 + Vector((9, 1, 3)))) < 0.04:
        col = list(VEIN)
    col = [min(1.0, max(0.0, x * random.uniform(0.92, 1.08))) for x in col]
    lin = srgb_to_lin(col) + (1.0,)
    for li in poly.loop_indices:
        ca.data[li].color = lin

mat = bpy.data.materials.new('M_AB_Master'); me.materials.append(mat)

# ---------------------------------------------------------------- placements (checked against the mesh)
bvh = BVHTree.FromObject(cave, bpy.context.evaluated_depsgraph_get())

def floor_at(x, y, top=3.0):
    """Floor point under (x, y) inside the cave, or None."""
    hit = bvh.ray_cast(Vector((x, y, top)), Vector((0, 0, -1)), 10)
    if hit[0] is None or hit[0].z > 0.6:
        return None
    up = bvh.ray_cast(Vector((x, y, top)), Vector((0, 0, 1)), 20)  # must have a ceiling (inside)
    if up[0] is None:
        return None
    return hit[0]

def clearance(p, h=1.2):
    """Smallest horizontal distance to a wall at height h above floor point p."""
    best = 99
    for k in range(12):
        a = 2 * math.pi * k / 12
        hit = bvh.ray_cast(p + Vector((0, 0, h)), Vector((math.cos(a), math.sin(a), 0)), 30)
        if hit[0] is not None:
            best = min(best, (hit[0] - (p + Vector((0, 0, h)))).length)
    return best

def find_spot(cx, cy, spread, min_clear, tries=200):
    for i in range(tries):
        x = cx + random.uniform(-spread, spread) * (i / tries + 0.2)
        y = cy + random.uniform(-spread, spread) * (i / tries + 0.2)
        p = floor_at(x, y)
        if p is not None and clearance(p) >= min_clear:
            return p
    p = floor_at(cx, cy)
    return p if p is not None else Vector((cx, cy, 0))

def to_ue(p, z_off=0.0):
    return [round(p.x * 100, 1), round(-p.y * 100, 1), round((p.z + z_off) * 100, 1)]

layout = {}
hub = CHAMBERS['hub'][0]
layout['player_start'] = to_ue(find_spot(hub[0] - 4, hub[1] - 2, 1.5, 2.5), 0.9)  # Player Starts sit ~90 cm up
layout['exit'] = to_ue(find_spot(hub[0] + 1, hub[1] + 3, 1.5, 2.0))
# glowstones: one per outer chamber, near the back wall so the player has to go in
ore = []
for k in ('east', 'south', 'west', 'lair', 'pocket'):
    (cx, cy), rx, ry, h = CHAMBERS[k]
    dirx, diry = cx - hub[0], cy - hub[1]
    L = math.hypot(dirx, diry)
    tx, ty = cx + dirx / L * rx * 0.45, cy + diry / L * ry * 0.45
    ore.append(to_ue(find_spot(tx, ty, 2.0, 1.2)))
layout['ore'] = ore
(lx, ly), _, _, _ = CHAMBERS['lair']
layout['monster'] = to_ue(find_spot(lx + 3, ly + 2, 3.0, 2.5), 1.2)
# rocks / stalagmites in chambers, away from the middle of tunnel mouths
props = []
for k, ((cx, cy), rx, ry, h) in CHAMBERS.items():
    count = {'hub': 5, 'lair': 9, 'pocket': 2}.get(k, 5)
    for i in range(count):
        a = random.uniform(0, 2 * math.pi); r = random.uniform(0.35, 0.8)
        p = floor_at(cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r)
        if p is None or clearance(p) < 1.5:
            continue
        kind = 'rock' if random.random() < 0.6 else 'stalagmite'
        s = random.uniform(0.6, 1.6) if kind == 'rock' else random.uniform(0.7, 1.8)
        props.append({'kind': kind, 'loc': to_ue(p, -0.15 * s), 'yaw': random.uniform(0, 360), 'scale': round(s, 2)})
layout['props'] = props
# dim fill lights so the space reads in VR without washing out the head lamp
layout['fill_lights'] = [to_ue(Vector((c[0], c[1], h * 0.8))) + [k] for k, (c, rx, ry, h) in CHAMBERS.items()]
layout['nav_bounds'] = {'center': [0, 0, 300], 'extent': [6000, 6000, 800]}
with open(os.path.join(outdir, 'cave_layout.json'), 'w') as f:
    json.dump(layout, f, indent=1)
print("LAYOUT", json.dumps({k: v for k, v in layout.items() if k != 'props'}))
print("props", len(props))

# ---------------------------------------------------------------- props
def export(ob, name):
    for o in scene.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(outdir, name + '.fbx'), use_selection=True, object_types={'MESH'},
                             mesh_smooth_type='FACE', colors_type='SRGB', apply_scale_options='FBX_SCALE_ALL',
                             add_leaf_bones=False, bake_anim=False)

def paint(ob, fn):
    m = ob.data
    c = m.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for poly in m.polygons:
        col = srgb_to_lin(fn(poly)) + (1.0,)
        for li in poly.loop_indices:
            c.data[li].color = col
    m.materials.append(mat)

export(cave, 'SM_Cave')

# Rock: lumpy icosphere, ~1 m across, sitting on its base.
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=0.5)
rock = bpy.context.active_object; rock.name = 'SM_Rock'
for v in rock.data.vertices:
    v.co += v.co.normalized() * noise.fractal(v.co * 2.2 + Vector((3, 1, 2)), 0.5, 2.0, 3) * 0.18
    v.co.z *= 0.75
paint(rock, lambda p: tuple(x * (0.85 + 0.3 * noise.noise(p.center * 4)) for x in WALL))
export(rock, 'SM_Rock')

# Stalagmite: tapered, bent cone ~1.4 m tall.
bpy.ops.mesh.primitive_cone_add(vertices=9, radius1=0.35, radius2=0.03, depth=1.4, location=(0, 0, 0.7))
st = bpy.context.active_object; st.name = 'SM_Stalagmite'
bpy.ops.object.transform_apply(location=True)
bm = bmesh.new(); bm.from_mesh(st.data)
bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 0.5], cuts=4)
bm.to_mesh(st.data); bm.free()
for v in st.data.vertices:
    v.co.x += 0.08 * math.sin(v.co.z * 2.5) + noise.noise(v.co * 5) * 0.03
    v.co.y += noise.noise(v.co * 5 + Vector((7, 7, 7))) * 0.03
paint(st, lambda p: tuple(x * (0.9 + 0.25 * p.center.z) for x in WALL))
export(st, 'SM_Stalagmite')

# Glowstone: cluster of hexagonal crystals (white vertex colour; the game tints and lights it).
crystals = []
for i, (tilt, yaw, length, rad) in enumerate([(0, 0, 0.55, 0.07), (25, 30, 0.42, 0.055), (30, 150, 0.38, 0.05),
                                               (28, 260, 0.45, 0.06), (45, 90, 0.28, 0.04), (40, 210, 0.3, 0.04)]):
    bpy.ops.mesh.primitive_cone_add(vertices=6, radius1=rad, radius2=rad * 0.85, depth=length, location=(0, 0, length / 2))
    c = bpy.context.active_object
    bpy.ops.object.transform_apply(location=True)
    bm = bmesh.new(); bm.from_mesh(c.data)
    top = [v for v in bm.verts if v.co.z > length * 0.99]
    bmesh.ops.pointmerge(bm, verts=top, merge_co=Vector((0, 0, length + rad * 1.6)))
    bm.to_mesh(c.data); bm.free()
    c.rotation_euler = (math.radians(tilt), 0, math.radians(yaw))
    bpy.ops.object.transform_apply(rotation=True)
    crystals.append(c)
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=0.16, location=(0, 0, 0.02))
basecl = bpy.context.active_object; basecl.scale.z = 0.45
bpy.ops.object.transform_apply(scale=True)
for o in scene.objects: o.select_set(o in crystals or o == basecl)
bpy.context.view_layer.objects.active = crystals[0]
bpy.ops.object.join()
gs = bpy.context.active_object; gs.name = 'SM_Glowstone'
paint(gs, lambda p: (1.0, 1.0, 1.0) if p.center.z > 0.06 else (0.25, 0.22, 0.2))
export(gs, 'SM_Glowstone')

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(outdir, 'Cave.blend'))
print("DONE")
