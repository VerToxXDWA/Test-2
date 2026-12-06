"""Build the Willow Markt supermarket in Blender 5.3 for Willow City.

Creates a classic main-street neighborhood supermarket ("WILLOW MARKT") with:
- Heritage brick & limestone exterior, classic Willow-green timber storefront,
  striped canvas awning, stepped central parapet with brass emblem, and 3D signage.
- Security barrier grille ("Gitter") across the front sidewalk with a bolted
  "COMING SOON" sign mounted on the center gate.
- Fully furnished classic supermarket interior: checkerboard tile floor,
  fresh produce & bakery displays, 3 stocked central gondola aisles with hanging
  aisle markers, refrigerated glass-door cooler wall, island freezer, deli/service
  counter, 2 detailed checkout lanes ("Kasse") with conveyor belts & registers,
  and nested shopping carts & baskets.

Saves `willow_city_markt.blend`, exports GLB/FBX to `exports/`, and renders
preview images to `renders/`.
"""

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

BLEND_PATH = os.path.join(BASE_DIR, "willow_city_markt.blend")
GLB_PATH = os.path.join(EXPORT_DIR, "willow_city_markt.glb")
FBX_PATH = os.path.join(EXPORT_DIR, "willow_city_markt.fbx")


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
    MAT_CACHE.clear()
    return {
        # Exterior architecture
        "brick_heritage": make_material("Mat_Brick_Heritage", (0.48, 0.21, 0.15), roughness=0.82),
        "limestone": make_material("Mat_Stone_Limestone", (0.76, 0.72, 0.64), roughness=0.76),
        "willow_green": make_material("Mat_Willow_Green", (0.11, 0.27, 0.19), roughness=0.45),
        "willow_green_light": make_material("Mat_Willow_GreenLight", (0.19, 0.42, 0.29), roughness=0.52),
        "cream_trim": make_material("Mat_Cream_Trim", (0.91, 0.87, 0.78), roughness=0.62),
        "concrete": make_material("Mat_Concrete_Sidewalk", (0.48, 0.47, 0.45), roughness=0.88),
        "curb": make_material("Mat_Concrete_Curb", (0.35, 0.35, 0.34), roughness=0.85),
        "roof_tar": make_material("Mat_Roof_Membrane", (0.18, 0.19, 0.20), roughness=0.85),
        # Interior structure
        "plaster_int": make_material("Mat_Plaster_Interior", (0.91, 0.88, 0.82), roughness=0.74),
        "tile_cream": make_material("Mat_Floor_TileCream", (0.82, 0.78, 0.70), roughness=0.38),
        "tile_slate": make_material("Mat_Floor_TileSlate", (0.20, 0.24, 0.22), roughness=0.40),
        "tile_deli": make_material("Mat_Tile_DeliBack", (0.88, 0.89, 0.87), roughness=0.25),
        # Woods & counters
        "oak": make_material("Mat_Wood_Oak", (0.52, 0.33, 0.17), roughness=0.44),
        "walnut": make_material("Mat_Wood_Walnut", (0.20, 0.11, 0.06), roughness=0.40),
        "crate_wood": make_material("Mat_Wood_Crate", (0.62, 0.43, 0.23), roughness=0.68),
        "marble": make_material("Mat_Marble_Counter", (0.92, 0.91, 0.88), roughness=0.20),
        # Metals & glass
        "dark_steel": make_material("Mat_Metal_DarkSteel", (0.09, 0.09, 0.10), roughness=0.36, metallic=0.84),
        "galv_steel": make_material("Mat_Metal_Galvanized", (0.42, 0.44, 0.46), roughness=0.34, metallic=0.82),
        "chrome": make_material("Mat_Metal_Chrome", (0.82, 0.84, 0.86), roughness=0.14, metallic=0.95),
        "brass": make_material("Mat_Metal_Brass", (0.80, 0.59, 0.22), roughness=0.24, metallic=0.92),
        "glass": make_material("Mat_Glass_Clear", (0.76, 0.89, 0.94), roughness=0.05, alpha=0.22),
        # Fabrics & rubber
        "awning_green": make_material("Mat_Awning_Green", (0.11, 0.29, 0.19), roughness=0.82),
        "awning_cream": make_material("Mat_Awning_Cream", (0.91, 0.87, 0.77), roughness=0.82),
        "rubber_black": make_material("Mat_Rubber_Black", (0.05, 0.05, 0.06), roughness=0.78),
        "chalkboard": make_material("Mat_Chalkboard", (0.06, 0.08, 0.07), roughness=0.85),
        "kraft_paper": make_material("Mat_Kraft_Paper", (0.64, 0.47, 0.28), roughness=0.85),
        # Signage & emissives
        "sign_red": make_material("Mat_Sign_Red", (0.68, 0.13, 0.11), roughness=0.35),
        "sign_yellow": make_material("Mat_Sign_Yellow", (0.90, 0.68, 0.14), roughness=0.35),
        "bulb_warm": make_material(
            "Mat_Bulb_Warm",
            (1.0, 0.88, 0.66),
            roughness=0.2,
            emission=(1.0, 0.86, 0.60),
            emission_strength=10.0,
        ),
        "tube_cool": make_material(
            "Mat_Light_Cool",
            (0.95, 0.98, 1.0),
            roughness=0.2,
            emission=(0.94, 0.97, 1.0),
            emission_strength=7.5,
        ),
        # Produce & groceries
        "prod_red": make_material("Mat_Grocery_Red", (0.72, 0.14, 0.12), roughness=0.45),
        "prod_orange": make_material("Mat_Grocery_Orange", (0.88, 0.39, 0.07), roughness=0.45),
        "prod_yellow": make_material("Mat_Grocery_Yellow", (0.86, 0.69, 0.12), roughness=0.48),
        "prod_green": make_material("Mat_Grocery_Green", (0.16, 0.48, 0.16), roughness=0.50),
        "prod_blue": make_material("Mat_Grocery_Blue", (0.14, 0.29, 0.62), roughness=0.45),
        "prod_cream": make_material("Mat_Grocery_Cream", (0.92, 0.88, 0.78), roughness=0.45),
        "prod_brown": make_material("Mat_Grocery_Bread", (0.72, 0.44, 0.17), roughness=0.62),
        "prod_purple": make_material("Mat_Grocery_Purple", (0.42, 0.16, 0.44), roughness=0.45),
        "foliage": make_material("Mat_Foliage_Green", (0.15, 0.42, 0.14), roughness=0.58),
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
        (0, 3, 2, 1),
        (4, 5, 6, 7),
        (0, 1, 5, 4),
        (2, 3, 7, 6),
        (1, 2, 6, 5),
        (3, 0, 4, 7),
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


def create_sphere(name, center, radius, segments, rings, mat, col, scale=(1.0, 1.0, 1.0)):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius)
    for v in bm.verts:
        v.co.x *= scale[0]
        v.co.y *= scale[1]
        v.co.z *= scale[2]
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=Vector(center))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    if mat:
        obj.data.materials.append(mat)
    link_obj(obj, col)
    return obj


def create_3d_text(name, body, location, rotation, size, extrude, mat, col, align_x="CENTER"):
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.object.text_add(location=location, rotation=rotation)
    txt = bpy.context.active_object
    txt.name = name
    txt.data.body = body
    txt.data.align_x = align_x
    txt.data.align_y = "CENTER"
    txt.data.size = size
    txt.data.extrude = extrude
    txt.data.bevel_depth = 0.003
    txt.data.materials.append(mat)
    txt.select_set(True)
    bpy.context.view_layer.objects.active = txt
    bpy.ops.object.convert(target="MESH")
    link_obj(txt, col)
    bpy.ops.object.select_all(action="DESELECT")
    return txt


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
        return (u, t, z) if axis == "X" else (t, u, z)

    v_f = [[bm.verts.new(make_pt(us[i], t_min, zs[j])) for j in range(nz + 1)] for i in range(nu + 1)]
    v_b = [[bm.verts.new(make_pt(us[i], t_max, zs[j])) for j in range(nz + 1)] for i in range(nu + 1)]

    for i in range(nu):
        for j in range(nz):
            if not solid[i][j]:
                continue
            ff = bm.faces.new([v_f[i][j], v_f[i + 1][j], v_f[i + 1][j + 1], v_f[i][j + 1]])
            ff.material_index = 0
            fb = bm.faces.new([v_b[i][j], v_b[i][j + 1], v_b[i + 1][j + 1], v_b[i + 1][j]])
            fb.material_index = 1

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
# Doors & Windows
# ==============================================================================
def build_window(name, axis, u0, u1, t_center, z0, z1, mats, col, mullions_u=1, mullions_z=1, frame_mat=None):
    fw = 0.06
    fd = 0.10
    t0 = t_center - fd / 2
    t1 = t_center + fd / 2
    fmat = frame_mat or mats["willow_green"]

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col)

    box_ut("Frame_Bot", u0, u1, t0, t1, z0, z0 + fw, fmat)
    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, fmat)
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0 + fw, z1 - fw, fmat)
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0 + fw, z1 - fw, fmat)
    box_ut("Sill", u0 - 0.05, u1 + 0.05, t_center - 0.16, t_center + 0.14, z0 - 0.05, z0, mats["limestone"])

    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + fw, z1 - fw
    mw = 0.03
    for k in range(1, mullions_u + 1):
        um = iu0 + (iu1 - iu0) * k / (mullions_u + 1)
        box_ut(f"MullionV_{k}", um - mw / 2, um + mw / 2, t_center - 0.025, t_center + 0.025, iz0, iz1, fmat)
    for k in range(1, mullions_z + 1):
        zm = iz0 + (iz1 - iz0) * k / (mullions_z + 1)
        box_ut(f"MullionH_{k}", iu0, iu1, t_center - 0.025, t_center + 0.025, zm - mw / 2, zm + mw / 2, fmat)

    box_ut("Glass", iu0, iu1, t_center - 0.008, t_center + 0.008, iz0, iz1, mats["glass"])


