import math
import os
import sys
import bpy
import bmesh
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

BASE_DIR = os.path.dirname(SCRIPT_DIR)
EXPORT_DIR = os.path.join(BASE_DIR, "exports")
RENDER_DIR = os.path.join(BASE_DIR, "renders")
os.makedirs(EXPORT_DIR, exist_ok=True)
os.makedirs(RENDER_DIR, exist_ok=True)

BLEND_PATH = os.path.join(BASE_DIR, "willow_city_groceries.blend")
GLB_PATH = os.path.join(EXPORT_DIR, "willow_city_groceries.glb")
FBX_PATH = os.path.join(EXPORT_DIR, "willow_city_groceries.fbx")

from city_utils import (
    clear_scene,
    get_or_create_collection,
    make_material,
    create_box,
    create_cylinder,
    create_sphere,
    create_prism_roof,
)


def make_root(name, loc, col, rot_z=0.0):
    root = bpy.data.objects.new(name, None)
    root.empty_display_type = "PLAIN_AXES"
    root.empty_display_size = 0.08
    root.location = loc
    root.rotation_euler = (0, 0, rot_z)
    col.objects.link(root)
    return root


def parent_to(obj, root):
    obj.parent = root
    return obj


def make_lathe_mesh(name, profile_rz, segments=20, loc=(0, 0, 0), mat=None, col=None):
    """Create a revolved mesh from a list of (radius, z) points."""
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    rings = []
    for r, z in profile_rz:
        if r <= 0.0005:
            v = bm.verts.new((0.0, 0.0, z))
            rings.append([v])
        else:
            ring = []
            for s in range(segments):
                ang = 2.0 * math.pi * s / segments
                ring.append(bm.verts.new((r * math.cos(ang), r * math.sin(ang), z)))
            rings.append(ring)

    for i in range(len(rings) - 1):
        r0, r1 = rings[i], rings[i + 1]
        if len(r0) == 1 and len(r1) > 1:
            for s in range(segments):
                bm.faces.new((r0[0], r1[(s + 1) % segments], r1[s]))
        elif len(r0) > 1 and len(r1) == 1:
            for s in range(segments):
                bm.faces.new((r0[s], r0[(s + 1) % segments], r1[0]))
        elif len(r0) > 1 and len(r1) > 1:
            for s in range(segments):
                ns = (s + 1) % segments
                bm.faces.new((r0[s], r0[ns], r1[ns], r1[s]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    if mat:
        obj.data.materials.append(mat)
    col.objects.link(obj)
    return obj


# ==============================================================================
# 1. Chips & Snacks
# ==============================================================================
def build_chips_bag(name, loc, color_rgb, col, rot_z=0.0):
    root = make_root(name, loc, col, rot_z)
    bag_mat = make_material(f"Mat_{name}", color_rgb, roughness=0.35, metallic=0.15)
    foil_mat = make_material("Mat_FoilSilver", (0.85, 0.86, 0.88), roughness=0.25, metallic=0.8)
    label_mat = make_material(f"Mat_{name}_Lbl", (0.96, 0.94, 0.85), roughness=0.4)

    # Puffed pillow bag using UV sphere scaled + pinched top/bottom seams
    mesh = bpy.data.meshes.new(name + "_BodyMesh")
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=12, radius=1.0)
    for v in bm.verts:
        # Flatten front/back (Y), keep width (X), tall (Z), pinch at top/bottom
        z_norm = v.co.z  # -1..1
        pinch = max(0.15, 1.0 - (z_norm ** 4) * 0.85)
        v.co.x *= 0.095
        v.co.y *= 0.042 * pinch
        v.co.z = (v.co.z + 1.0) * 0.13 + 0.01
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    body = bpy.data.objects.new(f"{name}_Body", mesh)
    body.data.materials.append(bag_mat)
    col.objects.link(body)
    parent_to(body, root)

    # Top & bottom crimped seals
    parent_to(create_box(f"{name}_SealTop", (0.185, 0.012, 0.018), (0, 0, 0.272), mat=foil_mat, col=col), root)
    parent_to(create_box(f"{name}_SealBot", (0.185, 0.012, 0.015), (0, 0, 0.008), mat=foil_mat, col=col), root)
    # Front label badge
    parent_to(create_box(f"{name}_Label", (0.12, 0.008, 0.08), (0, -0.041, 0.15), mat=label_mat, col=col), root)
    return root


def build_chips_tube(name, loc, color_rgb, col):
    root = make_root(name, loc, col)
    mat_tube = make_material(f"Mat_{name}", color_rgb, roughness=0.4)
    mat_lid = make_material("Mat_ClearLid", (0.9, 0.92, 0.94), roughness=0.1, alpha=0.4)
    mat_rim = make_material("Mat_TubeRim", (0.8, 0.82, 0.84), roughness=0.25, metallic=0.8)
    parent_to(create_cylinder(f"{name}_Tube", 0.042, 0.24, 20, (0, 0, 0.12), mat=mat_tube, col=col), root)
    parent_to(create_cylinder(f"{name}_Bot", 0.043, 0.012, 20, (0, 0, 0.006), mat=mat_rim, col=col), root)
    parent_to(create_cylinder(f"{name}_Lid", 0.044, 0.018, 20, (0, 0, 0.245), mat=mat_lid, col=col), root)
    return root


# ==============================================================================
# 2. Obst & Gemuese (Bananen, Aepfel, Birnen, Orangen)
# ==============================================================================
def build_banana(name, loc, col, rot_z=0.0):
    root = make_root(name, loc, col, rot_z)
    mat_ban = make_material("Mat_Banana", (0.94, 0.80, 0.14), roughness=0.48)
    mat_tip = make_material("Mat_BananaTip", (0.22, 0.15, 0.08), roughness=0.75)

    # Curved banana mesh along X-Z arc
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    segs = 14
    ring_pts = 8
    rings = []
    for i in range(segs + 1):
        t = i / segs  # 0..1
        ang = (t - 0.5) * 1.35
        cx = math.sin(ang) * 0.11
        cz = 0.045 - math.cos(ang) * 0.032 + 0.015
        # Radius tapers at ends
        r = 0.019 * math.sin(max(0.08, min(0.92, t)) * math.pi)
        if i == 0 or i == segs:
            r = 0.005
        ring = []
        for s in range(ring_pts):
            a = 2.0 * math.pi * s / ring_pts
            # Tangent approx: (cos(ang), 0, sin(ang)), normal: (-sin(ang), 0, cos(ang))
            nx = -math.sin(ang) * math.cos(a) * r
            ny = math.sin(a) * r
            nz = math.cos(ang) * math.cos(a) * r
            ring.append(bm.verts.new((cx + nx, ny, cz + nz)))
        rings.append(ring)

    for i in range(segs):
        for s in range(ring_pts):
            ns = (s + 1) % ring_pts
            bm.faces.new((rings[i][s], rings[i][ns], rings[i + 1][ns], rings[i + 1][s]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True

    obj = bpy.data.objects.new(f"{name}_Fruit", mesh)
    obj.data.materials.append(mat_ban)
    col.objects.link(obj)
    parent_to(obj, root)
    # Dark stem tip
    parent_to(create_cylinder(f"{name}_Stem", 0.006, 0.018, 8, (0.072, 0, 0.040), rot=(0, math.radians(35), 0), mat=mat_tip, col=col), root)
    return root


def build_banana_bunch(name, loc, col, rot_z=0.0):
    root = make_root(name, loc, col, rot_z)
    for i, off_y in enumerate((-0.028, 0.0, 0.028)):
        b = build_banana(f"{name}_B{i}", (0, off_y, 0.005 * abs(i - 1)), col, rot_z=(i - 1) * 0.12)
        b.parent = root
    return root


def build_apple(name, loc, color_rgb, col):
    root = make_root(name, loc, col)
    mat_app = make_material(f"Mat_{name}", color_rgb, roughness=0.28)
    mat_stem = make_material("Mat_FruitStem", (0.28, 0.18, 0.09), roughness=0.8)
    mat_leaf = make_material("Mat_FruitLeaf", (0.18, 0.48, 0.14), roughness=0.6)

    profile = [
        (0.001, 0.012),
        (0.022, 0.004),
        (0.038, 0.020),
        (0.042, 0.045),
        (0.038, 0.068),
        (0.020, 0.078),
        (0.001, 0.065),
    ]
    parent_to(make_lathe_mesh(f"{name}_Body", profile, 16, mat=mat_app, col=col), root)
    parent_to(create_cylinder(f"{name}_Stem", 0.003, 0.022, 6, (0, 0, 0.078), rot=(0.15, 0, 0), mat=mat_stem, col=col), root)
    parent_to(create_box(f"{name}_Leaf", (0.018, 0.010, 0.003), (0.010, 0, 0.086), rot=(0.2, -0.3, 0), mat=mat_leaf, col=col), root)
    return root


def build_pear(name, loc, col):
    root = make_root(name, loc, col)
    mat_pear = make_material("Mat_Pear", (0.58, 0.72, 0.20), roughness=0.38)
    mat_stem = make_material("Mat_FruitStem", (0.28, 0.18, 0.09), roughness=0.8)
    profile = [
        (0.001, 0.004),
        (0.024, 0.004),
        (0.040, 0.024),
        (0.038, 0.046),
        (0.025, 0.070),
        (0.019, 0.092),
        (0.012, 0.104),
        (0.001, 0.106),
    ]
    parent_to(make_lathe_mesh(f"{name}_Body", profile, 16, mat=mat_pear, col=col), root)
    parent_to(create_cylinder(f"{name}_Stem", 0.0025, 0.020, 6, (0, 0, 0.112), rot=(0.1, 0.1, 0), mat=mat_stem, col=col), root)
    return root


def build_orange(name, loc, col):
    root = make_root(name, loc, col)
    mat_org = make_material("Mat_Orange", (0.95, 0.44, 0.05), roughness=0.45)
    parent_to(create_sphere(f"{name}_Body", 0.040, 14, 10, (0, 0, 0.039), mat=mat_org, col=col), root)
    return root


# ==============================================================================
# 3. Getraenke (Wasserflaschen, Limo/Cola)
# ==============================================================================
def build_water_bottle(name, loc, col, size_scale=1.0, liquid_rgb=(0.68, 0.88, 0.98), cap_rgb=(0.10, 0.42, 0.88), label_rgb=(0.12, 0.50, 0.90)):
    root = make_root(name, loc, col)
    mat_pet = make_material(f"Mat_PET_{name}", liquid_rgb, roughness=0.06, alpha=0.42)
    mat_cap = make_material(f"Mat_Cap_{name}", cap_rgb, roughness=0.35)
    mat_lbl = make_material(f"Mat_Lbl_{name}", label_rgb, roughness=0.35)

    s = size_scale
    profile = [
        (0.001, 0.0),
        (0.042 * s, 0.0),
        (0.044 * s, 0.02 * s),
        (0.043 * s, 0.16 * s),
        (0.038 * s, 0.20 * s),
        (0.016 * s, 0.24 * s),
        (0.015 * s, 0.26 * s),
        (0.001, 0.26 * s),
    ]
    parent_to(make_lathe_mesh(f"{name}_Bottle", profile, 20, mat=mat_pet, col=col), root)
    parent_to(create_cylinder(f"{name}_Label", 0.0445 * s, 0.065 * s, 20, (0, 0, 0.105 * s), mat=mat_lbl, col=col), root)
    parent_to(create_cylinder(f"{name}_Cap", 0.017 * s, 0.020 * s, 16, (0, 0, 0.268 * s), mat=mat_cap, col=col), root)
    return root


# ==============================================================================
# 4. Milch & Kuehlregal (Milchkarton, Saftkarton, Joghurt, Kaese)
# ==============================================================================
def build_milk_carton(name, loc, color_rgb, col, rot_z=0.0):
    root = make_root(name, loc, col, rot_z)
    mat_body = make_material(f"Mat_{name}", color_rgb, roughness=0.45)
    mat_white = make_material("Mat_CartonWhite", (0.95, 0.95, 0.93), roughness=0.45)
    mat_cap = make_material("Mat_CartonCap", (0.14, 0.36, 0.78), roughness=0.35)

    parent_to(create_box(f"{name}_Body", (0.072, 0.072, 0.185), (0, 0, 0.0925), mat=mat_body, col=col), root)
    parent_to(create_prism_roof(f"{name}_Gable", 0.072, 0.072, 0.036, (0, 0, 0.185), mat=mat_white, col=col), root)
    parent_to(create_box(f"{name}_Fin", (0.072, 0.006, 0.014), (0, 0, 0.224), mat=mat_white, col=col), root)
    parent_to(create_cylinder(f"{name}_Cap", 0.013, 0.014, 12, (0.014, -0.018, 0.208), rot=(math.radians(38), 0, 0), mat=mat_cap, col=col), root)
    parent_to(create_box(f"{name}_Stripe", (0.074, 0.074, 0.055), (0, 0, 0.115), mat=mat_white, col=col), root)
    return root


def build_cheese_wedge(name, loc, col, rot_z=0.0):
    root = make_root(name, loc, col, rot_z)
    mat_cheese = make_material("Mat_Cheese", (0.94, 0.76, 0.20), roughness=0.55)
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    v0 = bm.verts.new((0, 0, 0))
    v1 = bm.verts.new((0.12, -0.045, 0))
    v2 = bm.verts.new((0.12, 0.045, 0))
    v3 = bm.verts.new((0, 0, 0.055))
    v4 = bm.verts.new((0.12, -0.045, 0.055))
    v5 = bm.verts.new((0.12, 0.045, 0.055))
    bm.faces.new((v0, v2, v1))
    bm.faces.new((v3, v4, v5))
    bm.faces.new((v0, v1, v4, v3))
    bm.faces.new((v1, v2, v5, v4))
    bm.faces.new((v2, v0, v3, v5))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(f"{name}_Wedge", mesh)
    obj.data.materials.append(mat_cheese)
    col.objects.link(obj)
    parent_to(obj, root)
    return root


# ==============================================================================
# 5. Backwaren (Brotleibe, Baguette, Broetchen)
# ==============================================================================
def build_bread_loaf(name, loc, col, rot_z=0.0, baguette=False):
    root = make_root(name, loc, col, rot_z)
    mat_crust = make_material("Mat_BreadCrust", (0.62, 0.36, 0.14), roughness=0.82)
    mat_score = make_material("Mat_BreadScore", (0.82, 0.62, 0.36), roughness=0.85)

    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=18, v_segments=12, radius=1.0)
    sx, sy, sz = (0.24, 0.042, 0.032) if baguette else (0.14, 0.085, 0.062)
    for v in bm.verts:
        v.co.x *= sx
        v.co.y *= sy
        v.co.z = max(0.0, (v.co.z + 0.55) * sz)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True

    loaf = bpy.data.objects.new(f"{name}_Loaf", mesh)
    loaf.data.materials.append(mat_crust)
    col.objects.link(loaf)
    parent_to(loaf, root)

    # Diagonal score marks on top
    top_z = sz * 1.48
    for ox in (-0.05, 0.0, 0.05):
        parent_to(create_box(f"{name}_Score_{ox}", (0.012, 0.065 if not baguette else 0.04, 0.008), (ox, 0, top_z), rot=(0, 0, 0.45), mat=mat_score, col=col), root)
    return root


# ==============================================================================
# 6. Dosen & Konserven (Konservendose, Getraenkedose, Marmeladenglas)
# ==============================================================================
def build_tin_can(name, loc, label_rgb, col):
    root = make_root(name, loc, col)
    mat_tin = make_material("Mat_TinMetal", (0.78, 0.80, 0.82), roughness=0.25, metallic=0.9)
    mat_lbl = make_material(f"Mat_{name}_Lbl", label_rgb, roughness=0.45)
    parent_to(create_cylinder(f"{name}_Can", 0.038, 0.11, 20, (0, 0, 0.055), mat=mat_tin, col=col), root)
    parent_to(create_cylinder(f"{name}_Label", 0.039, 0.088, 20, (0, 0, 0.055), mat=mat_lbl, col=col), root)
    return root


def build_soda_can(name, loc, color_rgb, col):
    root = make_root(name, loc, col)
    mat_alu = make_material("Mat_Aluminum", (0.84, 0.86, 0.88), roughness=0.20, metallic=0.95)
    mat_can = make_material(f"Mat_{name}", color_rgb, roughness=0.28, metallic=0.6)
    profile = [
        (0.001, 0.0),
        (0.028, 0.0),
        (0.033, 0.012),
        (0.033, 0.105),
        (0.028, 0.118),
        (0.001, 0.118),
    ]
    parent_to(make_lathe_mesh(f"{name}_Body", profile, 20, mat=mat_can, col=col), root)
    parent_to(create_cylinder(f"{name}_Top", 0.0285, 0.004, 20, (0, 0, 0.118), mat=mat_alu, col=col), root)
    return root


def build_jam_jar(name, loc, jam_rgb, col):
    root = make_root(name, loc, col)
    mat_jam = make_material(f"Mat_{name}_Jam", jam_rgb, roughness=0.15, alpha=0.82)
    mat_lid = make_material("Mat_GoldLid", (0.85, 0.68, 0.22), roughness=0.28, metallic=0.85)
    parent_to(create_cylinder(f"{name}_Jar", 0.036, 0.095, 18, (0, 0, 0.0475), mat=mat_jam, col=col), root)
    parent_to(create_cylinder(f"{name}_Lid", 0.034, 0.014, 18, (0, 0, 0.101), mat=mat_lid, col=col), root)
    return root


# ==============================================================================
# 7. Grundnahrungsmittel & Holzkisten
# ==============================================================================
def build_crate(name, loc, col, size=(0.55, 0.38, 0.16)):
    root = make_root(name, loc, col)
    mat_w = make_material("Mat_CrateWood", (0.68, 0.50, 0.28), roughness=0.78)
    w, d, h = size
    parent_to(create_box(f"{name}_Base", (w, d, 0.016), (0, 0, 0.008), mat=mat_w, col=col), root)
    for sgn in (-1, 1):
        parent_to(create_box(f"{name}_SideY_{sgn}", (w, 0.016, h), (0, sgn * (d * 0.5 - 0.008), h * 0.5), mat=mat_w, col=col), root)
        parent_to(create_box(f"{name}_SideX_{sgn}", (0.016, d, h), (sgn * (w * 0.5 - 0.008), 0, h * 0.5), mat=mat_w, col=col), root)
    return root


def build_pasta_box(name, loc, col):
    root = make_root(name, loc, col)
    mat_box = make_material("Mat_PastaBox", (0.12, 0.30, 0.65), roughness=0.48)
    mat_pasta = make_material("Mat_Pasta", (0.92, 0.78, 0.32), roughness=0.55)
    parent_to(create_box(f"{name}_Box", (0.095, 0.055, 0.24), (0, 0, 0.12), mat=mat_box, col=col), root)
    parent_to(create_box(f"{name}_Win", (0.065, 0.058, 0.11), (0, 0, 0.12), mat=mat_pasta, col=col), root)
    return root


def build_flour_bag(name, loc, col):
    root = make_root(name, loc, col)
    mat_paper = make_material("Mat_FlourPaper", (0.94, 0.91, 0.84), roughness=0.75)
    mat_band = make_material("Mat_FlourBand", (0.78, 0.18, 0.16), roughness=0.55)
    parent_to(create_box(f"{name}_Bag", (0.10, 0.075, 0.17), (0, 0, 0.085), mat=mat_paper, col=col), root)
    parent_to(create_box(f"{name}_Band", (0.102, 0.077, 0.05), (0, 0, 0.085), mat=mat_band, col=col), root)
    return root


def main():
    clear_scene()

    col_table = get_or_create_collection("00_Display_Table")
    col_chips = get_or_create_collection("01_Chips_Snacks")
    col_fruit = get_or_create_collection("02_Obst_Gemuese")
    col_drink = get_or_create_collection("03_Getraenke")
    col_milk = get_or_create_collection("04_Milch_Kuehlung")
    col_bread = get_or_create_collection("05_Backwaren")
    col_cans = get_or_create_collection("06_Dosen_Konserven")
    col_staples = get_or_create_collection("07_Grundnahrungsmittel")

    # Display table / market counter top at Z=0
    mat_table = make_material("Mat_MarketWood", (0.58, 0.42, 0.26), roughness=0.65)
    mat_floor = make_material("Mat_StudioFloor", (0.85, 0.85, 0.83), roughness=0.8)
    create_box("Display_Floor", (8.0, 6.0, 0.1), (0, 0, -0.80), mat=mat_floor, col=col_table)
    create_box("Display_TableTop", (3.6, 1.8, 0.06), (0, 0, -0.03), mat=mat_table, col=col_table)

    # Row 1 (Back row, Y = +0.50): Chips, Milk Cartons, Water & Soda Bottles
    build_chips_bag("Chips_Paprika", (-1.45, 0.52, 0.0), (0.84, 0.14, 0.12), col_chips)
    build_chips_bag("Chips_Classic", (-1.20, 0.52, 0.0), (0.92, 0.74, 0.14), col_chips)
    build_chips_bag("Chips_SourCream", (-0.95, 0.52, 0.0), (0.18, 0.62, 0.28), col_chips)
    build_chips_tube("Chips_Stapel_Red", (-0.70, 0.52, 0.0), (0.78, 0.12, 0.14), col_chips)

    build_milk_carton("Milch_Voll_1L", (-0.42, 0.52, 0.0), (0.16, 0.40, 0.78), col_milk)
    build_milk_carton("Milch_Fettarm_1L", (-0.28, 0.52, 0.0), (0.36, 0.68, 0.88), col_milk)
    build_milk_carton("Saft_Orange_1L", (-0.14, 0.52, 0.0), (0.92, 0.52, 0.10), col_milk)

    build_water_bottle("Wasser_15L_A", (0.15, 0.52, 0.0), col_drink, size_scale=1.15)
    build_water_bottle("Wasser_15L_B", (0.30, 0.52, 0.0), col_drink, size_scale=1.15)
    build_water_bottle("Wasser_05L", (0.44, 0.52, 0.0), col_drink, size_scale=0.82)
    build_water_bottle("Cola_15L", (0.60, 0.52, 0.0), col_drink, size_scale=1.15, liquid_rgb=(0.14, 0.06, 0.03), cap_rgb=(0.82, 0.10, 0.10), label_rgb=(0.85, 0.12, 0.12))
    build_water_bottle("Orangenlimo_15L", (0.76, 0.52, 0.0), col_drink, size_scale=1.15, liquid_rgb=(0.94, 0.48, 0.06), cap_rgb=(0.94, 0.48, 0.06), label_rgb=(0.95, 0.55, 0.10))

    build_pasta_box("Pasta_Spaghetti", (1.05, 0.52, 0.0), col_staples)
    build_flour_bag("Mehl_1kg", (1.25, 0.52, 0.0), col_staples)
    build_cheese_wedge("Kaese_Gouda", (1.45, 0.52, 0.0), col_milk)

    # Row 2 (Middle row, Y = 0.0): Tin Cans, Soda Cans, Jam Jars, Bread Loaves & Baguettes
    build_tin_can("Dose_Tomaten", (-1.45, 0.0, 0.0), (0.82, 0.16, 0.14), col_cans)
    build_tin_can("Dose_Mais", (-1.30, 0.0, 0.0), (0.94, 0.78, 0.14), col_cans)
    build_tin_can("Dose_Erbsen", (-1.15, 0.0, 0.0), (0.22, 0.62, 0.24), col_cans)
    build_tin_can("Dose_Suppe", (-1.00, 0.0, 0.0), (0.18, 0.42, 0.74), col_cans)

    build_soda_can("Getraenkedose_Cola", (-0.78, 0.0, 0.0), (0.82, 0.10, 0.12), col_cans)
    build_soda_can("Getraenkedose_Energy", (-0.66, 0.0, 0.0), (0.12, 0.72, 0.34), col_cans)
    build_soda_can("Getraenkedose_Limo", (-0.54, 0.0, 0.0), (0.94, 0.52, 0.08), col_cans)

    build_jam_jar("Marmelade_Erdbeer", (-0.34, 0.0, 0.0), (0.72, 0.08, 0.10), col_cans)
    build_jam_jar("Honig_Glas", (-0.20, 0.0, 0.0), (0.88, 0.58, 0.08), col_cans)

    build_bread_loaf("Brotleib_Bauern_1", (0.15, 0.0, 0.0), col_bread, rot_z=0.1)
    build_bread_loaf("Brotleib_Bauern_2", (0.48, 0.0, 0.0), col_bread, rot_z=-0.15)
    build_bread_loaf("Baguette_1", (0.95, 0.04, 0.0), col_bread, rot_z=0.08, baguette=True)
    build_bread_loaf("Baguette_2", (0.95, -0.08, 0.0), col_bread, rot_z=-0.05, baguette=True)

    # Row 3 (Front row, Y = -0.50): Wooden Crates with Bananas, Apples, Pears, Oranges
    build_crate("Kiste_Bananen", (-1.10, -0.48, 0.0), col_fruit)
    build_banana_bunch("Bananen_Staude_1", (-1.22, -0.48, 0.02), col_fruit, rot_z=0.2)
    build_banana_bunch("Bananen_Staude_2", (-0.98, -0.48, 0.02), col_fruit, rot_z=-0.3)

    build_crate("Kiste_Aepfel", (-0.38, -0.48, 0.0), col_fruit)
    for i, (ax, ay) in enumerate(((-0.52, -0.54), (-0.42, -0.54), (-0.32, -0.54), (-0.22, -0.54), (-0.47, -0.42), (-0.35, -0.42), (-0.24, -0.42))):
        col_rgb = (0.80, 0.12, 0.10) if i % 2 == 0 else (0.34, 0.72, 0.18)
        build_apple(f"Apfel_{i}", (ax, ay, 0.018), col_rgb, col_fruit)

    build_crate("Kiste_Birnen", (0.34, -0.48, 0.0), col_fruit)
    for i, (px, py) in enumerate(((0.20, -0.54), (0.30, -0.54), (0.40, -0.54), (0.48, -0.54), (0.25, -0.42), (0.36, -0.42), (0.46, -0.42))):
        build_pear(f"Birne_{i}", (px, py, 0.018), col_fruit)

    build_crate("Kiste_Orangen", (1.06, -0.48, 0.0), col_fruit)
    for i, (ox, oy) in enumerate(((0.92, -0.54), (1.02, -0.54), (1.12, -0.54), (1.20, -0.54), (0.97, -0.42), (1.08, -0.42), (1.18, -0.42))):
        build_orange(f"Orange_{i}", (ox, oy, 0.018), col_fruit)

    # Lighting & World
    scene = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scene.render.engine = eng
            break
        except Exception:
            pass

    world = bpy.data.worlds.new("GroceriesWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.86, 0.88, 0.90, 1.0)
        bg.inputs["Strength"].default_value = 0.85

    sun_data = bpy.data.lights.new(name="StudioSun", type="SUN")
    sun_data.energy = 2.8
    sun_obj = bpy.data.objects.new(name="StudioSun", object_data=sun_data)
    sun_obj.location = (2, -3, 5)
    sun_obj.rotation_euler = (math.radians(45), math.radians(15), math.radians(25))
    scene.collection.objects.link(sun_obj)

    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    bpy.ops.export_scene.gltf(filepath=GLB_PATH, export_format="GLB")
    bpy.ops.export_scene.fbx(filepath=FBX_PATH)
    print(f"Saved groceries to: {BLEND_PATH}")

    def render_shot(name, cam_loc, target_loc, lens=42):
        cam_data = bpy.data.cameras.new(name + "_Cam")
        cam_data.lens = lens
        cam_obj = bpy.data.objects.new(name + "_Cam", cam_data)
        cam_obj.location = cam_loc
        direction = Vector(target_loc) - Vector(cam_loc)
        cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(cam_obj)
        scene.camera = cam_obj
        scene.render.resolution_x = 1440
        scene.render.resolution_y = 900
        scene.render.image_settings.file_format = "PNG"
        scene.render.filepath = os.path.join(RENDER_DIR, f"{name}.png")
        bpy.ops.render.render(write_still=True)

    render_shot("groceries_overview", (0.0, -2.25, 1.35), (0.0, 0.0, 0.12), lens=35)
    render_shot("groceries_closeup", (-0.65, -1.35, 0.55), (-0.15, 0.15, 0.12), lens=45)


if __name__ == "__main__":
    main()
