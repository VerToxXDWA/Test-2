import math
import os
import bpy
import bmesh
from mathutils import Vector, Matrix


# ==============================================================================
# Paths & Configuration
# ==============================================================================
BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXPORT_DIR = os.path.join(BASE_DIR, "exports")
RENDER_DIR = os.path.join(BASE_DIR, "renders")
os.makedirs(EXPORT_DIR, exist_ok=True)
os.makedirs(RENDER_DIR, exist_ok=True)

BLEND_PATH = os.path.join(BASE_DIR, "willow_city_cafe.blend")
GLB_PATH = os.path.join(EXPORT_DIR, "willow_city_cafe.glb")
FBX_PATH = os.path.join(EXPORT_DIR, "willow_city_cafe.fbx")


# ==============================================================================
# Scene & Collection Helpers
# ==============================================================================
def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def get_or_create_collection(name, parent=None):
    if name in bpy.data.collections:
        return bpy.data.collections[name]
    col = bpy.data.collections.new(name)
    if parent is None:
        bpy.context.scene.collection.children.link(col)
    else:
        parent.children.link(col)
    return col


def link_obj(obj, col):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    col.objects.link(obj)
    return obj


# ==============================================================================
# Material Factory (Game-Ready Principled BSDF)
# ==============================================================================
MAT_CACHE = {}


def make_material(
    name,
    color=(0.8, 0.8, 0.8),
    roughness=0.5,
    metallic=0.0,
    alpha=1.0,
    emission=None,
    emission_strength=0.0,
):
    if name in MAT_CACHE:
        return MAT_CACHE[name]

    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")

    bsdf.inputs["Base Color"].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Alpha"].default_value = alpha

    if alpha < 0.999:
        if hasattr(mat, "blend_method"):
            mat.blend_method = "BLEND"
        if hasattr(mat, "surface_render_method"):
            mat.surface_render_method = "BLENDED"
        if "IOR" in bsdf.inputs:
            bsdf.inputs["IOR"].default_value = 1.48

    if emission is not None and emission_strength > 0.0:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (
                emission[0],
                emission[1],
                emission[2],
                1.0,
            )
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emission_strength

    MAT_CACHE[name] = mat
    return mat


def create_palette():
    return {
        "stucco_cream": make_material("Mat_Stucco_Cream", (0.85, 0.80, 0.71), roughness=0.78),
        "sage_wood": make_material("Mat_Storefront_Sage", (0.14, 0.27, 0.21), roughness=0.48),
        "stone_base": make_material("Mat_Stone_Wainscot", (0.36, 0.34, 0.31), roughness=0.82),
        "plaster_int": make_material("Mat_Plaster_Interior", (0.90, 0.87, 0.82), roughness=0.75),
        "plaster_accent": make_material("Mat_Plaster_Accent", (0.20, 0.31, 0.26), roughness=0.72),
        "concrete": make_material("Mat_Concrete_Sidewalk", (0.48, 0.47, 0.45), roughness=0.88),
        "curb": make_material("Mat_Concrete_Curb", (0.35, 0.35, 0.34), roughness=0.85),
        "floor_oak": make_material("Mat_Floor_Oak", (0.42, 0.25, 0.13), roughness=0.42),
        "floor_tile": make_material("Mat_Floor_SlateTile", (0.19, 0.20, 0.22), roughness=0.50),
        "oak": make_material("Mat_Wood_Oak", (0.50, 0.31, 0.16), roughness=0.40),
        "walnut": make_material("Mat_Wood_Walnut", (0.20, 0.11, 0.06), roughness=0.38),
        "dark_steel": make_material("Mat_Metal_DarkSteel", (0.07, 0.07, 0.08), roughness=0.35, metallic=0.85),
        "brass": make_material("Mat_Metal_Brass", (0.78, 0.58, 0.22), roughness=0.25, metallic=0.92),
        "chrome": make_material("Mat_Metal_Chrome", (0.82, 0.84, 0.86), roughness=0.14, metallic=0.95),
        "glass": make_material("Mat_Glass_Clear", (0.74, 0.88, 0.93), roughness=0.05, alpha=0.24),
        "roof_slate": make_material("Mat_Roof_Slate", (0.14, 0.15, 0.17), roughness=0.62),
        "brick": make_material("Mat_Brick_Chimney", (0.52, 0.22, 0.15), roughness=0.82),
        "marble": make_material("Mat_Marble_White", (0.91, 0.90, 0.87), roughness=0.18),
        "ceramic": make_material("Mat_Ceramic_White", (0.95, 0.95, 0.94), roughness=0.15),
        "chalkboard": make_material("Mat_Chalkboard", (0.06, 0.08, 0.07), roughness=0.85),
        "fabric_awning_a": make_material("Mat_Awning_Green", (0.13, 0.30, 0.21), roughness=0.82),
        "fabric_awning_b": make_material("Mat_Awning_Cream", (0.90, 0.86, 0.76), roughness=0.82),
        "fabric_sofa": make_material("Mat_Fabric_Terracotta", (0.58, 0.26, 0.15), roughness=0.85),
        "fabric_rug": make_material("Mat_Fabric_Rug", (0.68, 0.62, 0.52), roughness=0.92),
        "foliage": make_material("Mat_Foliage_Green", (0.14, 0.38, 0.13), roughness=0.58),
        "terracotta": make_material("Mat_Terracotta_Pot", (0.62, 0.29, 0.17), roughness=0.72),
        "pastry": make_material("Mat_Pastry_Golden", (0.76, 0.46, 0.16), roughness=0.55),
        "cake": make_material("Mat_Cake_Berry", (0.72, 0.22, 0.28), roughness=0.50),
        "coffee": make_material("Mat_Coffee_Dark", (0.12, 0.06, 0.03), roughness=0.15),
        "bulb_warm": make_material(
            "Mat_Bulb_Warm",
            (1.0, 0.85, 0.58),
            roughness=0.2,
            emission=(1.0, 0.82, 0.52),
            emission_strength=10.0,
        ),
        "book_red": make_material("Mat_Book_Red", (0.55, 0.14, 0.13), roughness=0.65),
        "book_blue": make_material("Mat_Book_Blue", (0.14, 0.24, 0.48), roughness=0.65),
        "book_green": make_material("Mat_Book_Green", (0.16, 0.36, 0.22), roughness=0.65),
        "book_ochre": make_material("Mat_Book_Ochre", (0.68, 0.48, 0.14), roughness=0.65),
    }


# ==============================================================================
# Clean Manifold Geometry Primitives
# ==============================================================================
def create_box(name, x0, x1, y0, y1, z0, z1, mat, col, bevel=0.0):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()

    verts = [
        bm.verts.new((x0, y0, z0)),
        bm.verts.new((x1, y0, z0)),
        bm.verts.new((x1, y1, z0)),
        bm.verts.new((x0, y1, z0)),
        bm.verts.new((x0, y0, z1)),
        bm.verts.new((x1, y0, z1)),
        bm.verts.new((x1, y1, z1)),
        bm.verts.new((x0, y1, z1)),
    ]
    faces = [
        (0, 3, 2, 1),  # bottom
        (4, 5, 6, 7),  # top
        (0, 1, 5, 4),  # front (-Y)
        (2, 3, 7, 6),  # back (+Y)
        (1, 2, 6, 5),  # right (+X)
        (3, 0, 4, 7),  # left (-X)
    ]
    for f in faces:
        bm.faces.new([verts[i] for i in f])

    if bevel > 0.0:
        bmesh.ops.bevel(
            bm,
            geom=bm.edges[:],
            offset=bevel,
            segments=2,
            affect="EDGES",
            clamp_overlap=True,
        )

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    if mat:
        obj.data.materials.append(mat)
    link_obj(obj, col)
    return obj


def create_cylinder(name, center, radius, height, segments, mat, col, axis="Z"):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=radius,
        radius2=radius,
        depth=height,
    )
    if axis == "X":
        bmesh.ops.rotate(bm, verts=bm.verts[:], matrix=Matrix.Rotation(math.pi / 2.0, 3, "Y"))
    elif axis == "Y":
        bmesh.ops.rotate(bm, verts=bm.verts[:], matrix=Matrix.Rotation(math.pi / 2.0, 3, "X"))

    bmesh.ops.translate(bm, verts=bm.verts[:], vec=Vector(center))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    if mat:
        obj.data.materials.append(mat)
    link_obj(obj, col)
    return obj


def create_frustum(name, center, r_bottom, r_top, height, segments, mat, col):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=r_bottom,
        radius2=r_top,
        depth=height,
    )
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=Vector(center))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    if mat:
        obj.data.materials.append(mat)
    link_obj(obj, col)
    return obj