def build_door(name, axis, u0, u1, t_center, z0, z1, mats, col, double=False, glazed=True, frame_mat=None):
    fw = 0.065
    fd = 0.14
    t0 = t_center - fd / 2
    t1 = t_center + fd / 2
    fmat = frame_mat or mats["willow_green"]

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col)

    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, fmat)
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0, z1 - fw, fmat)
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0, z1 - fw, fmat)

    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + 0.01, z1 - fw

    def make_leaf(leaf_name, lu0, lu1, hinge_at_u0=True):
        leaf_thick = 0.048
        if glazed:
            rail = 0.11
            kick = 0.55
            box_ut(f"{leaf_name}_Bot", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz0 + kick, fmat)
            box_ut(f"{leaf_name}_Top", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz1 - rail, iz1, fmat)
            box_ut(f"{leaf_name}_StileL", lu0, lu0 + rail, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, fmat)
            box_ut(f"{leaf_name}_StileR", lu1 - rail, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, fmat)
            box_ut(f"{leaf_name}_Glass", lu0 + rail, lu1 - rail, t_center - 0.008, t_center + 0.008, iz0 + kick, iz1 - rail, mats["glass"])
        else:
            box_ut(f"{leaf_name}_Panel", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz1, mats["galv_steel"])

        hu = lu1 - 0.10 if hinge_at_u0 else lu0 + 0.10
        hz = iz0 + 1.05
        box_ut(f"{leaf_name}_PushF", hu - 0.018, hu + 0.018, t_center - 0.06, t_center - 0.024, hz - 0.18, hz + 0.18, mats["brass"])
        box_ut(f"{leaf_name}_PushB", hu - 0.018, hu + 0.018, t_center + 0.024, t_center + 0.06, hz - 0.18, hz + 0.18, mats["brass"])

    if double:
        mid = 0.5 * (iu0 + iu1)
        make_leaf("LeafL", iu0 + 0.004, mid - 0.004, hinge_at_u0=True)
        make_leaf("LeafR", mid + 0.004, iu1 - 0.004, hinge_at_u0=False)
    else:
        make_leaf("Leaf", iu0 + 0.004, iu1 - 0.004, hinge_at_u0=True)


