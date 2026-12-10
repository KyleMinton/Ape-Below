# Blender (headless): split the unrigged gibbon avatar into parts the VR pawn can place
# from head + hand tracking: torso (origin at neck), head, two hands (origin at palm,
# fingers +X), and a stretchy arm segment (100 cm along +X).
# Usage: blender -b --python split_avatar.py -- <SM_GibbonAvatar.blend> <outdir>
import bpy, bmesh, sys, os, math
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index('--') + 1:]
src, outdir = args[0], args[1]
os.makedirs(outdir, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
base = [o for o in bpy.data.objects if o.type == 'MESH'][0]
bpy.context.view_layer.objects.active = base
for o in bpy.context.scene.objects: o.select_set(o == base)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

NECK_Z = 0.56      # head / torso split height (m)
SHOULDER_X = 0.27  # torso / arm split
WRIST_X = 0.68     # arm / hand split

# Which way does it face? The cream chest patch is on the front.
col = base.data.color_attributes['Col']
acc = Vector((0, 0, 0)); n = 0
for poly in base.data.polygons:
    for li in poly.loop_indices:
        v = base.data.vertices[base.data.loops[li].vertex_index].co
        c = col.data[li].color
        if 0.15 < v.z < 0.5 and abs(v.x) < 0.2 and (c[0] + c[1] + c[2]) / 3 > 0.45:
            acc += v; n += 1
fy = 1.0 if n and acc.y / n > 0 else -1.0
print("FRONT +Y" if fy > 0 else "FRONT -Y", "bright samples", n)

def part(name, keep):
    """Copy the base mesh, bisect with planes, keep the side 'keep' says, fill the cuts."""
    ob = base.copy(); ob.data = base.data.copy(); ob.name = name
    bpy.context.scene.collection.objects.link(ob)
    bm = bmesh.new(); bm.from_mesh(ob.data)
    for co, no in keep:
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-5, plane_co=co, plane_no=no, clear_outer=True)
    bnd = [e for e in bm.edges if e.is_boundary]
    if bnd:
        bmesh.ops.holes_fill(bm, edges=bnd, sides=0)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
    bm.to_mesh(ob.data); bm.free()
    # filled caps have no colour data of their own; darken any loop left white
    return ob

# clear_outer removes the side the normal points to, so normals point at what we cut away.
torso = part('SM_GibbonTorso', [((0, 0, NECK_Z), (0, 0, 1)), ((SHOULDER_X, 0, 0), (1, 0, 0)), ((-SHOULDER_X, 0, 0), (-1, 0, 0))])
head = part('SM_GibbonHead', [((0, 0, NECK_Z), (0, 0, -1)), ((SHOULDER_X, 0, 0), (1, 0, 0)), ((-SHOULDER_X, 0, 0), (-1, 0, 0))])
hand_px = part('hand_px', [((WRIST_X, 0, 0), (-1, 0, 0))])
hand_nx = part('hand_nx', [((-WRIST_X, 0, 0), (1, 0, 0))])

def bake(ob, origin, rot):
    """Move 'origin' to (0,0,0), then rotate the mesh data."""
    ob.data.transform(Matrix.Translation(-origin))
    ob.data.transform(rot.to_4x4())
    ob.data.update()

def centroid(ob):
    vs = [v.co for v in ob.data.vertices]
    return sum(vs, Vector()) / len(vs)

face_to_x = Matrix.Rotation(math.radians(90 if fy < 0 else -90), 3, 'Z')  # front -> +X
neck = Vector((0, centroid(torso).y, NECK_Z))
bake(torso, neck, face_to_x)
hc = centroid(head)
bake(head, hc, face_to_x)