def build_wall_with_openings(
    name,
    axis,
    u_min,
    u_max,
    t_min,
    t_max,
    z_min,
    z_max,
    openings,
    mat_front,
    mat_back,
    col,
):
    """
    Build a watertight, manifold quad mesh wall along `axis` ('X' or 'Y')
    with arbitrary rectangular openings [(u0, u1, z0, z1), ...].
    `mat_front` applies to the t_min face, `mat_back` applies to t_max and jamb faces.
    """
    us = sorted({round(u, 5) for u in [u_min, u_max] + [o[0] for o in openings] + [o[1] for o in openings]})
    zs = sorted({round(z, 5) for z in [z_min, z_max] + [o[2] for o in openings] + [o[3] for o in openings]})

    nu = len(us) - 1
    nz = len(zs) - 1

    solid = [[True for _ in range(nz)] for _ in range(nu)]
    for i in range(nu):
        uc = 0.5 * (us[i] + us[i + 1])
        for j in range(nz):
            zc = 0.5 * (zs[j] + zs[j + 1])
            for (ou0, ou1, oz0, oz1) in openings:
                if ou0 < uc < ou1 and oz0 < zc < oz1:
                    solid[i][j] = False
                    break

    def is_solid(i, j):
        if i < 0 or i >= nu or j < 0 or j >= nz:
            return False
        return solid[i][j]

    bm = bmesh.new()

    def make_pt(u, t, z):
        if axis == "X":
            return (u, t, z)
        return (t, u, z)

    v_f = [[bm.verts.new(make_pt(us[i], t_min, zs[j])) for j in range(nz + 1)] for i in range(nu + 1)]
    v_b = [[bm.verts.new(make_pt(us[i], t_max, zs[j])) for j in range(nz + 1)] for i in range(nu + 1)]

    for i in range(nu):
        for j in range(nz):
            if not solid[i][j]:
                continue
            # Front (t_min)
            ff = bm.faces.new([v_f[i][j], v_f[i + 1][j], v_f[i + 1][j + 1], v_f[i][j + 1]])
            ff.material_index = 0
            # Back (t_max)
            fb = bm.faces.new([v_b[i][j], v_b[i][j + 1], v_b[i + 1][j + 1], v_b[i + 1][j]])
            fb.material_index = 1

            # Boundary jambs
            if not is_solid(i - 1, j):
                f = bm.faces.new([v_f[i][j], v_f[i][j + 1], v_b[i][j + 1], v_b[i][j]])
                f.material_index = 1
            if not is_solid(i + 1, j):
                f = bm.faces.new([v_f[i + 1][j], v_b[i + 1][j], v_b[i + 1][j + 1], v_f[i + 1][j + 1]])
                f.material_index = 1
            if not is_solid(i, j - 1):
                f = bm.faces.new([v_f[i][j], v_b[i][j], v_b[i + 1][j], v_f[i + 1][j]])
                f.material_index = 1
            if not is_solid(i, j + 1):
                f = bm.faces.new([v_f[i][j + 1], v_f[i + 1][j + 1], v_b[i + 1][j + 1], v_b[i][j + 1]])
                f.material_index = 1

    # Remove unused grid vertices
    for v in list(bm.verts):
        if not v.link_faces:
            bm.verts.remove(v)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat_front)
    obj.data.materials.append(mat_back)
    link_obj(obj, col)
    return obj


# ==============================================================================
# Doors & Windows Assembly Helpers
# ==============================================================================
def build_window(name, axis, u0, u1, t_center, z0, z1, mats, col, mullions_u=1, mullions_z=1):
    """
    Constructs a detailed framed window with sill, perimeter frame, mullions, and glass pane.
    """
    fw = 0.055  # frame thickness in u/z
    fd = 0.09   # frame depth in t
    t0 = t_center - fd / 2
    t1 = t_center + fd / 2

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col)

    # Outer frame
    box_ut("Frame_Bot", u0, u1, t0, t1, z0, z0 + fw, mats["walnut"])
    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, mats["walnut"])
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0 + fw, z1 - fw, mats["walnut"])
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0 + fw, z1 - fw, mats["walnut"])

    # Sill projecting slightly outward & inward
    box_ut("Sill", u0 - 0.04, u1 + 0.04, t_center - 0.15, t_center + 0.14, z0 - 0.04, z0, mats["oak"])

    # Mullions
    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + fw, z1 - fw
    mw = 0.025
    for k in range(1, mullions_u + 1):
        um = iu0 + (iu1 - iu0) * k / (mullions_u + 1)
        box_ut(f"MullionV_{k}", um - mw / 2, um + mw / 2, t_center - 0.025, t_center + 0.025, iz0, iz1, mats["walnut"])
    for k in range(1, mullions_z + 1):
        zm = iz0 + (iz1 - iz0) * k / (mullions_z + 1)
        box_ut(f"MullionH_{k}", iu0, iu1, t_center - 0.025, t_center + 0.025, zm - mw / 2, zm + mw / 2, mats["walnut"])

    # Glass pane
    box_ut("Glass", iu0, iu1, t_center - 0.008, t_center + 0.008, iz0, iz1, mats["glass"])


def build_door(name, axis, u0, u1, t_center, z0, z1, mats, col, double=False, glazed=True, open_angle=0.0):
    """
    Builds a door frame + door leaf (or double leaves) with glass panel & brass handle.
    `open_angle` in degrees pivots leaf cleanly around hinge edge.
    """
    fw = 0.06
    fd = 0.14
    t0 = t_center - fd / 2
    t1 = t_center + fd / 2

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col)

    # Door casing
    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, mats["walnut"])
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0, z1 - fw, mats["walnut"])
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0, z1 - fw, mats["walnut"])

    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + 0.01, z1 - fw

    def make_leaf(leaf_name, lu0, lu1, hinge_at_u0=True, angle_deg=0.0):
        leaf_thick = 0.045
        parts = []
        if glazed:
            rail = 0.11
            kick = 0.65
            parts.append(box_ut(f"{leaf_name}_Bot", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz0 + kick, mats["sage_wood"]))
            parts.append(box_ut(f"{leaf_name}_Top", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz1 - rail, iz1, mats["sage_wood"]))
            parts.append(box_ut(f"{leaf_name}_StileL", lu0, lu0 + rail, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, mats["sage_wood"]))
            parts.append(box_ut(f"{leaf_name}_StileR", lu1 - rail, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, mats["sage_wood"]))
            parts.append(box_ut(f"{leaf_name}_Glass", lu0 + rail, lu1 - rail, t_center - 0.008, t_center + 0.008, iz0 + kick, iz1 - rail, mats["glass"]))
        else:
            parts.append(box_ut(f"{leaf_name}_Panel", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz1, mats["oak"]))

        # Brass handle
        hu = lu1 - 0.09 if hinge_at_u0 else lu0 + 0.09
        hz = iz0 + 1.02
        parts.append(box_ut(f"{leaf_name}_HandleF", hu - 0.015, hu + 0.015, t_center - 0.055, t_center - 0.022, hz - 0.09, hz + 0.09, mats["brass"]))
        parts.append(box_ut(f"{leaf_name}_HandleB", hu - 0.015, hu + 0.015, t_center + 0.022, t_center + 0.055, hz - 0.09, hz + 0.09, mats["brass"]))

        if abs(angle_deg) > 0.1:
            pivot_u = lu0 if hinge_at_u0 else lu1
            pivot = Vector((pivot_u, t_center, iz0)) if axis == "X" else Vector((t_center, pivot_u, iz0))
            rot = Matrix.Rotation(math.radians(angle_deg), 4, "Z")
            for p in parts:
                for v in p.data.vertices:
                    v.co = pivot + (rot @ (v.co - pivot))

    if double:
        mid = 0.5 * (iu0 + iu1)
        make_leaf("LeafL", iu0 + 0.003, mid - 0.003, hinge_at_u0=True, angle_deg=open_angle)
        make_leaf("LeafR", mid + 0.003, iu1 - 0.003, hinge_at_u0=False, angle_deg=-open_angle)
    else:
        make_leaf("Leaf", iu0 + 0.003, iu1 - 0.003, hinge_at_u0=True, angle_deg=open_angle)