# ==============================================================================
# 1. Exterior Shell, Checkerboard Floor, Classic Parapet & Facade
# ==============================================================================
def build_checkerboard_floor(col, mats):
    """Build single manifold checkerboard tile floor (X: -5.76..5.76, Y: -4.26..4.26)."""
    nx, ny = 24, 18
    x0, x1 = -5.76, 5.76
    y0, y1 = -4.26, 4.26
    dx = (x1 - x0) / nx
    dy = (y1 - y0) / ny

    bm = bmesh.new()
    v_bot = [[bm.verts.new((x0 + i * dx, y0 + j * dy, -0.012)) for j in range(ny + 1)] for i in range(nx + 1)]
    v_top = [[bm.verts.new((x0 + i * dx, y0 + j * dy, 0.0)) for j in range(ny + 1)] for i in range(nx + 1)]

    for i in range(nx):
        for j in range(ny):
            f = bm.faces.new([v_top[i][j], v_top[i + 1][j], v_top[i + 1][j + 1], v_top[i][j + 1]])
            f.material_index = (i + j) % 2
            fb = bm.faces.new([v_bot[i][j], v_bot[i][j + 1], v_bot[i + 1][j + 1], v_bot[i + 1][j]])
            fb.material_index = 1

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    mesh = bpy.data.meshes.new("GF_Floor_CheckerTile_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new("GF_Floor_CheckerTile", mesh)
    obj.data.materials.append(mats["tile_cream"])
    obj.data.materials.append(mats["tile_slate"])
    link_obj(obj, col)


def build_structure(mats, cols):
    ext = cols["ext"]
    intr = cols["int"]
    dw = cols["dw"]

    # Sidewalk Apron & Curb
    create_box("Sidewalk_Front", -7.4, 7.4, -7.5, -4.5, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Back", -7.4, 7.4, 4.5, 5.3, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Left", -7.4, -6.0, -4.5, 4.5, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Right", 6.0, 7.4, -4.5, 4.5, -0.15, 0.0, mats["concrete"], ext)
    create_box("Sidewalk_Curb", -7.4, 7.4, -7.72, -7.5, -0.18, 0.02, mats["curb"], ext, bevel=0.015)

    # Foundation Slab & Checkerboard Floor
    create_box("GF_Slab_Base", -6.0, 6.0, -4.5, 4.5, -0.15, -0.015, mats["concrete"], ext)
    build_checkerboard_floor(intr, mats)

    # Ceiling & Roof Deck (Z: 4.20..4.42)
    create_box("Ceiling_Slab", -6.0, 6.0, -4.5, 4.5, 4.20, 4.42, mats["plaster_int"], intr)
    create_box("Roof_Membrane", -5.80, 5.80, -4.30, 4.30, 4.42, 4.50, mats["roof_tar"], ext)

    # Exterior Walls (0.24m thick, Z: 0.0..4.20)
    front_openings = [
        (-5.20, -1.95, 0.78, 2.80),  # Left display window
        (-1.35, 1.35, 0.00, 2.80),   # Double entrance doors
        (1.95, 5.20, 0.78, 2.80),    # Right display window
    ]
    build_wall_with_openings(
        "Ext_Wall_Front", "X", -6.0, 6.0, -4.50, -4.26, 0.0, 4.20,
        front_openings, mats["brick_heritage"], mats["plaster_int"], ext
    )

    back_openings = [
        (3.40, 5.00, 0.00, 2.35),    # Back service double door
    ]
    build_wall_with_openings(
        "Ext_Wall_Back", "X", -6.0, 6.0, 4.26, 4.50, 0.0, 4.20,
        back_openings, mats["plaster_int"], mats["brick_heritage"], ext
    )

    left_openings = [
        (-3.55, -1.15, 0.85, 2.75),  # Front-left window
        (0.45, 2.85, 2.35, 3.45),    # Clerestory window
    ]
    build_wall_with_openings(
        "Ext_Wall_Left", "Y", -4.26, 4.26, -6.0, -5.76, 0.0, 4.20,
        left_openings, mats["brick_heritage"], mats["plaster_int"], ext
    )

    right_openings = [
        (-3.55, -1.15, 0.85, 2.75),  # Front-right window
        (0.45, 2.85, 2.35, 3.45),    # Clerestory window
    ]
    build_wall_with_openings(
        "Ext_Wall_Right", "Y", -4.26, 4.26, 5.76, 6.0, 0.0, 4.20,
        right_openings, mats["plaster_int"], mats["brick_heritage"], ext
    )

    # Classic Storefront Timber/Steel Surround (Willow Green) on Front Wall
    create_box("Ext_SF_Pilaster_L", -6.04, -5.20, -4.55, -4.50, 0.0, 3.40, mats["willow_green"], ext)
    create_box("Ext_SF_Base_L", -5.20, -1.95, -4.54, -4.50, 0.0, 0.78, mats["willow_green"], ext)
    create_box("Ext_SF_Pilaster_MidL", -1.95, -1.35, -4.55, -4.50, 0.0, 3.40, mats["willow_green"], ext)
    create_box("Ext_SF_Pilaster_MidR", 1.35, 1.95, -4.55, -4.50, 0.0, 3.40, mats["willow_green"], ext)
    create_box("Ext_SF_Base_R", 1.95, 5.20, -4.54, -4.50, 0.0, 0.78, mats["willow_green"], ext)
    create_box("Ext_SF_Pilaster_R", 5.20, 6.04, -4.55, -4.50, 0.0, 3.40, mats["willow_green"], ext)
    create_box("Ext_SF_FriezeHeader", -6.04, 6.04, -4.56, -4.50, 2.80, 3.45, mats["willow_green"], ext)

    # Decorative vertical pilaster flutes & limestone plinths
    for px in [-5.62, -1.65, 1.65, 5.62]:
        create_box(f"Ext_PilasterCap_{px:.2f}", px - 0.24, px + 0.24, -4.60, -4.52, 3.22, 3.36, mats["cream_trim"], ext, bevel=0.01)
        create_box(f"Ext_PilasterBase_{px:.2f}", px - 0.24, px + 0.24, -4.59, -4.52, 0.0, 0.36, mats["limestone"], ext, bevel=0.01)

    # Limestone Wainscot on Left, Right, Back
    create_box("Ext_Wainscot_L", -6.04, -6.00, -4.50, 4.54, 0.0, 0.80, mats["limestone"], ext)
    create_box("Ext_Wainscot_R", 6.00, 6.04, -4.50, 4.54, 0.0, 0.80, mats["limestone"], ext)
    create_box("Ext_Wainscot_B_L", -6.04, 3.40, 4.50, 4.54, 0.0, 0.80, mats["limestone"], ext)
    create_box("Ext_Wainscot_B_R", 5.00, 6.04, 4.50, 4.54, 0.0, 0.80, mats["limestone"], ext)

    # Classic Parapet Walls & Stepped Central Pediment (Z: 4.20..6.20)
    create_box("Parapet_Front", -6.0, 6.0, -4.50, -4.24, 4.20, 5.30, mats["brick_heritage"], ext)
    create_box("Parapet_Back", -6.0, 6.0, 4.24, 4.50, 4.20, 5.00, mats["brick_heritage"], ext)
    create_box("Parapet_Left", -6.0, -5.74, -4.24, 4.24, 4.20, 5.05, mats["brick_heritage"], ext)
    create_box("Parapet_Right", 5.74, 6.0, -4.24, 4.24, 4.20, 5.05, mats["brick_heritage"], ext)

    # Stepped Central Pediment on Front Parapet
    create_box("Pediment_Lower", -3.40, 3.40, -4.52, -4.22, 5.30, 5.95, mats["brick_heritage"], ext)
    create_box("Pediment_Top", -1.90, 1.90, -4.52, -4.22, 5.95, 6.32, mats["brick_heritage"], ext)

    # Limestone Belt Cornices & Coping Caps
    create_box("Ext_BeltCornice_F", -6.12, 6.12, -4.64, -4.50, 4.14, 4.34, mats["limestone"], ext, bevel=0.015)
    create_box("Ext_BeltCornice_L", -6.12, -6.00, -4.50, 4.54, 4.14, 4.34, mats["limestone"], ext, bevel=0.015)
    create_box("Ext_BeltCornice_R", 6.00, 6.12, -4.50, 4.54, 4.14, 4.34, mats["limestone"], ext, bevel=0.015)
    create_box("Ext_BeltCornice_B", -6.12, 6.12, 4.50, 4.62, 4.14, 4.34, mats["limestone"], ext, bevel=0.015)

    create_box("Parapet_Coping_FL", -6.08, -3.40, -4.58, -4.18, 5.30, 5.44, mats["limestone"], ext, bevel=0.015)
    create_box("Parapet_Coping_FR", 3.40, 6.08, -4.58, -4.18, 5.30, 5.44, mats["limestone"], ext, bevel=0.015)
    create_box("Parapet_Coping_PedL", -3.48, -1.90, -4.58, -4.18, 5.95, 6.08, mats["limestone"], ext, bevel=0.015)
    create_box("Parapet_Coping_PedR", 1.90, 3.48, -4.58, -4.18, 5.95, 6.08, mats["limestone"], ext, bevel=0.015)
    create_box("Parapet_Coping_PedTop", -1.98, 1.98, -4.58, -4.18, 6.32, 6.46, mats["limestone"], ext, bevel=0.015)
    create_box("Parapet_Coping_B", -6.08, 6.08, 4.18, 4.58, 5.00, 5.12, mats["limestone"], ext, bevel=0.012)
    create_box("Parapet_Coping_L", -6.08, -5.70, -4.18, 4.18, 5.05, 5.17, mats["limestone"], ext, bevel=0.012)
    create_box("Parapet_Coping_R", 5.70, 6.08, -4.18, 4.18, 5.05, 5.17, mats["limestone"], ext, bevel=0.012)

    # Rooftop HVAC & Skylight Hood (for complete 360° silhouette)
    create_box("Roof_HVAC_Unit", 2.20, 3.80, 1.20, 2.60, 4.50, 5.15, mats["galv_steel"], ext, bevel=0.02)
    create_box("Roof_Skylight_Frame", -2.20, 0.80, -0.80, 1.20, 4.50, 4.78, mats["dark_steel"], ext)
    create_box("Roof_Skylight_Cap", -2.10, 0.70, -0.70, 1.10, 4.78, 4.92, mats["glass"], ext)

    # Interior Accent Wainscoting & Deli Tile Backdrop
    create_box("Int_Wainscot_Back", -5.76, 5.76, 4.22, 4.26, 0.0, 1.15, mats["willow_green"], intr)
    create_box("Int_Deli_TileWall", -5.76, -1.40, 4.21, 4.26, 1.15, 3.60, mats["tile_deli"], intr)

    # Windows & Doors
    build_window("Win_Front_L", "X", -5.20, -1.95, -4.38, 0.78, 2.80, mats, dw, mullions_u=2, mullions_z=1)
    build_window("Win_Front_R", "X", 1.95, 5.20, -4.38, 0.78, 2.80, mats, dw, mullions_u=2, mullions_z=1)
    build_door("Door_Front_Main", "X", -1.35, 1.35, -4.38, 0.00, 2.80, mats, dw, double=True, glazed=True)

    build_window("Win_Left_Main", "Y", -3.55, -1.15, -5.88, 0.85, 2.75, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_Left_High", "Y", 0.45, 2.85, -5.88, 2.35, 3.45, mats, dw, mullions_u=2, mullions_z=0)
    build_window("Win_Right_Main", "Y", -3.55, -1.15, 5.88, 0.85, 2.75, mats, dw, mullions_u=1, mullions_z=1)
    build_window("Win_Right_High", "Y", 0.45, 2.85, 5.88, 2.35, 3.45, mats, dw, mullions_u=2, mullions_z=0)

    build_door("Door_Back_Service", "X", 3.40, 5.00, 4.38, 0.00, 2.35, mats, dw, double=True, glazed=False, frame_mat=mats["dark_steel"])
    create_box("Back_LoadingStep", 3.20, 5.20, 4.50, 5.15, -0.15, 0.02, mats["concrete"], ext)


# ==============================================================================
# 2. Classic Facade Details: Awning, "WILLOW MARKT" Sign, Pediment Crest & Lamps
# ==============================================================================
def build_facade_details(mats, cols):
    ext = cols["ext"]

    # Classic Striped Canvas Awning (X: -5.45..5.45, Y: -5.60..-4.52, Z: 2.85..3.32)
    num_stripes = 22
    x_start, x_end = -5.45, 5.45
    sw = (x_end - x_start) / num_stripes
    for i in range(num_stripes):
        sx0 = x_start + i * sw
        sx1 = sx0 + sw
        smat = mats["awning_green"] if i % 2 == 0 else mats["awning_cream"]
        abm = bmesh.new()
        v0 = abm.verts.new((sx0, -4.52, 3.32))
        v1 = abm.verts.new((sx1, -4.52, 3.32))
        v2 = abm.verts.new((sx1, -5.60, 2.88))
        v3 = abm.verts.new((sx0, -5.60, 2.88))
        v4 = abm.verts.new((sx0, -4.52, 3.28))
        v5 = abm.verts.new((sx1, -4.52, 3.28))
        v6 = abm.verts.new((sx1, -5.60, 2.84))
        v7 = abm.verts.new((sx0, -5.60, 2.84))
        v8 = abm.verts.new((sx0, -5.60, 2.66))
        v9 = abm.verts.new((sx1, -5.60, 2.66))
        v10 = abm.verts.new((sx1, -5.58, 2.66))
        v11 = abm.verts.new((sx0, -5.58, 2.66))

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

    for ax in [-5.35, -1.75, 1.75, 5.35]:
        create_box(f"Awning_Arm_{ax:.2f}", ax - 0.025, ax + 0.025, -5.45, -4.52, 2.84, 2.88, mats["dark_steel"], ext)

    # Main Storefront Signboard "WILLOW MARKT" (Z: 3.48..4.08 above awning)
    create_box("Sign_Main_BrassRim", -2.92, 2.92, -4.64, -4.54, 3.46, 4.10, mats["brass"], ext, bevel=0.01)
    create_box("Sign_Main_Board", -2.86, 2.86, -4.66, -4.58, 3.50, 4.06, mats["willow_green"], ext, bevel=0.008)
    create_3d_text(
        "Sign_Text_WillowMarkt",
        "WILLOW MARKT",
        location=(0.0, -4.68, 3.78),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.38,
        extrude=0.024,
        mat=mats["cream_trim"],
        col=ext,
    )

    # Central Pediment Heritage Medallion ("WILLOW CITY CHAIN" / "W")
    create_cylinder("Pediment_Crest_Ring", (0.0, -4.56, 5.38), 0.56, 0.07, 32, mats["brass"], ext, axis="Y")
    create_cylinder("Pediment_Crest_Disc", (0.0, -4.58, 5.38), 0.50, 0.06, 32, mats["willow_green"], ext, axis="Y")
    create_3d_text(
        "Pediment_Crest_W",
        "W",
        location=(0.0, -4.62, 5.42),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.42,
        extrude=0.02,
        mat=mats["brass"],
        col=ext,
    )
    create_3d_text(
        "Pediment_Crest_Sub",
        "EST. WILLOW CITY",
        location=(0.0, -4.56, 4.66),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.17,
        extrude=0.015,
        mat=mats["limestone"],
        col=ext,
    )

    # Classic Projecting Blade Sign on Front-Left Corner
    create_box("BladeSign_ArmTop", -6.78, -6.00, -4.52, -4.46, 3.58, 3.63, mats["dark_steel"], ext)
    create_box("BladeSign_ArmBot", -6.78, -6.00, -4.52, -4.46, 2.86, 2.91, mats["dark_steel"], ext)
    create_box("BladeSign_Board", -6.74, -6.10, -4.51, -4.47, 2.92, 3.57, mats["willow_green"], ext, bevel=0.01)
    create_3d_text(
        "BladeSign_TextF",
        "MARKT",
        location=(-6.42, -4.52, 3.24),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.14,
        extrude=0.012,
        mat=mats["brass"],
        col=ext,
    )

    # Classic Wall Lantern Sconces flanking Facade
    for idx, lx in enumerate([-5.62, -1.65, 1.65, 5.62]):
        create_box(f"Sconce_Plate_{idx}", lx - 0.06, lx + 0.06, -4.60, -4.54, 3.48, 3.66, mats["dark_steel"], ext)
        create_box(f"Sconce_Arm_{idx}", lx - 0.02, lx + 0.02, -4.82, -4.58, 3.56, 3.60, mats["dark_steel"], ext)
        create_cylinder(f"Sconce_Cap_{idx}", (lx, -4.82, 3.55), 0.09, 0.05, 12, mats["brass"], ext)
        create_sphere(f"Sconce_Bulb_{idx}", (lx, -4.82, 3.45), 0.06, 12, 8, mats["bulb_warm"], ext)


# ==============================================================================
# 3. Front Barrier Grille ("Gitter") & Mounted "COMING SOON" Sign
# ==============================================================================
def build_front_grille_and_sign(mats, cols):
    """
    Constructs a steel security barrier grille ("Gitter") on the sidewalk in front
    of the Willow Markt facade (Y = -6.05, with side returns back to the building),
    plus a bolted "COMING SOON" sign right on the center gate.
    """
    gr = cols["grille"]

    y_front = -6.05
    h_fence = 1.98
    post_xs = [-5.85, -3.90, -1.95, 0.0, 1.95, 3.90, 5.85]

    # 1. Weighted Concrete/Steel Base Feet & Main Posts along Front Line
    for i, px in enumerate(post_xs):
        create_box(f"Grille_Foot_{i}", px - 0.14, px + 0.14, y_front - 0.24, y_front + 0.24, 0.0, 0.13, mats["curb"], gr, bevel=0.015)
        create_box(f"Grille_Post_{i}", px - 0.035, px + 0.035, y_front - 0.035, y_front + 0.035, 0.13, h_fence, mats["dark_steel"], gr)
        create_sphere(f"Grille_Finial_{i}", (px, y_front, h_fence + 0.045), 0.05, 12, 8, mats["brass"], gr)

    # 2. Horizontal Frame Rails & Vertical Grille Bars ("Gitter") across 6 Front Bays
    for b_idx in range(len(post_xs) - 1):
        bx0 = post_xs[b_idx] + 0.035
        bx1 = post_xs[b_idx + 1] - 0.035
        # Top, Mid, Bottom horizontal steel rails
        create_box(f"Grille_RailBot_{b_idx}", bx0, bx1, y_front - 0.025, y_front + 0.025, 0.20, 0.26, mats["dark_steel"], gr)
        create_box(f"Grille_RailMid_{b_idx}", bx0, bx1, y_front - 0.022, y_front + 0.022, 1.02, 1.07, mats["dark_steel"], gr)
        create_box(f"Grille_RailTop_{b_idx}", bx0, bx1, y_front - 0.025, y_front + 0.025, h_fence - 0.10, h_fence - 0.04, mats["dark_steel"], gr)

        # Vertical bars (every ~0.16m so interior remains clearly visible through the grille)
        n_bars = 11
        for k in range(1, n_bars):
            vx = bx0 + (bx1 - bx0) * k / n_bars
            create_box(
                f"Grille_VBar_{b_idx}_{k}",
                vx - 0.011, vx + 0.011,
                y_front - 0.011, y_front + 0.011,
                0.26, h_fence - 0.10,
                mats["galv_steel"], gr
            )

        # Horizontal cross-wires to give unmistakable wire-grille ("Gitter") texture
        for hz in [0.58, 1.48]:
            create_box(
                f"Grille_HWire_{b_idx}_{hz:.2f}",
                bx0, bx1,
                y_front - 0.008, y_front + 0.008,
                hz - 0.008, hz + 0.008,
                mats["galv_steel"], gr
            )

    # 3. Side Return Grille Panels (connecting front fence back toward storefront corners)
    for side, sx in [("L", -5.85), ("R", 5.85)]:
        y_back = -4.68
        create_box(f"Grille_Foot_{side}_Back", sx - 0.14, sx + 0.14, y_back - 0.20, y_back + 0.20, 0.0, 0.13, mats["curb"], gr, bevel=0.015)
        create_box(f"Grille_Post_{side}_Back", sx - 0.035, sx + 0.035, y_back - 0.035, y_back + 0.035, 0.13, h_fence, mats["dark_steel"], gr)
        create_sphere(f"Grille_Finial_{side}_Back", (sx, y_back, h_fence + 0.045), 0.05, 12, 8, mats["brass"], gr)

        for rz, rh in [(0.20, 0.26), (1.02, 1.07), (h_fence - 0.10, h_fence - 0.04)]:
            create_box(f"Grille_SideRail_{side}_{rz:.2f}", sx - 0.022, sx + 0.022, y_front + 0.035, y_back - 0.035, rz, rh, mats["dark_steel"], gr)
        for k in range(1, 8):
            vy = y_front + (y_back - y_front) * k / 8.0
            create_box(f"Grille_SideBar_{side}_{k}", sx - 0.011, sx + 0.011, vy - 0.011, vy + 0.011, 0.26, h_fence - 0.10, mats["galv_steel"], gr)

    # 4. Padlock & Latch Plate at Center Post (X = 0.0)
    create_box("Grille_LatchPlate", -0.11, 0.11, y_front - 0.055, y_front - 0.035, 0.96, 1.12, mats["dark_steel"], gr)
    create_box("Grille_Padlock_Body", -0.04, 0.04, y_front - 0.08, y_front - 0.05, 0.88, 0.98, mats["brass"], gr, bevel=0.005)

    # 5. Mounted "COMING SOON" Sign strapped/bolted onto the Front Grille
    # Centered right in front of the entrance at X: -1.60..1.60, Z: 1.08..1.88
    y_sign_back = y_front - 0.04
    y_sign_front = y_front - 0.09
    # Mounting steel straps / brackets gripping the grille bars
    for bx in [-1.25, -0.45, 0.45, 1.25]:
        create_box(f"ComingSoon_Bracket_{bx:.2f}", bx - 0.03, bx + 0.03, y_sign_back, y_front + 0.035, 1.14, 1.20, mats["dark_steel"], gr)
        create_box(f"ComingSoon_BracketTop_{bx:.2f}", bx - 0.03, bx + 0.03, y_sign_back, y_front + 0.035, 1.76, 1.82, mats["dark_steel"], gr)

    # Sign Board with Brass Border + Cream Inner Frame + Willow Green Face
    create_box("ComingSoon_FrameBrass", -1.62, 1.62, y_sign_front + 0.01, y_sign_back, 1.06, 1.90, mats["brass"], gr, bevel=0.01)
    create_box("ComingSoon_BoardCream", -1.56, 1.56, y_sign_front + 0.005, y_sign_back - 0.005, 1.11, 1.85, mats["cream_trim"], gr, bevel=0.006)
    create_box("ComingSoon_BoardGreen", -1.50, 1.50, y_sign_front, y_sign_back - 0.01, 1.16, 1.80, mats["willow_green"], gr, bevel=0.005)

    # Bold 3D Text: "COMING SOON" + small header "WILLOW MARKT"
    create_3d_text(
        "ComingSoon_HeaderText",
        "WILLOW MARKT",
        location=(0.0, y_sign_front - 0.012, 1.67),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.14,
        extrude=0.014,
        mat=mats["sign_yellow"],
        col=gr,
    )
    create_3d_text(
        "ComingSoon_MainText",
        "COMING SOON",
        location=(0.0, y_sign_front - 0.018, 1.38),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.33,
        extrude=0.022,
        mat=mats["cream_trim"],
        col=gr,
    )


# ==============================================================================
# 4. Supermarket Interior: Produce, Shelves (Regale), Coolers, Deli, Checkouts (Kasse)
# ==============================================================================
def build_supermarket_interior(mats, cols):
    furn = cols["furn"]
    props = cols["props"]

    prod_mats = [
        mats["prod_red"],
        mats["prod_blue"],
        mats["prod_yellow"],
        mats["prod_green"],
        mats["prod_orange"],
        mats["prod_cream"],
        mats["prod_purple"],
    ]

    # --------------------------------------------------------------------------
    # A. Entrance Mat, Shopping Carts (Einkaufswagen) & Baskets
    # --------------------------------------------------------------------------
    create_box("Entrance_Mat", -1.30, 1.30, -4.22, -3.55, 0.0, 0.012, mats["rubber_black"], props)

    def make_shopping_cart(prefix, cx, cy):
        # 4 caster wheels
        for wx in [-0.21, 0.21]:
            for wy in [-0.30, 0.28]:
                create_cylinder(f"{prefix}_Wheel_{wx:.2f}_{wy:.2f}", (cx + wx, cy + wy, 0.045), 0.045, 0.025, 10, mats["rubber_black"], props, axis="X")
        # Base frame
        create_box(f"{prefix}_BaseL", cx - 0.22, cx - 0.19, cy - 0.34, cy + 0.32, 0.09, 0.13, mats["chrome"], props)
        create_box(f"{prefix}_BaseR", cx + 0.19, cx + 0.22, cy - 0.34, cy + 0.32, 0.09, 0.13, mats["chrome"], props)
        create_box(f"{prefix}_BaseF", cx - 0.22, cx + 0.22, cy + 0.29, cy + 0.32, 0.09, 0.13, mats["chrome"], props)
        # Uprights
        for ux in [-0.21, 0.21]:
            create_box(f"{prefix}_PostB_{ux:.2f}", cx + ux - 0.015, cx + ux + 0.015, cy - 0.33, cy - 0.30, 0.13, 0.96, mats["chrome"], props)
            create_box(f"{prefix}_PostF_{ux:.2f}", cx + ux - 0.015, cx + ux + 0.015, cy + 0.24, cy + 0.27, 0.13, 0.84, mats["chrome"], props)
        # Wire basket frame (bottom + top rim + side bars)
        create_box(f"{prefix}_BasketBot", cx - 0.23, cx + 0.23, cy - 0.31, cy + 0.32, 0.44, 0.47, mats["chrome"], props)
        create_box(f"{prefix}_RimF", cx - 0.25, cx + 0.25, cy + 0.31, cy + 0.34, 0.82, 0.85, mats["chrome"], props)
        create_box(f"{prefix}_RimB", cx - 0.25, cx + 0.25, cy - 0.33, cy - 0.30, 0.88, 0.91, mats["chrome"], props)
        create_box(f"{prefix}_RimL", cx - 0.25, cx - 0.22, cy - 0.33, cy + 0.34, 0.84, 0.87, mats["chrome"], props)
        create_box(f"{prefix}_RimR", cx + 0.22, cx + 0.25, cy - 0.33, cy + 0.34, 0.84, 0.87, mats["chrome"], props)
        # Basket vertical ribs
        for ry in [-0.18, -0.02, 0.14]:
            create_box(f"{prefix}_RibL_{ry:.2f}", cx - 0.245, cx - 0.23, cy + ry - 0.01, cy + ry + 0.01, 0.47, 0.84, mats["chrome"], props)
            create_box(f"{prefix}_RibR_{ry:.2f}", cx + 0.23, cx + 0.245, cy + ry - 0.01, cy + ry + 0.01, 0.47, 0.84, mats["chrome"], props)
        # Green push handle
        create_cylinder(f"{prefix}_Handle", (cx, cy - 0.35, 0.96), 0.022, 0.48, 10, mats["willow_green"], props, axis="X")

    # Nested row of 3 shopping carts by left entrance
    for i in range(3):
        make_shopping_cart(f"Cart_{i+1}", -1.38 + i * 0.0, -3.72 + i * 0.38)

    # Shopping Basket Stack on stand (right side of entrance)
    create_box("BasketStand_Base", 0.95, 1.45, -3.90, -3.48, 0.0, 0.08, mats["dark_steel"], props)
    for b in range(5):
        bz = 0.08 + b * 0.085
        create_box(f"Basket_{b+1}", 1.00, 1.40, -3.86, -3.52, bz, bz + 0.075, mats["willow_green_light"], props, bevel=0.008)

    # --------------------------------------------------------------------------
    # B. Fresh Produce Island & Bakery Rack (Front-Left, visible through front window!)
    # --------------------------------------------------------------------------
    # Produce Island Table (X: -4.90..-2.50, Y: -3.50..-2.25)
    create_box("Produce_Base", -4.85, -2.55, -3.45, -2.30, 0.0, 0.72, mats["oak"], furn, bevel=0.01)
    create_box("Produce_TopRim", -4.92, -2.48, -3.52, -2.23, 0.72, 0.80, mats["willow_green"], furn)
    # Center chalkboard sign post
    create_box("Produce_SignPost", -3.73, -3.67, -2.90, -2.84, 0.80, 1.42, mats["dark_steel"], props)
    create_box("Produce_SignFrame", -4.15, -3.25, -2.91, -2.83, 1.24, 1.56, mats["oak"], props, bevel=0.008)
    create_box("Produce_SignBoard", -4.10, -3.30, -2.92, -2.82, 1.28, 1.52, mats["chalkboard"], props)

    # Produce Crates & Fruit Piles (6 crates: 3x2)
    crate_fruits = [
        mats["prod_red"],     # Apples
        mats["prod_orange"],  # Oranges
        mats["prod_yellow"],  # Lemons / Bananas
        mats["prod_green"],   # Limes / Greens
        mats["prod_red"],     # Tomatoes
        mats["prod_purple"],  # Plums / Eggplant
    ]
    for ci in range(3):
        for cj in range(2):
            cx0 = -4.80 + ci * 0.74
            cx1 = cx0 + 0.66
            cy0 = -3.40 + cj * 0.56
            cy1 = cy0 + 0.48
            create_box(f"Produce_Crate_{ci}_{cj}", cx0, cx1, cy0, cy1, 0.78, 0.90, mats["crate_wood"], props, bevel=0.005)
            fmat = crate_fruits[ci + cj * 3]
            for fx in range(4):
                for fy in range(3):
                    px = cx0 + 0.11 + fx * 0.145
                    py = cy0 + 0.10 + fy * 0.135
                    create_sphere(f"Fruit_{ci}_{cj}_{fx}_{fy}", (px, py, 0.92), 0.058, 10, 6, fmat, props)

    # Bakery Wood Rack along Left Front Wall (X: -5.74..-5.15, Y: -3.95..-1.95)
    create_box("Bakery_Rack_Back", -5.74, -5.68, -3.95, -1.95, 0.0, 2.05, mats["walnut"], furn)
    create_box("Bakery_Rack_Base", -5.68, -5.15, -3.95, -1.95, 0.0, 0.42, mats["oak"], furn)
    for sz in [0.68, 1.08, 1.48]:
        create_box(f"Bakery_Shelf_{sz:.2f}", -5.68, -5.18, -3.92, -1.98, sz, sz + 0.035, mats["oak"], furn)
        for bi in range(4):
            by = -3.72 + bi * 0.46
            create_sphere(f"Bread_{sz:.2f}_{bi}", (-5.44, by, sz + 0.09), 0.11, 10, 8, mats["prod_brown"], props, scale=(0.8, 1.4, 0.65))
    create_box("Bakery_Header", -5.70, -5.14, -3.95, -1.95, 1.85, 2.08, mats["willow_green"], furn)

    # --------------------------------------------------------------------------
    # C. 3 Central Stocked Supermarket Gondola Aisles ("Regale")
    # --------------------------------------------------------------------------
    def build_gondola_aisle(aisle_idx, gx_center, y_start, y_end):
        # Central spine + base plinth + 4 shelves on both left & right faces + endcaps
        create_box(f"Gondola_{aisle_idx}_Spine", gx_center - 0.03, gx_center + 0.03, y_start, y_end, 0.0, 1.98, mats["dark_steel"], furn)
        create_box(f"Gondola_{aisle_idx}_Base", gx_center - 0.44, gx_center + 0.44, y_start, y_end, 0.0, 0.18, mats["willow_green"], furn)
        create_box(f"Gondola_{aisle_idx}_TopCap", gx_center - 0.08, gx_center + 0.08, y_start, y_end, 1.98, 2.05, mats["cream_trim"], furn)

        shelf_zs = [0.20, 0.62, 1.04, 1.46]
        for s_idx, sz in enumerate(shelf_zs):
            # Left & right shelf decks
            create_box(f"Gondola_{aisle_idx}_ShelfL_{s_idx}", gx_center - 0.43, gx_center - 0.03, y_start, y_end, sz, sz + 0.03, mats["cream_trim"], furn)
            create_box(f"Gondola_{aisle_idx}_ShelfR_{s_idx}", gx_center + 0.03, gx_center + 0.43, y_start, y_end, sz, sz + 0.03, mats["cream_trim"], furn)
            # Green price tag rail along edges
            create_box(f"Gondola_{aisle_idx}_TagL_{s_idx}", gx_center - 0.44, gx_center - 0.425, y_start, y_end, sz - 0.005, sz + 0.035, mats["willow_green"], props)
            create_box(f"Gondola_{aisle_idx}_TagR_{s_idx}", gx_center + 0.425, gx_center + 0.44, y_start, y_end, sz - 0.005, sz + 0.035, mats["willow_green"], props)

            # Populate products cleanly along each shelf
            n_slots = 11
            slot_step = (y_end - y_start - 0.16) / n_slots
            for k in range(n_slots):
                if (k + s_idx + aisle_idx) % 7 == 0:
                    continue  # leave occasional realistic sold/gap spot
                py = y_start + 0.12 + k * slot_step
                pmat = prod_mats[(k * 3 + s_idx * 2 + aisle_idx) % len(prod_mats)]
                for side_idx, sx in enumerate([gx_center - 0.25, gx_center + 0.25]):
                    kind = (k + s_idx + side_idx) % 3
                    if kind == 0:
                        # Cereal / Pasta Box
                        create_box(
                            f"Prod_Box_{aisle_idx}_{s_idx}_{k}_{side_idx}",
                            sx - 0.10, sx + 0.10, py - 0.09, py + 0.09,
                            sz + 0.03, sz + 0.30, pmat, props
                        )
                    elif kind == 1:
                        # Tin Cans (pair front & back)
                        create_cylinder(
                            f"Prod_CanA_{aisle_idx}_{s_idx}_{k}_{side_idx}",
                            (sx - 0.06, py, sz + 0.115), 0.055, 0.17, 10, pmat, props
                        )
                        create_cylinder(
                            f"Prod_CanB_{aisle_idx}_{s_idx}_{k}_{side_idx}",
                            (sx + 0.06, py, sz + 0.115), 0.055, 0.17, 10, pmat, props
                        )
                    else:
                        # Beverage / Oil Bottle
                        create_cylinder(
                            f"Prod_Bot_{aisle_idx}_{s_idx}_{k}_{side_idx}",
                            (sx, py, sz + 0.145), 0.055, 0.23, 10, pmat, props
                        )

        # Front End-Cap Display (facing storefront windows at y_start)
        ey0, ey1 = y_start - 0.36, y_start
        create_box(f"Gondola_{aisle_idx}_EndCapBase", gx_center - 0.43, gx_center + 0.43, ey0, ey1, 0.0, 0.20, mats["willow_green"], furn)
        for esz in [0.22, 0.68, 1.14]:
            create_box(f"Gondola_{aisle_idx}_EndShelf_{esz:.2f}", gx_center - 0.42, gx_center + 0.42, ey0, ey1, esz, esz + 0.03, mats["cream_trim"], furn)
            for ex_i in range(3):
                ex = gx_center - 0.26 + ex_i * 0.26
                emat = prod_mats[(aisle_idx + ex_i + int(esz * 10)) % len(prod_mats)]
                create_box(f"EndProd_{aisle_idx}_{esz:.2f}_{ex_i}", ex - 0.09, ex + 0.09, ey0 + 0.05, ey1 - 0.05, esz + 0.03, esz + 0.29, emat, props)

    gondola_xs = [-3.85, -1.55, 0.75]
    for idx, gx in enumerate(gondola_xs, start=1):
        build_gondola_aisle(idx, gx, -1.05, 2.05)

    # Hanging Aisle Marker Signs above Aisles
    for idx, ax in enumerate([-2.70, -0.40, 1.90], start=1):
        create_box(f"AisleSign_RodL_{idx}", ax - 0.32, ax - 0.30, 0.35, 0.37, 2.95, 4.20, mats["chrome"], props)
        create_box(f"AisleSign_RodR_{idx}", ax + 0.30, ax + 0.32, 0.35, 0.37, 2.95, 4.20, mats["chrome"], props)
        create_box(f"AisleSign_Board_{idx}", ax - 0.42, ax + 0.42, 0.32, 0.40, 2.65, 3.05, mats["willow_green"], props, bevel=0.008)
        create_3d_text(
            f"AisleSign_NumF_{idx}",
            str(idx),
            location=(ax, 0.31, 2.85),
            rotation=(math.pi / 2.0, 0.0, 0.0),
            size=0.22,
            extrude=0.01,
            mat=mats["cream_trim"],
            col=props,
        )
        create_3d_text(
            f"AisleSign_NumB_{idx}",
            str(idx),
            location=(ax, 0.41, 2.85),
            rotation=(math.pi / 2.0, 0.0, math.pi),
            size=0.22,
            extrude=0.01,
            mat=mats["cream_trim"],
            col=props,
        )

    # --------------------------------------------------------------------------
    # D. Refrigerated Glass-Door Cooler Wall (Right Wall) & Island Freezer
    # --------------------------------------------------------------------------
    # 3 Linked Cooler Units along Right Wall (X: 5.05..5.74, Y: -0.90..3.45)
    create_box("Cooler_Header", 5.02, 5.74, -0.95, 3.50, 2.15, 2.45, mats["willow_green"], furn)
    create_box("Cooler_Base", 5.02, 5.74, -0.95, 3.50, 0.0, 0.32, mats["dark_steel"], furn)
    create_box("Cooler_Back", 5.66, 5.74, -0.95, 3.50, 0.32, 2.15, mats["cream_trim"], furn)
    create_box("Cooler_SideS", 5.02, 5.74, -0.95, -0.88, 0.0, 2.45, mats["dark_steel"], furn)
    create_box("Cooler_SideN", 5.02, 5.74, 3.43, 3.50, 0.0, 2.45, mats["dark_steel"], furn)

    # Internal cooler shelves + drinks + glowing light strip + 4 glass doors
    for sz in [0.35, 0.78, 1.21, 1.64]:
        create_box(f"Cooler_Shelf_{sz:.2f}", 5.14, 5.65, -0.88, 3.43, sz, sz + 0.025, mats["chrome"], furn)
        for dy_i in range(14):
            dy = -0.72 + dy_i * 0.29
            dmat = prod_mats[(dy_i + int(sz * 10)) % len(prod_mats)]
            create_cylinder(f"Cooler_Drink_{sz:.2f}_{dy_i}", (5.38, dy, sz + 0.14), 0.052, 0.22, 10, dmat, props)
    create_box("Cooler_LightStrip", 5.18, 5.28, -0.85, 3.40, 2.08, 2.13, mats["tube_cool"], props)

    n_doors = 4
    door_len = (3.43 - (-0.88)) / n_doors
    for d in range(n_doors):
        dy0 = -0.88 + d * door_len + 0.02
        dy1 = -0.88 + (d + 1) * door_len - 0.02
        create_box(f"Cooler_DoorFrameT_{d}", 5.04, 5.09, dy0, dy1, 2.08, 2.15, mats["dark_steel"], furn)
        create_box(f"Cooler_DoorFrameB_{d}", 5.04, 5.09, dy0, dy1, 0.32, 0.39, mats["dark_steel"], furn)
        create_box(f"Cooler_DoorFrameL_{d}", 5.04, 5.09, dy0, dy0 + 0.05, 0.39, 2.08, mats["dark_steel"], furn)
        create_box(f"Cooler_DoorFrameR_{d}", 5.04, 5.09, dy1 - 0.05, dy1, 0.39, 2.08, mats["dark_steel"], furn)
        create_box(f"Cooler_DoorGlass_{d}", 5.055, 5.075, dy0 + 0.05, dy1 - 0.05, 0.39, 2.08, mats["glass"], furn)
        create_box(f"Cooler_DoorHandle_{d}", 5.00, 5.04, dy0 + 0.07, dy0 + 0.10, 1.05, 1.42, mats["chrome"], props)

    # Island Freezer Chest (X: 2.55..3.75, Y: -0.25..1.85)
    create_box("Freezer_Body", 2.55, 3.75, -0.25, 1.85, 0.0, 0.86, mats["cream_trim"], furn, bevel=0.015)
    create_box("Freezer_Trim", 2.53, 3.77, -0.27, 1.87, 0.80, 0.88, mats["willow_green"], furn)
    create_box("Freezer_GlassTop", 2.65, 3.65, -0.15, 1.75, 0.86, 0.88, mats["glass"], furn)

    # --------------------------------------------------------------------------
    # E. Back Wall: Deli / Bakery Service Counter & Back Shelving
    # --------------------------------------------------------------------------
    # Deli Counter (X: -5.45..-1.65, Y: 2.85..3.60)
    create_box("Deli_Counter_Body", -5.45, -1.65, 2.85, 3.55, 0.0, 0.96, mats["willow_green"], furn)
    create_box("Deli_Counter_Top", -5.50, -1.60, 2.80, 3.60, 0.96, 1.03, mats["marble"], furn, bevel=0.008)
    create_box("Deli_GlassFront", -5.45, -1.65, 2.84, 2.87, 1.03, 1.48, mats["glass"], furn)
    create_box("Deli_GlassTop", -5.45, -1.65, 2.84, 3.22, 1.48, 1.50, mats["glass"], furn)
    for dx in [-5.44, -3.55, -1.66]:
        create_box(f"Deli_GlassPost_{dx:.2f}", dx - 0.02, dx + 0.02, 2.84, 3.22, 1.03, 1.49, mats["chrome"], furn)
    # Deli cheeses & breads inside display
    for di in range(5):
        cx = -5.10 + di * 0.72
        cmat = [mats["prod_yellow"], mats["prod_cream"], mats["prod_red"], mats["prod_brown"], mats["prod_yellow"]][di]
        create_cylinder(f"Deli_Cheese_{di}", (cx, 3.12, 1.09), 0.16, 0.11, 14, cmat, props)
    # Back prep counter & chalkboard menu
    create_box("Deli_BackPrep", -5.70, -1.55, 3.72, 4.22, 0.0, 0.90, mats["oak"], furn)
    create_box("Deli_MenuFrame", -4.60, -2.50, 4.18, 4.24, 1.85, 2.75, mats["oak"], props, bevel=0.01)
    create_box("Deli_MenuBoard", -4.52, -2.58, 4.16, 4.22, 1.93, 2.67, mats["chalkboard"], props)
    create_3d_text(
        "Deli_MenuTitle",
        "DELI & FRESH",
        location=(-3.55, 4.14, 2.48),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.14,
        extrude=0.008,
        mat=mats["cream_trim"],
        col=props,
    )

    # Back Wall Dry Shelving (X: -1.10..2.70, Y: 3.76..4.24)
    create_box("BackShelf_Unit", -1.10, 2.70, 3.78, 4.24, 0.0, 0.18, mats["willow_green"], furn)
    for bsz in [0.20, 0.72, 1.24, 1.76]:
        create_box(f"BackShelf_Tier_{bsz:.2f}", -1.10, 2.70, 3.78, 4.22, bsz, bsz + 0.035, mats["oak"], furn)
        for bi in range(8):
            bx = -0.88 + bi * 0.44
            bmat = prod_mats[(bi + int(bsz * 10)) % len(prod_mats)]
            create_box(f"BackBulk_{bsz:.2f}_{bi}", bx - 0.14, bx + 0.14, 3.84, 4.14, bsz + 0.035, bsz + 0.34, bmat, props)

    # --------------------------------------------------------------------------
    # F. Checkout Lanes ("Kasse" 1 & 2, Front-Right X: 1.90..5.10, Y: -3.95..-1.85)
    # --------------------------------------------------------------------------
    def build_checkout_lane(lane_num, cx):
        y0, y1 = -3.80, -1.78
        # Counter body (Y: -3.80..-1.78, X: cx-0.34..cx+0.34)
        create_box(f"Checkout_{lane_num}_Body", cx - 0.34, cx + 0.34, y0, y1, 0.0, 0.86, mats["willow_green"], furn, bevel=0.008)
        create_box(f"Checkout_{lane_num}_Plinth", cx - 0.32, cx + 0.32, y0 + 0.02, y1 - 0.02, 0.0, 0.10, mats["dark_steel"], furn)
        create_box(f"Checkout_{lane_num}_Top", cx - 0.36, cx + 0.36, y0 - 0.02, y1 + 0.02, 0.86, 0.90, mats["oak"], furn, bevel=0.006)

        # Conveyor Belt (rear half Y: -2.65..-1.82)
        create_box(f"Checkout_{lane_num}_Belt", cx - 0.24, cx + 0.24, -2.68, -1.82, 0.90, 0.925, mats["rubber_black"], props)
        create_box(f"Checkout_{lane_num}_BeltRailL", cx - 0.27, cx - 0.24, -2.68, -1.82, 0.90, 0.94, mats["chrome"], props)
        create_box(f"Checkout_{lane_num}_BeltRailR", cx + 0.24, cx + 0.27, -2.68, -1.82, 0.90, 0.94, mats["chrome"], props)
        # Next-customer divider bar + items on belt
        create_box(f"Checkout_{lane_num}_Divider", cx - 0.20, cx + 0.20, -2.28, -2.24, 0.925, 0.955, mats["cream_trim"], props)
        create_box(f"Checkout_{lane_num}_BeltBox", cx - 0.08, cx + 0.08, -2.12, -1.96, 0.925, 1.12, mats["prod_red"], props)
        create_cylinder(f"Checkout_{lane_num}_BeltBottle", (cx - 0.12, -2.48, 1.03), 0.048, 0.21, 10, mats["prod_blue"], props)

        # Scanner Plate & Cash Register / POS (mid section Y: -3.12..-2.68)
        create_box(f"Checkout_{lane_num}_Scanner", cx - 0.16, cx + 0.16, -2.92, -2.70, 0.90, 0.915, mats["chrome"], props)
        create_box(f"Checkout_{lane_num}_CashDrawer", cx + 0.02, cx + 0.34, -3.26, -2.84, 0.90, 1.01, mats["dark_steel"], props)
        # POS Monitor & Stand
        create_box(f"Checkout_{lane_num}_POSStand", cx + 0.15, cx + 0.21, -3.08, -3.02, 1.01, 1.24, mats["dark_steel"], props)
        create_box(f"Checkout_{lane_num}_POSScreen", cx + 0.04, cx + 0.32, -3.10, -3.05, 1.20, 1.42, mats["dark_steel"], props, bevel=0.005)
        create_box(f"Checkout_{lane_num}_POSGlow", cx + 0.06, cx + 0.30, -3.11, -3.095, 1.22, 1.40, mats["tube_cool"], props)
        # Card payment terminal facing customer (-X)
        create_box(f"Checkout_{lane_num}_CardArm", cx - 0.18, cx - 0.06, -3.02, -2.98, 0.90, 1.06, mats["chrome"], props)
        create_box(f"Checkout_{lane_num}_CardReader", cx - 0.23, cx - 0.12, -3.05, -2.94, 1.04, 1.12, mats["dark_steel"], props)

        # Bagging Area & Kraft Paper Shopping Bags (front end Y: -3.76..-3.28)
        create_box(f"Checkout_{lane_num}_BagTray", cx - 0.28, cx + 0.28, -3.72, -3.30, 0.90, 0.92, mats["chrome"], props)
        create_box(f"Checkout_{lane_num}_Bag1", cx - 0.18, cx + 0.02, -3.65, -3.45, 0.92, 1.24, mats["kraft_paper"], props)
        create_box(f"Checkout_{lane_num}_Bag2", cx + 0.06, cx + 0.24, -3.62, -3.42, 0.92, 1.20, mats["kraft_paper"], props)

        # Cashier Stool on cashier side (+X)
        sx = cx + 0.64
        sy = -3.05
        create_cylinder(f"Checkout_{lane_num}_StoolBase", (sx, sy, 0.02), 0.22, 0.04, 14, mats["dark_steel"], furn)
        create_cylinder(f"Checkout_{lane_num}_StoolStem", (sx, sy, 0.33), 0.03, 0.60, 10, mats["chrome"], furn)
        create_cylinder(f"Checkout_{lane_num}_StoolSeat", (sx, sy, 0.64), 0.19, 0.06, 14, mats["rubber_black"], furn)

        # Impulse Candy Stand at customer entry end of checkout
        create_box(f"Checkout_{lane_num}_ImpulseBase", cx - 0.30, cx + 0.30, -1.78, -1.52, 0.0, 0.42, mats["willow_green"], props)
        create_box(f"Checkout_{lane_num}_ImpulseBack", cx - 0.30, cx + 0.30, -1.78, -1.73, 0.42, 1.08, mats["oak"], props)
        for idx_c, (rz, cmat) in enumerate([(0.44, mats["sign_yellow"]), (0.68, mats["prod_red"]), (0.92, mats["prod_blue"])]):
            create_box(f"Checkout_{lane_num}_ImpulseShelf_{idx_c}", cx - 0.28, cx + 0.28, -1.73, -1.54, rz - 0.02, rz, mats["cream_trim"], props)
            for ci in range(3):
                ccx = cx - 0.18 + ci * 0.18
                create_box(f"Checkout_{lane_num}_Candy_{idx_c}_{ci}", ccx - 0.06, ccx + 0.06, -1.70, -1.57, rz, rz + 0.11, cmat, props)

        # Tall Checkout Lane Number Pole ("1", "2")
        create_cylinder(f"Checkout_{lane_num}_Pole", (cx + 0.28, -2.74, 1.65), 0.022, 1.50, 12, mats["chrome"], props)
        create_box(f"Checkout_{lane_num}_LaneBox", cx + 0.12, cx + 0.44, -2.84, -2.64, 2.25, 2.58, mats["willow_green"], props, bevel=0.01)
        create_box(f"Checkout_{lane_num}_LaneLight", cx + 0.16, cx + 0.40, -2.85, -2.63, 2.58, 2.66, mats["bulb_warm"], props)
        create_3d_text(
            f"Checkout_{lane_num}_NumF",
            str(lane_num),
            location=(cx + 0.28, -2.86, 2.41),
            rotation=(math.pi / 2.0, 0.0, 0.0),
            size=0.22,
            extrude=0.01,
            mat=mats["cream_trim"],
            col=props,
        )
        create_3d_text(
            f"Checkout_{lane_num}_NumB",
            str(lane_num),
            location=(cx + 0.28, -2.62, 2.41),
            rotation=(math.pi / 2.0, 0.0, math.pi),
            size=0.22,
            extrude=0.01,
            mat=mats["cream_trim"],
            col=props,
        )

    build_checkout_lane(1, 2.45)
    build_checkout_lane(2, 4.35)

    # --------------------------------------------------------------------------
    # G. Ceiling Suspended Market Pendant Lamps
    # --------------------------------------------------------------------------
    lamp_positions = [
        (-3.6, -2.7), (0.0, -2.7), (3.4, -2.7),
        (-2.7, 0.4), (-0.4, 0.4), (1.9, 0.4),
        (-3.5, 3.0), (0.8, 3.0), (4.0, 2.5),
    ]
    for idx, (lx, ly) in enumerate(lamp_positions):
        create_cylinder(f"MarketLamp_Cord_{idx}", (lx, ly, 3.85), 0.012, 0.70, 8, mats["dark_steel"], props)
        create_cylinder(f"MarketLamp_Shade_{idx}", (lx, ly, 3.46), 0.24, 0.12, 16, mats["willow_green"], props)
        create_sphere(f"MarketLamp_Bulb_{idx}", (lx, ly, 3.39), 0.075, 12, 8, mats["bulb_warm"], props)


# ==============================================================================
# 5. Lighting & Cameras
# ==============================================================================
def setup_lighting_and_cameras(cols):
    cl = cols["cam_light"]
    scene = bpy.context.scene

    world = bpy.data.worlds.new("WillowMarkt_World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.60, 0.74, 0.89, 1.0)
        bg.inputs["Strength"].default_value = 0.80

    # Warm Afternoon Sun angled toward front-right so facade, grille & sign are well-lit
    sun_data = bpy.data.lights.new(name="Sun_Key", type="SUN")
    sun_data.energy = 3.2
    sun_data.color = (1.0, 0.95, 0.86)
    sun_data.angle = math.radians(2.0)
    sun_obj = bpy.data.objects.new(name="Sun_Key", object_data=sun_data)
    sun_obj.rotation_euler = (math.radians(50), math.radians(14), math.radians(-32))
    link_obj(sun_obj, cl)

    # Interior Market Point Lights
    interior_lights = [
        ("Light_Produce", (-3.6, -2.7, 3.25), 220.0),
        ("Light_Entrance", (0.0, -2.7, 3.25), 200.0),
        ("Light_Checkout", (3.4, -2.7, 3.25), 240.0),
        ("Light_Aisle1", (-2.7, 0.4, 3.25), 220.0),
        ("Light_Aisle2", (-0.4, 0.4, 3.25), 220.0),
        ("Light_Aisle3", (1.9, 0.4, 3.25), 220.0),
        ("Light_Deli", (-3.5, 3.0, 3.25), 220.0),
        ("Light_Back", (0.8, 3.0, 3.25), 200.0),
        ("Light_Coolers", (4.0, 2.2, 3.25), 200.0),
    ]
    for lname, loc, power in interior_lights:
        ld = bpy.data.lights.new(name=lname, type="POINT")
        ld.energy = power
        ld.color = (1.0, 0.92, 0.80)
        ld.shadow_soft_size = 0.35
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
        "exterior": add_cam("Cam_Exterior", (9.8, -14.8, 4.2), (0.0, -2.5, 2.3), lens=28.0),
        "grille_closeup": add_cam("Cam_Grille_Closeup", (2.6, -10.8, 1.85), (-0.2, -5.2, 1.75), lens=32.0),
        "interior_aisles": add_cam("Cam_Interior_Aisles", (-5.1, -3.7, 2.35), (1.2, 1.4, 1.25), lens=21.0),
        "interior_checkout": add_cam("Cam_Interior_Checkout", (5.0, 1.4, 2.15), (2.2, -3.1, 1.05), lens=22.0),
    }
    scene.camera = cams["exterior"]
    return cams


# ==============================================================================
# 6. Export & Preview Rendering
# ==============================================================================
def export_game_assets(cols):
    bpy.ops.object.select_all(action="DESELECT")
    export_cols = ["ext", "dw", "grille", "int", "furn", "props"]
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
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transmission_bounces = 4
    scene.cycles.transparent_max_bounces = 4
    scene.render.resolution_x = 960
    scene.render.resolution_y = 640
    scene.render.image_settings.file_format = "PNG"

    views = [
        ("markt_exterior.png", cams["exterior"]),
        ("markt_grille_closeup.png", cams["grille_closeup"]),
        ("markt_interior_aisles.png", cams["interior_aisles"]),
        ("markt_interior_checkout.png", cams["interior_checkout"]),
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
        "grille": get_or_create_collection("03_Front_Grille_Sign"),
        "int": get_or_create_collection("04_Structure_Interior"),
        "furn": get_or_create_collection("05_Supermarket_Fixtures"),
        "props": get_or_create_collection("06_Groceries_Props"),
        "cam_light": get_or_create_collection("07_Cameras_Lights"),
    }

    mats = create_palette()
    build_structure(mats, cols)
    build_facade_details(mats, cols)
    build_front_grille_and_sign(mats, cols)
    build_supermarket_interior(mats, cols)
    cams = setup_lighting_and_cameras(cols)

    bpy.context.scene.camera = cams["exterior"]
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print(f"Saved BLEND: {BLEND_PATH}")

    export_game_assets(cols)
    render_previews(cams)


if __name__ == "__main__":
    main()