# The character's right hand is on -X when it faces -Y.
right_src, left_src = (hand_nx, hand_px) if fy < 0 else (hand_px, hand_nx)
for src_ob, side, nm in ((right_src, 'R', 'SM_GibbonHand_R'), (left_src, 'L', 'SM_GibbonHand_L')):
    c = centroid(src_ob)
    sx = 1 if c.x > 0 else -1
    rot = Matrix.Identity(3)
    if sx < 0:
        rot = Matrix.Rotation(math.pi, 3, 'Z')          # fingers -> +X
    # Palm normal = the thinnest direction of the hand across the finger axis (2x2 PCA in YZ),
    # signed to face front/down, where an open T-pose hand's palm points.
    vs = [v.co - c for v in src_ob.data.vertices]
    syy = sum(v.y * v.y for v in vs); szz = sum(v.z * v.z for v in vs); syz = sum(v.y * v.z for v in vs)
    ang = 0.5 * math.atan2(2 * syz, syy - szz)           # major axis angle in YZ
    palm = Vector((0, -math.sin(ang), math.cos(ang)))    # minor axis
    if palm.dot(Vector((0, fy, -1))) < 0:
        palm = -palm
    palm = rot @ palm
    # Right palm -> UE -Y (= Blender +Y), left palm -> Blender -Y: rotate about X.
    target = Vector((0, 1, 0)) if side == 'R' else Vector((0, -1, 0))
    a = math.atan2(palm.y * target.z - palm.z * target.y, palm.y * target.y + palm.z * target.z)
    rot = Matrix.Rotation(a, 3, 'X') @ rot
    print("HAND", side, "palm", tuple(round(x, 2) for x in palm), "rot", round(math.degrees(a)))
    pivot = Vector((c.x - sx * 0.02, c.y, c.z))  # a little toward the wrist = palm centre
    bake(src_ob, pivot, rot)
    src_ob.name = nm

# Arm colour: average of the arm band between shoulder and wrist.
acc = [0, 0, 0]; n = 0
for poly in base.data.polygons:
    for li in poly.loop_indices:
        v = base.data.vertices[base.data.loops[li].vertex_index].co
        if SHOULDER_X + 0.1 < abs(v.x) < WRIST_X - 0.1:
            c = col.data[li].color; acc = [acc[i] + c[i] for i in range(3)]; n += 1
arm_col = [a / max(n, 1) for a in acc] + [1.0]
print("arm colour", arm_col)

# Tapered 10-sided arm along +X, 1 m long.
bm = bmesh.new()
sides, rings = 10, 6
for r in range(rings):
    t = r / (rings - 1)
    rad = 0.058 * (1 - t) + 0.042 * t + 0.008 * math.sin(t * math.pi)  # slight elbow bulge
    for s in range(sides):
        a = 2 * math.pi * s / sides
        bm.verts.new((t, math.cos(a) * rad, math.sin(a) * rad))
bm.verts.ensure_lookup_table()
for r in range(rings - 1):
    for s in range(sides):
        a = r * sides + s; b = r * sides + (s + 1) % sides
        bm.faces.new((bm.verts[a], bm.verts[b], bm.verts[b + sides], bm.verts[a + sides]))
bm.faces.new([bm.verts[s] for s in reversed(range(sides))])
bm.faces.new([bm.verts[(rings - 1) * sides + s] for s in range(sides)])
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
me = bpy.data.meshes.new('SM_GibbonArm'); bm.to_mesh(me); bm.free()
arm = bpy.data.objects.new('SM_GibbonArm', me); bpy.context.scene.collection.objects.link(arm)
ca = me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
for d in ca.data: d.color = arm_col
if base.data.materials:
    me.materials.append(base.data.materials[0])

for ob in (torso, head, right_src, left_src, arm):
    for o in bpy.context.scene.objects: o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    ob.location = (0, 0, 0)
    vs = [v.co for v in ob.data.vertices]
    print("PART", ob.name, len(ob.data.polygons), "tris",
          "x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f" % (min(v.x for v in vs), max(v.x for v in vs), min(v.y for v in vs), max(v.y for v in vs), min(v.z for v in vs), max(v.z for v in vs)))
    bpy.ops.export_scene.fbx(filepath=os.path.join(outdir, ob.name + '.fbx'), use_selection=True, object_types={'MESH'},
                             mesh_smooth_type='FACE', colors_type='SRGB', apply_scale_options='FBX_SCALE_ALL',
                             add_leaf_bones=False, bake_anim=False)
base.hide_render = True
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(outdir, 'GibbonAvatar_split.blend'))