# ==============================================================================
# 1. Exterior & Structural Shell
# ==============================================================================
def build_structure(mats, cols):
    ext = cols["ext"]
    intr = cols["int"]
    dw = cols["dw"]

    # Sidewalk & Street Apron (perimeter around building footprint, zero overlap with interior floor)
    create_box("Sidewalk_Front", -6.2, 6.2, -6.8, -4.0, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Back", -6.2, 6.2, 4.0, 4.6, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Left", -6.2, -5.0, -4.0, 4.0, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Right", 5.0, 6.2, -4.0, 4.0, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Curb", -6.2, 6.2, -7.0, -6.8, -0.18, 0.02, mats["curb"], ext, bevel=0.015)

    # Ground Floor Slab & Interior Floors (cleanly separated Z to prevent coplanar artifacts)
    create_box("GF_Slab_Base", -5.0, 5.0, -4.0, 4.0, -0.15, -0.015, mats["concrete"], ext)
    # Main Café Oak Floor
    create_box("GF_Floor_Oak", -4.76, 4.76, -3.76, 1.05, -0.01, 0.0, mats["floor_oak"], intr)
    create_box("GF_Floor_StairZone", 2.25, 4.76, 1.05, 3.76, -0.01, 0.0, mats["floor_oak"], intr)
    # Prep & Restroom Slate Tile Floor
    create_box("GF_Floor_PrepTile", -4.76, 2.25, 1.05, 3.76, -0.01, 0.0, mats["floor_tile"], intr)

    # 2nd Floor Slab (cleanly inset inside exterior walls, leaving stairwell opening X: 2.35..4.76, Y: -0.10..3.76)
    create_box("UF_Slab_Main", -4.755, 2.35, -3.755, 3.755, 3.40, 3.625, mats["concrete"], intr)
    create_box("UF_Slab_FrontR", 2.35, 4.755, -3.755, -0.10, 3.40, 3.625, mats["concrete"], intr)

    # 2nd Floor Oak Flooring
    create_box("UF_Floor_Oak_Main", -4.76, 2.35, -3.76, 3.76, 3.63, 3.65, mats["floor_oak"], intr)
    create_box("UF_Floor_Oak_FrontR", 2.35, 4.76, -3.76, -0.10, 3.63, 3.65, mats["floor_oak"], intr)

    # Roof Ceiling Slab
    create_box("Roof_Ceiling_Slab", -5.0, 5.0, -4.0, 4.0, 6.85, 7.05, mats["plaster_int"], intr)

    # Exterior Walls (0.24 m thick)
    # Front Wall (Y: -4.0..-3.76)
    front_openings = [
        (-4.30, -2.10, 0.80, 2.65),   # GF Left café window
        (-1.60, 0.00, 0.00, 2.65),    # GF Double entrance door
        (0.55, 4.25, 0.80, 2.65),     # GF Panoramic storefront window
        (-3.40, -1.80, 3.65, 6.05),   # UF Balcony door
        (0.20, 1.80, 4.45, 6.05),     # UF Window mid-right
        (2.60, 4.20, 4.45, 6.05),     # UF Window far-right
    ]
    build_wall_with_openings(
        "Ext_Wall_Front", "X", -5.0, 5.0, -4.0, -3.76, 0.0, 6.85,
        front_openings, mats["stucco_cream"], mats["plaster_int"], ext
    )

    # Back Wall (Y: 3.76..4.0)
    back_openings = [
        (-3.80, -2.80, 0.00, 2.20),   # GF Service back door
        (-3.60, -2.00, 4.45, 6.05),   # UF Office window
        (0.40, 2.00, 4.45, 6.05),     # UF Lounge back window
    ]
    build_wall_with_openings(
        "Ext_Wall_Back", "X", -5.0, 5.0, 3.76, 4.0, 0.0, 6.85,
        back_openings, mats["plaster_int"], mats["stucco_cream"], ext
    )

    # Left Wall (X: -5.0..-4.76, Y: -3.76..3.76)
    left_openings = [
        (-2.80, -0.80, 0.85, 2.60),   # GF Seating window
        (1.60, 3.00, 1.85, 2.60),     # GF Prep high window
        (-2.60, -0.60, 4.45, 6.05),   # UF Lounge window
        (1.60, 3.00, 4.45, 6.05),     # UF Office window
    ]
    build_wall_with_openings(
        "Ext_Wall_Left", "Y", -3.76, 3.76, -5.0, -4.76, 0.0, 6.85,
        left_openings, mats["stucco_cream"], mats["plaster_int"], ext
    )

    # Right Wall (X: 4.76..5.0, Y: -3.76..3.76)
    right_openings = [
        (-2.80, -0.80, 0.85, 2.60),   # GF Front-right window
        (1.20, 2.80, 2.20, 4.80),     # Tall Stairwell Window
    ]
    build_wall_with_openings(
        "Ext_Wall_Right", "Y", -3.76, 3.76, 4.76, 5.0, 0.0, 6.85,
        right_openings, mats["plaster_int"], mats["stucco_cream"], ext
    )

    # Exterior Architectural Trim: Stone Wainscot, Sage Storefront Cladding & Belt Cornice
    # Wainscot around sides & back (Z: 0.0..0.78) + Front storefront sage paneling around windows
    create_box("Ext_Storefront_Panel_L", -5.02, -4.30, -4.03, -4.0, 0.0, 2.75, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Panel_L_Below", -4.30, -2.10, -4.03, -4.0, 0.0, 0.80, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Panel_Mid", -2.10, -1.60, -4.03, -4.0, 0.0, 2.75, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Panel_DoorR", 0.00, 0.55, -4.03, -4.0, 0.0, 2.75, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Panel_R_Below", 0.55, 4.25, -4.03, -4.0, 0.0, 0.80, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Panel_R", 4.25, 5.02, -4.03, -4.0, 0.0, 2.75, mats["sage_wood"], ext)
    create_box("Ext_Storefront_Header", -5.02, 5.02, -4.04, -4.0, 2.65, 3.35, mats["sage_wood"], ext)

    # Stone Base Wainscot on Left, Right, Back
    create_box("Ext_Wainscot_L", -5.03, -5.0, -4.0, 4.02, 0.0, 0.80, mats["stone_base"], ext)
    create_box("Ext_Wainscot_R", 5.0, 5.03, -4.0, 4.02, 0.0, 0.80, mats["stone_base"], ext)
    create_box("Ext_Wainscot_B_L", -5.03, -3.80, 4.0, 4.03, 0.0, 0.80, mats["stone_base"], ext)
    create_box("Ext_Wainscot_B_R", -2.80, 5.03, 4.0, 4.03, 0.0, 0.80, mats["stone_base"], ext)

    # Mid-floor Belt Cornice (exterior perimeter bands only, split cleanly around stairwell window)
    create_box("Ext_Cornice_Mid_F", -5.08, 5.08, -4.08, -4.00, 3.35, 3.65, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Mid_B", -5.08, 5.08, 4.00, 4.08, 3.35, 3.65, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Mid_L", -5.08, -5.00, -4.00, 4.00, 3.35, 3.65, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Mid_RF", 5.00, 5.08, -4.00, 1.18, 3.35, 3.65, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Mid_RB", 5.00, 5.08, 2.82, 4.00, 3.35, 3.65, mats["stucco_cream"], ext, bevel=0.015)

    # Top Roof Cornice (exterior perimeter bands only)
    create_box("Ext_Cornice_Top_F", -5.08, 5.08, -4.08, -4.00, 6.82, 7.05, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Top_B", -5.08, 5.08, 4.00, 4.08, 6.82, 7.05, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Top_L", -5.08, -5.00, -4.00, 4.00, 6.82, 7.05, mats["stucco_cream"], ext, bevel=0.015)
    create_box("Ext_Cornice_Top_R", 5.00, 5.08, -4.00, 4.00, 6.82, 7.05, mats["stucco_cream"], ext, bevel=0.015)

    # Ground Floor Interior Accent Wall behind Espresso Bar
    create_box("GF_AccentWall_Back", -4.76, 0.45, 3.74, 3.76, 0.0, 3.40, mats["plaster_accent"], intr)

    # Interior Partition Walls: GF Restroom (X: 0.45..2.25, Y: 1.65..3.76)
    build_wall_with_openings(
        "GF_WC_Wall_Front", "X", 0.45, 2.25, 1.65, 1.79, 0.0, 3.40,
        [(0.90, 1.75, 0.0, 2.15)], mats["plaster_int"], mats["plaster_int"], intr
    )
    create_box("GF_WC_Wall_Left", 0.45, 0.59, 1.79, 3.76, 0.0, 3.40, mats["plaster_int"], intr)
    create_box("GF_WC_Wall_Right", 2.11, 2.25, 1.79, 3.76, 0.0, 3.40, mats["plaster_int"], intr)

    # Interior Partition Walls: UF Office (X: -4.76..-0.66, Y: 1.30..3.76)
    build_wall_with_openings(
        "UF_Office_Wall_Front", "X", -4.76, -0.66, 1.30, 1.44, 3.65, 6.85,
        [(-2.20, -1.30, 3.65, 5.80)], mats["plaster_int"], mats["plaster_int"], intr
    )
    create_box("UF_Office_Wall_Right", -0.80, -0.66, 1.44, 3.76, 3.65, 6.85, mats["plaster_int"], intr)

    # Windows & Doors
    build_window("Win_GF_FrontL", "X", -4.30, -2.10, -3.88, 0.80, 2.65, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_GF_FrontR", "X", 0.55, 4.25, -3.88, 0.80, 2.65, mats, dw, mullions_u=2, mullions_z=1)
    build_door("Door_GF_Main", "X", -1.60, 0.00, -3.88, 0.00, 2.65, mats, dw, double=True, glazed=True, open_angle=18.0)

    build_window("Win_UF_FrontM", "X", 0.20, 1.80, -3.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_UF_FrontR", "X", 2.60, 4.20, -3.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)
    build_door("Door_UF_Balcony", "X", -3.40, -1.80, -3.88, 3.65, 6.05, mats, dw, double=True, glazed=True, open_angle=0.0)

    build_door("Door_GF_BackService", "X", -3.80, -2.80, 3.88, 0.00, 2.20, mats, dw, double=False, glazed=False)
    build_window("Win_UF_BackOffice", "X", -3.60, -2.00, 3.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_UF_BackLounge", "X", 0.40, 2.00, 3.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)

    build_window("Win_GF_LeftMain", "Y", -2.80, -0.80, -4.88, 0.85, 2.60, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_GF_LeftPrep", "Y", 1.60, 3.00, -4.88, 1.85, 2.60, mats, dw, mullions_u=1, mullions_z=0)
    build_window("Win_UF_LeftLounge", "Y", -2.60, -0.60, -4.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_UF_LeftOffice", "Y", 1.60, 3.00, -4.88, 4.45, 6.05, mats, dw, mullions_u=1, mullions_z=1)

    build_window("Win_GF_RightMain", "Y", -2.80, -0.80, 4.88, 0.85, 2.60, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_Right_Stairwell", "Y", 1.20, 2.80, 4.88, 2.20, 4.80, mats, dw, mullions_u=1, mullions_z=2)

    build_door("Door_GF_WC", "X", 0.90, 1.75, 1.72, 0.00, 2.15, mats, dw, double=False, glazed=False, open_angle=-12.0)
    build_door("Door_UF_Office", "X", -2.20, -1.30, 1.37, 3.65, 5.80, mats, dw, double=False, glazed=False, open_angle=25.0)


# ==============================================================================
# 2. Pitched Gable Roof, Chimney, Balcony, Awning & Sign
# ==============================================================================
def build_roof_and_facade_details(mats, cols):
    ext = cols["ext"]

    # Gable Roof Geometry (ridge along X at Y=0, Z=9.25; eaves at Y=+-4.45, Z=6.92)
    eave_y = 4.45
    ridge_z = 9.25
    eave_z = 6.92
    x0, x1 = -5.45, 5.45
    thick = 0.16

    bm = bmesh.new()
    # Front slope + Back slope extruded vertically by `thick`
    p_fl0 = bm.verts.new((x0, -eave_y, eave_z))
    p_fr0 = bm.verts.new((x1, -eave_y, eave_z))
    p_rl0 = bm.verts.new((x0, 0.0, ridge_z))
    p_rr0 = bm.verts.new((x1, 0.0, ridge_z))
    p_bl0 = bm.verts.new((x0, eave_y, eave_z))
    p_br0 = bm.verts.new((x1, eave_y, eave_z))

    p_fl1 = bm.verts.new((x0, -eave_y, eave_z + thick))
    p_fr1 = bm.verts.new((x1, -eave_y, eave_z + thick))
    p_rl1 = bm.verts.new((x0, 0.0, ridge_z + thick))
    p_rr1 = bm.verts.new((x1, 0.0, ridge_z + thick))
    p_bl1 = bm.verts.new((x0, eave_y, eave_z + thick))
    p_br1 = bm.verts.new((x1, eave_y, eave_z + thick))

    roof_faces = [
        (p_fl1, p_fr1, p_rr1, p_rl1),  # top front
        (p_rl1, p_rr1, p_br1, p_bl1),  # top back
        (p_fl0, p_rl0, p_rr0, p_fr0),  # bottom front
        (p_rl0, p_bl0, p_br0, p_rr0),  # bottom back
        (p_fl0, p_fr0, p_fr1, p_fl1),  # front eave fascia
        (p_br0, p_bl0, p_bl1, p_br1),  # back eave fascia
        (p_fl0, p_fl1, p_rl1, p_rl0),  # left front verge
        (p_rl0, p_rl1, p_bl1, p_bl0),  # left back verge
        (p_fr0, p_rr0, p_rr1, p_fr1),  # right front verge
        (p_rr0, p_br0, p_br1, p_rr1),  # right back verge
    ]
    for f in roof_faces:
        bm.faces.new(f)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    rmesh = bpy.data.meshes.new("Roof_Main_Mesh")
    bm.to_mesh(rmesh)
    bm.free()
    robj = bpy.data.objects.new("Roof_Main", rmesh)
    robj.data.materials.append(mats["roof_slate"])
    link_obj(robj, ext)

    # Standing-seam / battens along roof slopes for visual silhouette
    slope_len = math.hypot(eave_y, ridge_z - eave_z)
    slope_ang = math.atan2(ridge_z - eave_z, eave_y)
    for i in range(13):
        bx = -5.1 + i * 0.85
        # Front batten
        b_f = create_box(f"Roof_SeamF_{i}", bx - 0.025, bx + 0.025, -eave_y, 0.0, 0.0, 0.04, mats["dark_steel"], ext)
        # Position manually via vertices
        for v in b_f.data.vertices:
            y_local = v.co.y + eave_y
            z_local = v.co.z
            # rotate by +slope_ang around X? Front goes from (y=-eave_y, z=eave_z+thick) up to (y=0, z=ridge_z+thick)
            t = y_local / eave_y
            v.co.z = eave_z + thick + t * (ridge_z - eave_z) + z_local
        b_b = create_box(f"Roof_SeamB_{i}", bx - 0.025, bx + 0.025, 0.0, eave_y, 0.0, 0.04, mats["dark_steel"], ext)
        for v in b_b.data.vertices:
            t = 1.0 - (v.co.y / eave_y)
            v.co.z = eave_z + thick + t * (ridge_z - eave_z) + v.co.z

    # Ridge Cap
    create_box("Roof_RidgeCap", -5.48, 5.48, -0.14, 0.14, ridge_z + thick - 0.02, ridge_z + thick + 0.08, mats["dark_steel"], ext, bevel=0.01)

    # Triangular Gable End Walls (Left X: -5.0..-4.76, Right X: 4.76..5.0)
    for side, (gx0, gx1) in [("Left", (-5.0, -4.76)), ("Right", (4.76, 5.0))]:
        gbm = bmesh.new()
        z_base = 7.05
        # Calculate intersection of roof underside with y=+-4.0
        z_edge = eave_z + (1.0 - 4.0 / eave_y) * (ridge_z - eave_z)
        g_verts = [
            gbm.verts.new((gx0, -4.0, z_base)),
            gbm.verts.new((gx0, 4.0, z_base)),
            gbm.verts.new((gx0, 4.0, z_edge)),
            gbm.verts.new((gx0, 0.0, ridge_z)),
            gbm.verts.new((gx0, -4.0, z_edge)),
            gbm.verts.new((gx1, -4.0, z_base)),
            gbm.verts.new((gx1, 4.0, z_base)),
            gbm.verts.new((gx1, 4.0, z_edge)),
            gbm.verts.new((gx1, 0.0, ridge_z)),
            gbm.verts.new((gx1, -4.0, z_edge)),
        ]
        gbm.faces.new(g_verts[0:5])
        gbm.faces.new(list(reversed(g_verts[5:10])))
        for k in range(5):
            nk = (k + 1) % 5
            gbm.faces.new([g_verts[k], g_verts[nk], g_verts[5 + nk], g_verts[5 + k]])
        bmesh.ops.recalc_face_normals(gbm, faces=gbm.faces[:])
        gmesh = bpy.data.meshes.new(f"Roof_Gable_{side}_Mesh")
        gbm.to_mesh(gmesh)
        gbm.free()
        gobj = bpy.data.objects.new(f"Roof_Gable_{side}", gmesh)
        gobj.data.materials.append(mats["stucco_cream"])
        link_obj(gobj, ext)

    # Brick Chimney on Left Back Roof
    create_box("Roof_Chimney_Shaft", -4.10, -3.40, 1.50, 2.20, 7.60, 9.75, mats["brick"], ext)
    create_box("Roof_Chimney_Cap", -4.18, -3.32, 1.42, 2.28, 9.75, 9.88, mats["stone_base"], ext, bevel=0.01)

    # 2nd Floor Front Balcony (X: -3.70..-1.50, Y: -4.95..-4.08, Z: 3.53..3.64)
    create_box("Balcony_Deck", -3.70, -1.50, -4.95, -4.08, 3.53, 3.64, mats["dark_steel"], ext, bevel=0.01)
    create_box("Balcony_Deck_Wood", -3.65, -1.55, -4.90, -4.08, 3.645, 3.675, mats["oak"], ext)
    for bx in [-3.65, -1.55]:
        create_box(f"Balcony_Bracket_{bx:.1f}", bx - 0.04, bx + 0.04, -4.80, -4.02, 3.25, 3.53, mats["dark_steel"], ext)
    # Balcony Railing
    create_box("Balcony_Rail_TopF", -3.68, -1.52, -4.93, -4.87, 4.62, 4.68, mats["oak"], ext, bevel=0.008)
    create_box("Balcony_Rail_TopL", -3.68, -3.62, -4.93, -4.02, 4.62, 4.68, mats["oak"], ext, bevel=0.008)
    create_box("Balcony_Rail_TopR", -1.58, -1.52, -4.93, -4.02, 4.62, 4.68, mats["oak"], ext, bevel=0.008)
    for px in [-3.65 + i * 0.175 for i in range(13)]:
        create_box(f"Balcony_PicketF_{px:.2f}", px - 0.012, px + 0.012, -4.91, -4.89, 3.64, 4.62, mats["dark_steel"], ext)
    for py in [-4.72, -4.52, -4.32, -4.12]:
        create_box(f"Balcony_PicketL_{py:.2f}", -3.66, -3.64, py - 0.012, py + 0.012, 3.64, 4.62, mats["dark_steel"], ext)
        create_box(f"Balcony_PicketR_{py:.2f}", -1.56, -1.54, py - 0.012, py + 0.012, 3.64, 4.62, mats["dark_steel"], ext)

    # Storefront Striped Awning (X: -4.55..4.45, Y: -5.25..-4.04, Z: 2.75..3.20)
    num_stripes = 18
    x_start, x_end = -4.55, 4.45
    sw = (x_end - x_start) / num_stripes
    for i in range(num_stripes):
        sx0 = x_start + i * sw
        sx1 = sx0 + sw
        smat = mats["fabric_awning_a"] if i % 2 == 0 else mats["fabric_awning_b"]
        abm = bmesh.new()
        v0 = abm.verts.new((sx0, -4.04, 3.20))
        v1 = abm.verts.new((sx1, -4.04, 3.20))
        v2 = abm.verts.new((sx1, -5.25, 2.74))
        v3 = abm.verts.new((sx0, -5.25, 2.74))
        v4 = abm.verts.new((sx0, -4.04, 3.16))
        v5 = abm.verts.new((sx1, -4.04, 3.16))
        v6 = abm.verts.new((sx1, -5.25, 2.70))
        v7 = abm.verts.new((sx0, -5.25, 2.70))
        # Valence drop
        v8 = abm.verts.new((sx0, -5.25, 2.52))
        v9 = abm.verts.new((sx1, -5.25, 2.52))
        v10 = abm.verts.new((sx1, -5.23, 2.52))
        v11 = abm.verts.new((sx0, -5.23, 2.52))

        for f in [
            (v0, v1, v2, v3),
            (v4, v7, v6, v5),
            (v0, v3, v7, v4),
            (v1, v5, v6, v2),
            (v3, v2, v9, v8),
            (v7, v11, v10, v6),
            (v8, v9, v10, v11),
        ]:
            abm.faces.new(f)
        bmesh.ops.recalc_face_normals(abm, faces=abm.faces[:])
        amesh = bpy.data.meshes.new(f"Awning_Stripe_{i}_Mesh")
        abm.to_mesh(amesh)
        abm.free()
        aobj = bpy.data.objects.new(f"Awning_Stripe_{i}", amesh)
        aobj.data.materials.append(smat)
        link_obj(aobj, ext)

    # Awning support arms
    for ax in [-4.45, -1.65, 0.25, 4.35]:
        create_box(f"Awning_Arm_{ax:.1f}", ax - 0.02, ax + 0.02, -5.10, -4.03, 2.72, 2.76, mats["dark_steel"], ext)

    # Facade Sign Plaque + 3D Text "WILLOW CAFÉ" (positioned right of balcony for clear visibility)
    create_box("Sign_Border", -0.27, 2.87, -4.12, -4.08, 3.30, 3.74, mats["brass"], ext)
    create_box("Sign_Plaque", -0.23, 2.83, -4.14, -4.09, 3.33, 3.71, mats["walnut"], ext, bevel=0.01)
    bpy.ops.object.text_add(location=(1.30, -4.15, 3.44), rotation=(math.pi / 2.0, 0.0, 0.0))
    txt = bpy.context.active_object
    txt.name = "Sign_Text_WillowCafe"
    txt.data.body = "WILLOW CAFÉ"
    txt.data.align_x = "CENTER"
    txt.data.size = 0.25
    txt.data.extrude = 0.02
    txt.data.materials.append(mats["brass"])
    bpy.ops.object.convert(target="MESH")
    link_obj(txt, ext)

    # Projecting Hanging Corner Sign on Left
    create_box("HangingSign_Bracket", -4.85, -4.78, -4.65, -4.02, 3.15, 3.20, mats["dark_steel"], ext)
    create_box("HangingSign_Board", -4.84, -4.79, -4.62, -4.12, 2.65, 3.12, mats["sage_wood"], ext, bevel=0.01)
    create_cylinder("HangingSign_Cup", (-4.815, -4.37, 2.88), 0.11, 0.04, 16, mats["brass"], ext, axis="X")


# ==============================================================================
# 3. U-Shaped Staircase & Second Floor Balustrade
# ==============================================================================
def build_staircase(mats, cols):
    intr = cols["int"]

    # U-shaped staircase in X: 2.45..4.68, Y: -0.40..3.65, Z: 0.0..3.65
    # Lower flight (X: 3.65..4.68): 10 steps from Y=-0.40 -> Y=2.40, Z=0.0 -> 1.825
    n_lower = 10
    step_run_l = 2.80 / n_lower
    step_rise = 3.65 / 20.0  # 0.1825 m
    for i in range(n_lower):
        y0 = -0.40 + i * step_run_l
        y1 = y0 + step_run_l + 0.02  # slight nosing
        z1 = (i + 1) * step_rise
        z0 = z1 - 0.055
        create_box(f"Stair_Lower_Tread_{i+1}", 3.65, 4.68, y0, y1, z0, z1, mats["oak"], intr, bevel=0.005)

    # Lower stringers (steel)
    create_box("Stair_Lower_StringerL", 3.62, 3.68, -0.40, 2.40, 0.0, 0.12, mats["dark_steel"], intr)
    # Tilt stringers cleanly via bmesh box along slope
    for sx_name, sx in [("L", 3.62), ("R", 4.65)]:
        sbm = bmesh.new()
        v = [
            sbm.verts.new((sx, -0.40, 0.0)),
            sbm.verts.new((sx + 0.06, -0.40, 0.0)),
            sbm.verts.new((sx + 0.06, 2.40, 1.825)),
            sbm.verts.new((sx, 2.40, 1.825)),
            sbm.verts.new((sx, -0.40, 0.18)),
            sbm.verts.new((sx + 0.06, -0.40, 0.18)),
            sbm.verts.new((sx + 0.06, 2.40, 1.825 + 0.18)),
            sbm.verts.new((sx, 2.40, 1.825 + 0.18)),
        ]
        # Replace simple box stringer
        for f in [(0,1,2,3),(4,7,6,5),(0,4,5,1),(2,6,7,3),(1,5,6,2),(3,7,4,0)]:
            sbm.faces.new([v[k] for k in f])
        bmesh.ops.recalc_face_normals(sbm, faces=sbm.faces[:])
        smesh = bpy.data.meshes.new(f"Stair_Stringer_Lower_{sx_name}_Mesh")
        sbm.to_mesh(smesh)
        sbm.free()
        sobj = bpy.data.objects.new(f"Stair_Stringer_Lower_{sx_name}", smesh)
        sobj.data.materials.append(mats["dark_steel"])
        link_obj(sobj, intr)
    # Remove unused flat helper
    if "Stair_Lower_StringerL" in bpy.data.objects:
        bpy.data.objects.remove(bpy.data.objects["Stair_Lower_StringerL"], do_unlink=True)

    # Mid-Landing (X: 2.45..4.68, Y: 2.40..3.65, Z: 1.72..1.825)
    create_box("Stair_MidLanding", 2.45, 4.68, 2.40, 3.65, 1.72, 1.825, mats["oak"], intr, bevel=0.005)
    # Support posts under mid-landing
    create_box("Stair_Post_MidL", 2.46, 2.54, 2.42, 2.50, 0.0, 1.72, mats["dark_steel"], intr)
    create_box("Stair_Post_MidR", 4.58, 4.66, 2.42, 2.50, 0.0, 1.72, mats["dark_steel"], intr)

    # Upper flight (X: 2.45..3.48): 10 steps from Y=2.40 -> Y=-0.10, Z=1.825 -> 3.65
    n_upper = 10
    step_run_u = 2.50 / n_upper
    for i in range(n_upper):
        y1 = 2.40 - i * step_run_u
        y0 = y1 - step_run_u - 0.02
        z1 = 1.825 + (i + 1) * step_rise
        z0 = z1 - 0.055
        if i == n_upper - 1:
            # Top step joins flush with 2nd floor at Y=-0.10
            y0 = -0.10
        create_box(f"Stair_Upper_Tread_{i+1}", 2.45, 3.48, y0, y1, z0, z1, mats["oak"], intr, bevel=0.005)

    for sx_name, sx in [("L", 2.42), ("R", 3.45)]:
        sbm = bmesh.new()
        v = [
            sbm.verts.new((sx, 2.40, 1.825)),
            sbm.verts.new((sx + 0.06, 2.40, 1.825)),
            sbm.verts.new((sx + 0.06, -0.10, 3.65)),
            sbm.verts.new((sx, -0.10, 3.65)),
            sbm.verts.new((sx, 2.40, 1.825 - 0.16)),
            sbm.verts.new((sx + 0.06, 2.40, 1.825 - 0.16)),
            sbm.verts.new((sx + 0.06, -0.10, 3.65 - 0.16)),
            sbm.verts.new((sx, -0.10, 3.65 - 0.16)),
        ]
        for f in [(0,1,2,3),(4,7,6,5),(0,4,5,1),(2,6,7,3),(1,5,6,2),(3,7,4,0)]:
            sbm.faces.new([v[k] for k in f])
        bmesh.ops.recalc_face_normals(sbm, faces=sbm.faces[:])
        smesh = bpy.data.meshes.new(f"Stair_Stringer_Upper_{sx_name}_Mesh")
        sbm.to_mesh(smesh)
        sbm.free()
        sobj = bpy.data.objects.new(f"Stair_Stringer_Upper_{sx_name}", smesh)
        sobj.data.materials.append(mats["dark_steel"])
        link_obj(sobj, intr)

    # Sloped Stair Handrails
    def sloped_rail(rname, x_pos, y_a, z_a, y_b, z_b):
        rbm = bmesh.new()
        v = [
            rbm.verts.new((x_pos - 0.025, y_a, z_a + 0.90)),
            rbm.verts.new((x_pos + 0.025, y_a, z_a + 0.90)),
            rbm.verts.new((x_pos + 0.025, y_b, z_b + 0.90)),
            rbm.verts.new((x_pos - 0.025, y_b, z_b + 0.90)),
            rbm.verts.new((x_pos - 0.025, y_a, z_a + 0.95)),
            rbm.verts.new((x_pos + 0.025, y_a, z_a + 0.95)),
            rbm.verts.new((x_pos + 0.025, y_b, z_b + 0.95)),
            rbm.verts.new((x_pos - 0.025, y_b, z_b + 0.95)),
        ]
        for f in [(0,1,2,3),(4,7,6,5),(0,4,5,1),(2,6,7,3),(1,5,6,2),(3,7,4,0)]:
            rbm.faces.new([v[k] for k in f])
        bmesh.ops.recalc_face_normals(rbm, faces=rbm.faces[:])
        rm = bpy.data.meshes.new(rname + "_Mesh")
        rbm.to_mesh(rm)
        rbm.free()
        ro = bpy.data.objects.new(rname, rm)
        ro.data.materials.append(mats["oak"])
        link_obj(ro, intr)
        for k in range(5):
            t = k / 4.0
            py = y_a + t * (y_b - y_a)
            pz = z_a + t * (z_b - z_a)
            create_box(f"{rname}_Post_{k}", x_pos - 0.015, x_pos + 0.015, py - 0.015, py + 0.015, pz, pz + 0.90, mats["dark_steel"], intr)

    sloped_rail("Stair_Rail_Lower", 3.65, -0.35, 0.15, 2.35, 1.825)
    sloped_rail("Stair_Rail_Upper", 3.48, 2.35, 1.825, -0.05, 3.65)

    # 2nd Floor Stairwell Safety Balustrade (along X=2.33, Y: -0.12..3.76 AND Y=-0.12, X: 3.48..4.76)
    create_box("UF_Rail_Top_Long", 2.30, 2.36, -0.14, 3.76, 4.55, 4.61, mats["oak"], intr, bevel=0.008)
    for k in range(17):
        py = -0.08 + k * 0.24
        create_box(f"UF_Rail_BalL_{k}", 2.32, 2.34, py - 0.012, py + 0.012, 3.65, 4.55, mats["dark_steel"], intr)

    create_box("UF_Rail_Top_Cross", 3.48, 4.76, -0.15, -0.09, 4.55, 4.61, mats["oak"], intr, bevel=0.008)
    for k in range(6):
        px = 3.52 + k * 0.24
        create_box(f"UF_Rail_BalC_{k}", px - 0.012, px + 0.012, -0.13, -0.11, 3.65, 4.55, mats["dark_steel"], intr)


# ==============================================================================
# 4. Reusable Furniture & Prop Generators
# ==============================================================================
def make_cafe_chair(name, x, y, z, yaw_deg, mats, col):
    objs = []
    # Seat
    objs.append(create_box(f"{name}_Seat", -0.21, 0.21, -0.20, 0.20, 0.43, 0.46, mats["oak"], col, bevel=0.01))
    # 4 legs
    for lx in [-0.18, 0.18]:
        for ly in [-0.17, 0.17]:
            objs.append(create_box(f"{name}_Leg_{lx:.2f}_{ly:.2f}", lx - 0.016, lx + 0.016, ly - 0.016, ly + 0.016, 0.0, 0.43, mats["dark_steel"], col))
    # Backrest uprights + curved-feel slat
    for lx in [-0.18, 0.18]:
        objs.append(create_box(f"{name}_BackPost_{lx:.2f}", lx - 0.015, lx + 0.015, 0.17, 0.20, 0.46, 0.84, mats["dark_steel"], col))
    objs.append(create_box(f"{name}_BackRest", -0.20, 0.20, 0.16, 0.20, 0.66, 0.83, mats["oak"], col, bevel=0.008))

    rot = Matrix.Rotation(math.radians(yaw_deg), 4, "Z")
    pos = Vector((x, y, z))
    for o in objs:
        for v in o.data.vertices:
            v.co = pos + (rot @ v.co)


def make_bistro_table(name, x, y, z, radius, mats, col, with_cups=True):
    # Pedestal base + pole + round oak tabletop
    create_cylinder(f"{name}_Base", (x, y, z + 0.02), radius * 0.65, 0.04, 20, mats["dark_steel"], col)
    create_cylinder(f"{name}_Pole", (x, y, z + 0.37), 0.032, 0.70, 14, mats["dark_steel"], col)
    create_cylinder(f"{name}_Top", (x, y, z + 0.74), radius, 0.035, 24, mats["oak"], col)
    if with_cups:
        # 2 ceramic cups & saucers
        for dx, dy in [(-0.14, -0.06), (0.13, 0.08)]:
            create_cylinder(f"{name}_Saucer_{dx:.2f}", (x + dx, y + dy, z + 0.762), 0.065, 0.012, 16, mats["ceramic"], col)
            create_cylinder(f"{name}_Cup_{dx:.2f}", (x + dx, y + dy, z + 0.798), 0.038, 0.065, 16, mats["ceramic"], col)
            create_cylinder(f"{name}_Coffee_{dx:.2f}", (x + dx, y + dy, z + 0.822), 0.033, 0.01, 14, mats["coffee"], col)


def make_bar_stool(name, x, y, z, mats, col):
    create_cylinder(f"{name}_Seat", (x, y, z + 0.68), 0.17, 0.04, 18, mats["oak"], col)
    for ang in [45, 135, 225, 315]:
        rad = math.radians(ang)
        lx = x + 0.14 * math.cos(rad)
        ly = y + 0.14 * math.sin(rad)
        create_cylinder(f"{name}_Leg_{ang}", (lx, ly, z + 0.33), 0.015, 0.66, 8, mats["dark_steel"], col)
    create_cylinder(f"{name}_FootRing", (x, y, z + 0.22), 0.15, 0.018, 18, mats["dark_steel"], col)


def make_potted_plant(name, x, y, z, scale, mats, col):
    create_frustum(f"{name}_Pot", (x, y, z + 0.18 * scale), 0.13 * scale, 0.19 * scale, 0.36 * scale, 16, mats["terracotta"], col)
    create_cylinder(f"{name}_Trunk", (x, y, z + 0.48 * scale), 0.025 * scale, 0.42 * scale, 8, mats["walnut"], col)
    # Layered leafy clusters
    offsets = [
        (0.0, 0.0, 0.85, 0.24),
        (-0.14, 0.08, 0.72, 0.18),
        (0.15, -0.07, 0.74, 0.19),
        (0.05, 0.15, 0.66, 0.16),
        (-0.08, -0.14, 0.65, 0.16),
    ]
    for idx, (ox, oy, oz, rad) in enumerate(offsets):
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=rad * scale)
        bmesh.ops.translate(bm, verts=bm.verts[:], vec=Vector((x + ox * scale, y + oy * scale, z + oz * scale)))
        mesh = bpy.data.meshes.new(f"{name}_Leaf_{idx}_Mesh")
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(f"{name}_Leaf_{idx}", mesh)
        obj.data.materials.append(mats["foliage"])
        link_obj(obj, col)


def make_pendant_lamp(name, x, y, z_ceiling, z_shade, mats, col):
    cord_h = z_ceiling - z_shade
    create_cylinder(f"{name}_Cord", (x, y, z_shade + cord_h / 2), 0.01, cord_h, 8, mats["dark_steel"], col)
    create_frustum(f"{name}_Shade", (x, y, z_shade), 0.19, 0.07, 0.16, 18, mats["brass"], col)
    create_cylinder(f"{name}_Bulb", (x, y, z_shade - 0.04), 0.045, 0.07, 12, mats["bulb_warm"], col)


# ==============================================================================
# 5. Ground Floor Interior (Café Seating, Espresso Bar, Restroom)
# ==============================================================================
def build_ground_floor_interior(mats, cols):
    gf = cols["gf"]
    props = cols["props"]

    # Indoor Bistro Tables & Chairs
    bistro_positions = [
        ("GF_Table_1", -3.45, -2.25, 0.45),
        ("GF_Table_2", -3.45, -0.45, 0.45),
        ("GF_Table_3", -1.45, -1.35, 0.45),
        ("GF_Table_4", 1.15, -1.10, 0.45),
    ]
    for tname, tx, ty, rad in bistro_positions:
        make_bistro_table(tname, tx, ty, 0.0, rad, mats, gf)
        make_cafe_chair(f"{tname}_ChairL", tx - 0.64, ty, 0.0, -90, mats, gf)
        make_cafe_chair(f"{tname}_ChairR", tx + 0.64, ty, 0.0, 90, mats, gf)
        make_cafe_chair(f"{tname}_ChairF", tx, ty - 0.64, 0.0, 0, mats, gf)

    # Outdoor Sidewalk Bistro Sets
    for idx, (ox, oy) in enumerate([(-3.20, -5.75), (2.40, -5.75)]):
        make_bistro_table(f"Ext_Table_{idx+1}", ox, oy, 0.0, 0.38, mats, props)
        make_cafe_chair(f"Ext_Table_{idx+1}_ChairL", ox - 0.56, oy, 0.0, -90, mats, props)
        make_cafe_chair(f"Ext_Table_{idx+1}_ChairR", ox + 0.56, oy, 0.0, 90, mats, props)

    # Storefront Window Bar Counter + 3 Bar Stools (X: 0.70..4.15, Y: -3.75..-3.35)
    create_box("GF_WindowBar_Top", 0.70, 4.15, -3.76, -3.32, 0.96, 1.01, mats["oak"], gf, bevel=0.008)
    for bx in [0.95, 2.40, 3.90]:
        create_box(f"GF_WindowBar_Bracket_{bx:.1f}", bx - 0.02, bx + 0.02, -3.76, -3.40, 0.75, 0.96, mats["dark_steel"], gf)
    for idx, sx in enumerate([1.25, 2.42, 3.60]):
        make_bar_stool(f"GF_BarStool_{idx+1}", sx, -2.98, 0.0, mats, gf)

    # Espresso & Service Counter (L-shaped: X: -4.55..-0.55, Y: 1.05..1.72 + X: -4.55..-3.85, Y: 1.72..3.60)
    create_box("GF_Counter_Base", -4.55, -0.58, 1.08, 1.70, 0.0, 0.94, mats["walnut"], gf)
    create_box("GF_Counter_Top", -4.60, -0.53, 1.03, 1.75, 0.94, 1.00, mats["marble"], gf, bevel=0.008)
    create_box("GF_Counter_SideBase", -4.55, -3.88, 1.70, 3.58, 0.0, 0.94, mats["walnut"], gf)
    create_box("GF_Counter_SideTop", -4.58, -3.85, 1.75, 3.60, 0.94, 1.00, mats["marble"], gf, bevel=0.008)
    # Brass Footrail along front of counter
    create_cylinder("GF_Counter_Footrail", (-2.56, 0.94, 0.18), 0.018, 3.90, 12, mats["brass"], gf, axis="X")

    # Vertical Fluted Slats on Counter Front
    for i in range(28):
        fx = -4.45 + i * 0.14
        create_box(f"GF_Counter_Slat_{i}", fx - 0.018, fx + 0.018, 1.06, 1.08, 0.08, 0.92, mats["oak"], gf)

    # Glass Pastry Display Case (X: -1.65..-0.65, Y: 1.12..1.66, Z: 1.00..1.48)
    create_box("GF_PastryCase_Base", -1.65, -0.65, 1.12, 1.66, 1.00, 1.04, mats["dark_steel"], gf)
    create_box("GF_PastryCase_Glass", -1.64, -0.66, 1.13, 1.65, 1.04, 1.48, mats["glass"], gf)
    create_box("GF_PastryCase_Shelf", -1.62, -0.68, 1.15, 1.63, 1.24, 1.26, mats["glass"], gf)
    for px in [-1.45, -1.15, -0.85]:
        create_cylinder(f"GF_Pastry_Plate1_{px:.2f}", (px, 1.38, 1.06), 0.10, 0.015, 14, mats["ceramic"], props)
        create_frustum(f"GF_Pastry_Croissant_{px:.2f}", (px, 1.38, 1.095), 0.07, 0.03, 0.055, 10, mats["pastry"], props)
        create_cylinder(f"GF_Pastry_Plate2_{px:.2f}", (px, 1.38, 1.275), 0.10, 0.015, 14, mats["ceramic"], props)
        create_cylinder(f"GF_Pastry_Cake_{px:.2f}", (px, 1.38, 1.32), 0.065, 0.07, 12, mats["cake"], props)

    # Espresso Machine + Coffee Grinder + POS
    create_box("GF_Espresso_Body", -3.20, -2.42, 1.16, 1.62, 1.00, 1.40, mats["chrome"], gf, bevel=0.015)
    create_box("GF_Espresso_Drip", -3.18, -2.44, 1.08, 1.16, 1.00, 1.06, mats["dark_steel"], gf)
    for gx in [-2.96, -2.66]:
        create_cylinder(f"GF_Espresso_Group_{gx:.2f}", (gx, 1.14, 1.26), 0.045, 0.06, 12, mats["brass"], gf)
        create_cylinder(f"GF_Espresso_Cup_{gx:.2f}", (gx, 1.13, 1.095), 0.032, 0.06, 12, mats["ceramic"], props)
    create_cylinder("GF_Grinder_Body", (-3.45, 1.36, 1.14), 0.08, 0.28, 14, mats["dark_steel"], gf)
    create_frustum("GF_Grinder_Hopper", (-3.45, 1.36, 1.36), 0.05, 0.11, 0.18, 14, mats["glass"], gf)
    create_box("GF_POS_Stand", -2.15, -1.85, 1.28, 1.50, 1.00, 1.16, mats["dark_steel"], gf)
    create_box("GF_POS_Screen", -2.18, -1.82, 1.22, 1.34, 1.14, 1.32, mats["dark_steel"], gf)

    # Back Prep Counter, Sink, Under-Counter Fridge & Shelving (Y: 3.12..3.74, X: -4.40..-0.40)
    create_box("GF_Prep_Base", -4.40, -0.45, 3.12, 3.74, 0.0, 0.90, mats["walnut"], gf)
    create_box("GF_Prep_Top", -4.42, -0.43, 3.10, 3.74, 0.90, 0.95, mats["marble"], gf)
    create_box("GF_Prep_Sink", -3.40, -2.70, 3.22, 3.62, 0.94, 0.97, mats["chrome"], gf)
    create_cylinder("GF_Prep_Faucet", (-3.05, 3.66, 1.12), 0.015, 0.30, 10, mats["chrome"], gf)
    # Floating Wall Shelves + Jars
    for sz in [1.65, 2.15]:
        create_box(f"GF_BackShelf_{sz:.2f}", -4.25, -2.45, 3.44, 3.74, sz, sz + 0.04, mats["oak"], gf)
        for jx in [-4.05, -3.70, -3.35, -3.00, -2.65]:
            create_cylinder(f"GF_Jar_{sz:.2f}_{jx:.2f}", (jx, 3.58, sz + 0.13), 0.055, 0.18, 12, mats["glass"], props)
    # Framed Menu Chalkboard on Back Wall
    create_box("GF_MenuBoard_Frame", -2.10, -0.55, 3.69, 3.74, 1.65, 2.65, mats["oak"], gf)
    create_box("GF_MenuBoard_Slate", -2.02, -0.63, 3.68, 3.70, 1.73, 2.57, mats["chalkboard"], gf)
    for idx, mz in enumerate([2.40, 2.24, 2.10, 1.96, 1.82]):
        w = 0.95 if idx == 0 else 1.15
        create_box(f"GF_MenuLine_{idx}", -1.90, -1.90 + w, 3.672, 3.68, mz, mz + 0.025, mats["fabric_awning_b"], props)

    # Restroom / WC Fixtures (X: 0.59..2.11, Y: 1.79..3.76)
    create_cylinder("GF_WC_Bowl", (1.58, 3.32, 0.21), 0.18, 0.42, 16, mats["ceramic"], gf)
    create_box("GF_WC_Tank", 1.38, 1.78, 3.52, 3.74, 0.38, 0.85, mats["ceramic"], gf, bevel=0.015)
    create_box("GF_WC_Sink", 0.60, 1.05, 3.22, 3.74, 0.78, 0.88, mats["ceramic"], gf, bevel=0.01)
    create_cylinder("GF_WC_Pedestal", (0.82, 3.50, 0.39), 0.08, 0.78, 12, mats["ceramic"], gf)
    create_box("GF_WC_Mirror", 0.65, 1.00, 3.72, 3.75, 1.15, 1.85, mats["chrome"], gf)

    # Pendant Lamps (GF ceiling is Z=3.40)
    for idx, (lx, ly) in enumerate([(-3.45, -2.25), (-3.45, -0.45), (-1.45, -1.35), (-2.80, 1.35), (-1.20, 1.35)]):
        make_pendant_lamp(f"GF_Pendant_{idx+1}", lx, ly, 3.40, 2.45, mats, props)

    # Plants & Exterior Chalkboard A-Frame (angled A-frame near entrance)
    make_potted_plant("GF_Plant_CornerL", -4.40, -3.40, 0.0, 1.0, mats, props)
    make_potted_plant("GF_Plant_Stair", 4.35, -0.95, 0.0, 0.9, mats, props)
    make_potted_plant("Ext_Planter_L", -2.05, -4.35, 0.0, 0.85, mats, props)
    make_potted_plant("Ext_Planter_R", 0.35, -4.35, 0.0, 0.85, mats, props)

    aframe_parts = [
        create_box("Ext_MenuAFrame_BoardF", -0.26, 0.26, -0.02, 0.0, 0.14, 0.94, mats["chalkboard"], props),
        create_box("Ext_MenuAFrame_FrameF", -0.29, 0.29, -0.03, 0.01, 0.0, 0.98, mats["oak"], props),
    ]
    for p in aframe_parts:
        for v in p.data.vertices:
            # Slight tilt back and move to (0.95, -4.65, 0) rotated slightly toward street
            y_t = v.co.y - 0.14 * (1.0 - v.co.z)
            v.co = Vector((0.95, -4.65, 0.0)) + (Matrix.Rotation(math.radians(-18), 4, "Z") @ Vector((v.co.x, y_t, v.co.z)))


# ==============================================================================
# 6. Upper Floor Interior (Lounge, Bookshelf, Communal Table, Manager Office)
# ==============================================================================
def build_upper_floor_interior(mats, cols):
    uf = cols["uf"]
    props = cols["props"]
    z0 = 3.65

    # Area Rug (X: -4.10..-1.15, Y: -2.45..0.15)
    create_box("UF_Lounge_Rug", -4.10, -1.15, -2.45, 0.15, z0 + 0.002, z0 + 0.020, mats["fabric_rug"], uf)

    # 3-Seater Fabric Sofa (centered X=-3.55, Y=-1.15 facing +X)
    create_box("UF_Sofa_Base", -3.98, -3.12, -2.15, -0.15, z0 + 0.12, z0 + 0.34, mats["fabric_sofa"], uf, bevel=0.015)
    create_box("UF_Sofa_Back", -4.02, -3.76, -2.15, -0.15, z0 + 0.34, z0 + 0.84, mats["fabric_sofa"], uf, bevel=0.02)
    create_box("UF_Sofa_ArmL", -4.00, -3.12, -0.32, -0.12, z0 + 0.34, z0 + 0.64, mats["fabric_sofa"], uf, bevel=0.015)
    create_box("UF_Sofa_ArmR", -4.00, -3.12, -2.18, -1.98, z0 + 0.34, z0 + 0.64, mats["fabric_sofa"], uf, bevel=0.015)
    for k in range(3):
        cy0 = -1.96 + k * 0.55
        create_box(f"UF_Sofa_Cushion_{k}", -3.74, -3.10, cy0, cy0 + 0.53, z0 + 0.34, z0 + 0.48, mats["fabric_sofa"], uf, bevel=0.02)
    for lx in [-3.92, -3.20]:
        for ly in [-2.08, -0.22]:
            create_cylinder(f"UF_Sofa_Leg_{lx:.2f}_{ly:.2f}", (lx, ly, z0 + 0.06), 0.022, 0.12, 8, mats["walnut"], uf)

    # Coffee Table (X: -2.70..-1.85, Y: -1.65..-0.65)
    create_box("UF_CoffeeTable_Top", -2.70, -1.85, -1.65, -0.65, z0 + 0.42, z0 + 0.46, mats["oak"], uf, bevel=0.01)
    for lx in [-2.64, -1.91]:
        for ly in [-1.59, -0.71]:
            create_box(f"UF_CoffeeTable_Leg_{lx:.2f}_{ly:.2f}", lx - 0.02, lx + 0.02, ly - 0.02, ly + 0.02, z0, z0 + 0.42, mats["dark_steel"], uf)
    create_box("UF_CoffeeTable_Book", -2.42, -2.14, -1.32, -1.10, z0 + 0.46, z0 + 0.50, mats["book_blue"], props)
    create_cylinder("UF_CoffeeTable_Mug", (-2.12, -0.92, z0 + 0.50), 0.04, 0.08, 12, mats["ceramic"], props)

    # Accent Armchair (angled nicely at X=-1.35, Y=-2.15 facing coffee table)
    arm_parts = [
        create_box("UF_Armchair_Base", -0.34, 0.34, -0.34, 0.34, 0.12, 0.34, mats["sage_wood"], uf, bevel=0.015),
        create_box("UF_Armchair_Cushion", -0.32, 0.32, -0.30, 0.32, 0.34, 0.45, mats["fabric_awning_b"], uf, bevel=0.018),
        create_box("UF_Armchair_Back", -0.34, 0.34, -0.36, -0.18, 0.34, 0.84, mats["sage_wood"], uf, bevel=0.018),
        create_box("UF_Armchair_ArmL", -0.36, -0.22, -0.34, 0.32, 0.34, 0.62, mats["sage_wood"], uf, bevel=0.015),
        create_box("UF_Armchair_ArmR", 0.22, 0.36, -0.34, 0.32, 0.34, 0.62, mats["sage_wood"], uf, bevel=0.015),
    ]
    for lx in [-0.28, 0.28]:
        for ly in [-0.28, 0.28]:
            arm_parts.append(create_cylinder(f"UF_Armchair_Leg_{lx:.2f}_{ly:.2f}", (lx, ly, 0.06), 0.02, 0.12, 8, mats["walnut"], uf))
    arm_rot = Matrix.Rotation(math.radians(32.0), 4, "Z")
    arm_pos = Vector((-1.42, -2.15, z0))
    for p in arm_parts:
        for v in p.data.vertices:
            v.co = arm_pos + (arm_rot @ v.co)

    # Tall Bookshelf with Books against Partition Wall (X: -4.55..-2.45, Y: 0.90..1.28, Z: 3.65..5.85)
    create_box("UF_Bookshelf_Back", -4.55, -2.45, 1.24, 1.28, z0, z0 + 2.20, mats["walnut"], uf)
    create_box("UF_Bookshelf_SideL", -4.55, -4.50, 0.90, 1.28, z0, z0 + 2.20, mats["walnut"], uf)
    create_box("UF_Bookshelf_SideR", -2.50, -2.45, 0.90, 1.28, z0, z0 + 2.20, mats["walnut"], uf)
    book_mats = [mats["book_red"], mats["book_blue"], mats["book_green"], mats["book_ochre"]]
    for s_idx in range(6):
        sz = z0 + s_idx * 0.42
        create_box(f"UF_Bookshelf_Shelf_{s_idx}", -4.50, -2.50, 0.90, 1.24, sz, sz + 0.035, mats["oak"], uf)
        if s_idx < 4:
            for b in range(11):
                bx = -4.43 + b * 0.17 + (s_idx % 2) * 0.03
                bh = 0.24 + ((b * 7 + s_idx * 3) % 5) * 0.022
                bmat = book_mats[(b + s_idx) % len(book_mats)]
                create_box(f"UF_Book_{s_idx}_{b}", bx, bx + 0.045, 0.96, 1.20, sz + 0.035, sz + 0.035 + bh, bmat, props)

    # Communal Study / Dining Table (X: 0.35..1.75, Y: -2.90..-0.60)
    create_box("UF_StudyTable_Top", 0.35, 1.75, -2.90, -0.60, z0 + 0.74, z0 + 0.79, mats["oak"], uf, bevel=0.01)
    for lx in [0.43, 1.67]:
        for ly in [-2.82, -0.68]:
            create_box(f"UF_StudyTable_Leg_{lx:.2f}_{ly:.2f}", lx - 0.03, lx + 0.03, ly - 0.03, ly + 0.03, z0, z0 + 0.74, mats["dark_steel"], uf)
    for idx, ty in enumerate([-2.25, -1.25]):
        make_cafe_chair(f"UF_StudyChair_L_{idx}", 0.08, ty, z0, -90, mats, uf)
        make_cafe_chair(f"UF_StudyChair_R_{idx}", 2.02, ty, z0, 90, mats, uf)

    # Manager's Office Furniture (X: -4.76..-0.80, Y: 1.44..3.76)
    create_box("UF_Office_DeskTop", -4.45, -2.85, 2.55, 3.35, z0 + 0.73, z0 + 0.78, mats["oak"], uf, bevel=0.008)
    create_box("UF_Office_DeskPedL", -4.42, -3.95, 2.58, 3.32, z0, z0 + 0.73, mats["walnut"], uf)
    create_box("UF_Office_DeskLegR", -2.96, -2.88, 2.58, 3.32, z0, z0 + 0.73, mats["dark_steel"], uf)
    make_cafe_chair("UF_Office_Chair", -3.55, 2.22, z0, 0, mats, uf)
    # Laptop on Desk
    create_box("UF_Office_LaptopBase", -3.80, -3.44, 2.82, 3.06, z0 + 0.78, z0 + 0.795, mats["chrome"], props)
    create_box("UF_Office_LaptopScreen", -3.80, -3.44, 3.04, 3.06, z0 + 0.795, z0 + 1.02, mats["dark_steel"], props)
    # Storage Rack in Office (X: -2.40..-0.95, Y: 3.15..3.72)
    for rx in [-2.38, -0.98]:
        for ry in [3.16, 3.70]:
            create_box(f"UF_Storage_Post_{rx:.2f}_{ry:.2f}", rx - 0.02, rx + 0.02, ry - 0.02, ry + 0.02, z0, z0 + 1.95, mats["dark_steel"], uf)
    for sz in [z0 + 0.15, z0 + 0.85, z0 + 1.55]:
        create_box(f"UF_Storage_Shelf_{sz:.2f}", -2.40, -0.96, 3.14, 3.72, sz, sz + 0.03, mats["oak"], uf)
    create_box("UF_Storage_Crate1", -2.25, -1.75, 3.22, 3.64, z0 + 0.18, z0 + 0.56, mats["pastry"], props)
    create_box("UF_Storage_Crate2", -1.62, -1.12, 3.22, 3.64, z0 + 0.88, z0 + 1.26, mats["pastry"], props)

    # Upper Floor Pendant Lamps & Plants
    make_pendant_lamp("UF_Pendant_Lounge", -2.30, -1.15, 6.85, 5.75, mats, props)
    make_pendant_lamp("UF_Pendant_Study", 1.05, -1.75, 6.85, 5.75, mats, props)
    make_pendant_lamp("UF_Pendant_Office", -3.20, 2.65, 6.85, 5.85, mats, props)
    make_potted_plant("UF_Plant_Lounge", -4.35, -3.25, z0, 1.05, mats, props)
    make_potted_plant("UF_Plant_FrontR", 4.35, -3.35, z0, 0.95, mats, props)


# ==============================================================================
# 7. Lighting & Preview Cameras (Excluded from Game Export)
# ==============================================================================
def setup_lighting_and_cameras(cols):
    cl = cols["cam_light"]
    scene = bpy.context.scene

    # World Sky
    world = bpy.data.worlds.new("WillowCity_World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.58, 0.72, 0.88, 1.0)
        bg.inputs["Strength"].default_value = 0.75

    # Warm Afternoon Sun
    sun_data = bpy.data.lights.new(name="Sun_Key", type="SUN")
    sun_data.energy = 3.2
    sun_data.color = (1.0, 0.95, 0.86)
    sun_data.angle = math.radians(2.0)
    sun_obj = bpy.data.objects.new(name="Sun_Key", object_data=sun_data)
    sun_obj.rotation_euler = (math.radians(52), math.radians(15), math.radians(-38))
    link_obj(sun_obj, cl)

    # Warm Interior Point Lights
    interior_lights = [
        ("Light_GF_Seating", (-2.4, -1.3, 2.35), 140.0),
        ("Light_GF_Counter", (-2.2, 1.4, 2.35), 150.0),
        ("Light_GF_Right", (2.0, -1.6, 2.40), 110.0),
        ("Light_GF_WC", (1.3, 2.7, 2.80), 60.0),
        ("Light_Stairwell", (3.5, 1.8, 3.80), 110.0),
        ("Light_UF_Lounge", (-2.3, -1.1, 5.65), 160.0),
        ("Light_UF_Study", (1.0, -1.7, 5.65), 130.0),
        ("Light_UF_Office", (-3.1, 2.6, 5.75), 110.0),
    ]
    for lname, loc, power in interior_lights:
        ld = bpy.data.lights.new(name=lname, type="POINT")
        ld.energy = power
        ld.color = (1.0, 0.86, 0.68)
        ld.shadow_soft_size = 0.28
        lo = bpy.data.objects.new(name=lname, object_data=ld)
        lo.location = loc
        link_obj(lo, cl)

    def add_cam(name, loc, target, lens=28.0):
        cd = bpy.data.cameras.new(name=name)
        cd.lens = lens
        co = bpy.data.objects.new(name=name, object_data=cd)
        co.location = Vector(loc)
        direction = Vector(target) - co.location
        co.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        link_obj(co, cl)
        return co

    cams = {
        "exterior": add_cam("Cam_Exterior_3Q", (11.5, -13.5, 5.4), (0.0, -0.5, 3.4), lens=32.0),
        "gf_interior": add_cam("Cam_GF_Interior", (3.6, -3.2, 1.85), (-2.3, 1.3, 1.2), lens=22.0),
        "uf_interior": add_cam("Cam_UF_Interior", (2.1, -3.2, 5.25), (-2.4, -0.6, 4.5), lens=22.0),
        "stairs": add_cam("Cam_Stairs", (0.2, -2.5, 1.85), (3.6, 1.8, 1.9), lens=22.0),
    }
    scene.camera = cams["exterior"]
    return cams


# ==============================================================================
# 8. Export & Preview Rendering
# ==============================================================================
def export_game_assets(cols):
    # Deselect everything, select only geometry collections (exclude lights/cameras)
    bpy.ops.object.select_all(action="DESELECT")
    export_cols = ["ext", "dw", "int", "gf", "uf", "props"]
    for key in export_cols:
        for obj in cols[key].objects:
            if obj.type == "MESH":
                obj.select_set(True)

    bpy.ops.export_scene.gltf(
        filepath=GLB_PATH,
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_materials="EXPORT",
    )
    print(f"Exported GLB: {GLB_PATH}")

    bpy.ops.export_scene.fbx(
        filepath=FBX_PATH,
        use_selection=True,
        apply_scale_options="FBX_SCALE_ALL",
        object_types={"MESH"},
        path_mode="AUTO",
    )
    print(f"Exported FBX: {FBX_PATH}")
    bpy.ops.object.select_all(action="DESELECT")


def render_previews(cams):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 960
    scene.render.resolution_y = 640
    scene.render.image_settings.file_format = "PNG"

    views = [
        ("preview_exterior.png", cams["exterior"]),
        ("preview_ground_floor.png", cams["gf_interior"]),
        ("preview_upper_floor.png", cams["uf_interior"]),
        ("preview_stairs.png", cams["stairs"]),
    ]
    for fname, cam in views:
        scene.camera = cam
        out = os.path.join(RENDER_DIR, fname)
        scene.render.filepath = out
        bpy.ops.render.render(write_still=True)
        print(f"Rendered: {out}")


def main():
    clear_scene()
    cols = {
        "ext": get_or_create_collection("01_Structure_Exterior"),
        "dw": get_or_create_collection("02_Doors_Windows"),
        "int": get_or_create_collection("03_Structure_Interior"),
        "gf": get_or_create_collection("04_Furniture_GroundFloor"),
        "uf": get_or_create_collection("05_Furniture_UpperFloor"),
        "props": get_or_create_collection("06_Props_Lighting"),
        "cam_light": get_or_create_collection("07_Cameras_Lights"),
    }

    mats = create_palette()
    build_structure(mats, cols)
    build_roof_and_facade_details(mats, cols)
    build_staircase(mats, cols)
    build_ground_floor_interior(mats, cols)
    build_upper_floor_interior(mats, cols)
    cams = setup_lighting_and_cameras(cols)

    # Save .blend file (set camera back to exterior, keep Cycles CPU ready)
    bpy.context.scene.camera = cams["exterior"]
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print(f"Saved BLEND: {BLEND_PATH}")

    export_game_assets(cols)
    render_previews(cams)


if __name__ == "__main__":
    main()
