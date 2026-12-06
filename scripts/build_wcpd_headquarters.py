"""Build the W.C.P.D. Polizeipraesidium (Willow City Police Department HQ) in Blender 5.3.

Design Overview:
- Exterior: Grand 2-story early-20th-century civic building crafted from textured
  grey granite & limestone ashlar blocks, corner quoins, pilasters, classical
  2-story columned portico with triangular pediment, tall mullioned windows,
  blue police globe lanterns, stone steps, and a freestanding granite/brass
  monument sign ("W.C.P.D. / POLIZEIPRAESIDIUM") standing prominently in front
  of the building.
- Interior (Mixed Heritage + Modern Renovated Flair):
  * Ground Floor (Z: 0.00..4.35): Huge grand entrance atrium & polished terrazzo
    lobby, modern oak-slat & stone W.C.P.D. reception desk, waiting lounge,
    duty desks, briefing/evidence zone, holding alcove, and a monumental
    central imperial staircase rising to the 2nd floor gallery.
  * 2nd Floor (Z: 4.60..8.60): Wide central corridor & open atrium gallery
    leading to 4 LARGE private Kommissar offices (Protagonist + 3 Kommissars).
    Every Kommissar office features a crisp WHITE wooden door, a large interior
    glass corridor window, and detailed adjustable Venetian blinds (Jalousien)
    for privacy (Sichtschutz), shown in open/tilted, partially raised, and
    closed privacy states.

Outputs:
- willow_city_wcpd.blend
- exports/willow_city_wcpd.glb & .fbx
- renders/wcpd_exterior.png
- renders/wcpd_entrance_lobby.png
- renders/wcpd_upper_corridor.png
- renders/wcpd_protagonist_office.png
- renders/wcpd_blinds_closeup.png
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

BLEND_PATH = os.path.join(BASE_DIR, "willow_city_wcpd.blend")
GLB_PATH = os.path.join(EXPORT_DIR, "willow_city_wcpd.glb")
FBX_PATH = os.path.join(EXPORT_DIR, "willow_city_wcpd.fbx")

# Building structural coordinates (meters)
BLDG_X0, BLDG_X1 = -11.00, 11.00     # 22.0 m wide
BLDG_Y0, BLDG_Y1 = -7.50, 7.50       # 15.0 m deep
WALL_T = 0.35
INT_X0, INT_X1 = BLDG_X0 + WALL_T, BLDG_X1 - WALL_T   # -10.65 .. +10.65
INT_Y0, INT_Y1 = BLDG_Y0 + WALL_T, BLDG_Y1 - WALL_T   #  -7.15 ..  +7.15

GF_Z0 = 0.00
GF_CEIL_Z = 4.35
UF_Z0 = 4.60
UF_CEIL_Z = 8.60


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
# Material Factory (Blender 5.3 Principled BSDF + Subtle Procedural Stone)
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
    bump_scale=0.0,
    bump_strength=0.0,
    color_noise=0.0,
):
    if name in MAT_CACHE:
        return MAT_CACHE[name]

    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nodes = nt.nodes
    links = nt.links
    bsdf = nodes.get("Principled BSDF")
    if bsdf is None:
        bsdf = nodes.new("ShaderNodeBsdfPrincipled")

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

    if bump_strength > 0.0 or color_noise > 0.0:
        tex_coord = nodes.new("ShaderNodeTexCoord")
        noise = nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = bump_scale if bump_scale > 0.0 else 6.0
        noise.inputs["Detail"].default_value = 4.0
        noise.inputs["Roughness"].default_value = 0.65
        links.new(tex_coord.outputs["Object"], noise.inputs["Vector"])

        if bump_strength > 0.0:
            bump = nodes.new("ShaderNodeBump")
            bump.inputs["Strength"].default_value = bump_strength
            bump.inputs["Distance"].default_value = 0.008
            links.new(noise.outputs["Fac"], bump.inputs["Height"])
            links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

        if color_noise > 0.0:
            mix = nodes.new("ShaderNodeMix")
            mix.data_type = "RGBA"
            mix.inputs["Factor"].default_value = color_noise
            c_dark = (max(0.0, color[0] * 0.80), max(0.0, color[1] * 0.80), max(0.0, color[2] * 0.80), 1.0)
            c_light = (min(1.0, color[0] * 1.12), min(1.0, color[1] * 1.12), min(1.0, color[2] * 1.12), 1.0)
            mix.inputs["A"].default_value = c_dark
            mix.inputs["B"].default_value = c_light
            links.new(noise.outputs["Fac"], mix.inputs["Factor"])
            links.new(mix.outputs["Result"], bsdf.inputs["Base Color"])

    MAT_CACHE[name] = mat
    return mat


def create_palette():
    return {
        # Exterior Grey Stone & Heritage Architecture
        "stone_wall": make_material(
            "Mat_Stone_AshlarGrey", (0.48, 0.49, 0.51), roughness=0.78,
            bump_scale=4.5, bump_strength=0.22, color_noise=0.45,
        ),
        "stone_dark": make_material(
            "Mat_Stone_GraniteDark", (0.28, 0.29, 0.31), roughness=0.80,
            bump_scale=5.5, bump_strength=0.25, color_noise=0.35,
        ),
        "stone_trim": make_material(
            "Mat_Stone_LimestoneTrim", (0.61, 0.62, 0.63), roughness=0.70,
            bump_scale=6.0, bump_strength=0.14, color_noise=0.25,
        ),
        "paving_plaza": make_material(
            "Mat_Plaza_Stone", (0.44, 0.45, 0.47), roughness=0.82,
            bump_scale=3.5, bump_strength=0.12, color_noise=0.25,
        ),
        "curb": make_material("Mat_Granite_Curb", (0.31, 0.32, 0.34), roughness=0.82),
        "slate_roof": make_material("Mat_Roof_SlateDark", (0.13, 0.15, 0.18), roughness=0.58),
        "sign_slate": make_material("Mat_Sign_Slate", (0.10, 0.12, 0.15), roughness=0.35, metallic=0.15),

        # Metals & Civic Accents
        "dark_steel": make_material("Mat_Metal_DarkSteel", (0.07, 0.08, 0.09), roughness=0.34, metallic=0.86),
        "brushed_steel": make_material("Mat_Metal_BrushedSteel", (0.68, 0.70, 0.73), roughness=0.26, metallic=0.92),
        "brass": make_material("Mat_Metal_Brass", (0.80, 0.59, 0.22), roughness=0.24, metallic=0.94),
        "police_blue": make_material("Mat_WCPD_Blue", (0.07, 0.19, 0.42), roughness=0.42),
        "police_globe": make_material(
            "Mat_Police_BlueGlobe", (0.22, 0.55, 1.0), roughness=0.18,
            emission=(0.20, 0.52, 1.0), emission_strength=6.5,
        ),

        # Glass & Interior Mixed Modern-Heritage Palette
        "glass": make_material("Mat_Glass_Clear", (0.76, 0.89, 0.94), roughness=0.05, alpha=0.22),
        "glass_frosted": make_material("Mat_Glass_Privacy", (0.82, 0.90, 0.94), roughness=0.28, alpha=0.42),
        "plaster_modern": make_material("Mat_Plaster_ModernWhite", (0.91, 0.91, 0.89), roughness=0.68),
        "plaster_hall": make_material("Mat_Plaster_HallCool", (0.85, 0.86, 0.87), roughness=0.70),
        "accent_slate": make_material("Mat_Wall_SlateAccent", (0.16, 0.20, 0.26), roughness=0.65),
        "accent_navy": make_material("Mat_Wall_NavyAccent", (0.11, 0.18, 0.30), roughness=0.62),

        # Flooring
        "floor_terrazzo": make_material("Mat_Floor_Terrazzo", (0.68, 0.69, 0.70), roughness=0.22),
        "floor_inlay": make_material("Mat_Floor_SlateInlay", (0.19, 0.21, 0.24), roughness=0.28),
        "floor_oak": make_material("Mat_Floor_OakParquet", (0.48, 0.32, 0.17), roughness=0.38),

        # Woods (Notice crisp WHITE wood for Kommissar doors!)
        "white_wood": make_material("Mat_Door_WhiteWood", (0.95, 0.95, 0.93), roughness=0.34),
        "oak": make_material("Mat_Wood_Oak", (0.52, 0.35, 0.19), roughness=0.38),
        "walnut": make_material("Mat_Wood_Walnut", (0.20, 0.12, 0.07), roughness=0.36),

        # Venetian Blinds (Jalousien)
        "blind_slat": make_material("Mat_Jalousie_Slat", (0.89, 0.90, 0.91), roughness=0.30, metallic=0.22),
        "blind_rail": make_material("Mat_Jalousie_Headrail", (0.78, 0.80, 0.82), roughness=0.28, metallic=0.45),

        # Furniture, Upholstery & Props
        "leather_dark": make_material("Mat_Leather_Charcoal", (0.12, 0.12, 0.13), roughness=0.42),
        "leather_cognac": make_material("Mat_Leather_Cognac", (0.46, 0.23, 0.11), roughness=0.44),
        "fabric_navy": make_material("Mat_Fabric_Navy", (0.14, 0.21, 0.34), roughness=0.82),
        "fabric_grey": make_material("Mat_Fabric_Grey", (0.42, 0.44, 0.47), roughness=0.85),
        "rug_modern": make_material("Mat_Rug_Modern", (0.72, 0.71, 0.68), roughness=0.90),
        "foliage": make_material("Mat_Foliage_Green", (0.14, 0.38, 0.15), roughness=0.58),
        "pot_ceramic": make_material("Mat_Pot_Slate", (0.24, 0.25, 0.27), roughness=0.35),
        "cork": make_material("Mat_Evidence_Cork", (0.62, 0.45, 0.27), roughness=0.86),
        "paper": make_material("Mat_Paper_White", (0.95, 0.94, 0.91), roughness=0.75),
        "folder_manila": make_material("Mat_Folder_Manila", (0.82, 0.68, 0.42), roughness=0.72),
        "folder_red": make_material("Mat_Folder_Red", (0.64, 0.14, 0.14), roughness=0.65),
        "folder_blue": make_material("Mat_Folder_Blue", (0.14, 0.28, 0.56), roughness=0.65),
        "screen_glow": make_material(
            "Mat_Screen_Glow", (0.20, 0.45, 0.68), roughness=0.15,
            emission=(0.25, 0.55, 0.85), emission_strength=2.4,
        ),
        "led_warm": make_material(
            "Mat_LED_Warm", (1.0, 0.92, 0.78), roughness=0.15,
            emission=(1.0, 0.90, 0.74), emission_strength=9.0,
        ),
        "banker_green": make_material("Mat_Lamp_BankerGreen", (0.08, 0.36, 0.16), roughness=0.22),
        "fedora_brown": make_material("Mat_Fedora_Brown", (0.24, 0.15, 0.09), roughness=0.72),
        "coffee": make_material("Mat_Coffee", (0.12, 0.06, 0.03), roughness=0.15),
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


def create_uv_sphere(name, center, radius, mat, col, segments=16, rings=10):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius)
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
    """Build a watertight manifold wall along `axis` ('X' or 'Y') with rectangular openings."""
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
# Architectural Windows, Doors & Venetian Blinds (Jalousien)
# ==============================================================================
def build_exterior_window(
    name,
    axis,
    u0,
    u1,
    t_center,
    z0,
    z1,
    mats,
    col,
    mullions_u=1,
    mullions_z=2,
    out_dir=-1,
):
    """Classic civic grey-stone trimmed exterior window with dark-iron mullions."""
    fw = 0.07
    fd = 0.12
    t0, t1 = t_center - fd / 2, t_center + fd / 2

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat, bevel=0.0):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col, bevel=bevel)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col, bevel=bevel)

    # Dark steel outer window frame
    box_ut("Frame_Bot", u0, u1, t0, t1, z0, z0 + fw, mats["dark_steel"])
    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, mats["dark_steel"])
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0 + fw, z1 - fw, mats["dark_steel"])
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0 + fw, z1 - fw, mats["dark_steel"])

    # Classic carved stone sill, jamb trim & lintel with keystone on exterior face
    st0 = t_center + out_dir * 0.24 if out_dir < 0 else t_center - 0.14
    st1 = t_center + 0.14 if out_dir < 0 else t_center + out_dir * 0.24
    ext_t0 = min(t_center + out_dir * 0.22, t_center + out_dir * 0.15)
    ext_t1 = max(t_center + out_dir * 0.22, t_center + out_dir * 0.15)

    box_ut("Stone_Sill", u0 - 0.09, u1 + 0.09, st0, st1, z0 - 0.11, z0 + 0.01, mats["stone_dark"], bevel=0.012)
    box_ut("Stone_Lintel", u0 - 0.10, u1 + 0.10, ext_t0, ext_t1, z1 - 0.02, z1 + 0.20, mats["stone_trim"], bevel=0.012)
    uc = 0.5 * (u0 + u1)
    box_ut(
        "Stone_Keystone",
        uc - 0.12,
        uc + 0.12,
        ext_t0 - (0.03 if out_dir < 0 else 0.0),
        ext_t1 + (0.03 if out_dir > 0 else 0.0),
        z1 - 0.04,
        z1 + 0.26,
        mats["stone_dark"],
        bevel=0.01,
    )
    # Stone side architrave bands
    box_ut("Stone_JambL", u0 - 0.09, u0 + 0.01, ext_t0, ext_t1, z0, z1, mats["stone_trim"])
    box_ut("Stone_JambR", u1 - 0.01, u1 + 0.09, ext_t0, ext_t1, z0, z1, mats["stone_trim"])

    # Mullions & Glass
    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + fw, z1 - fw
    mw = 0.032
    for k in range(1, mullions_u + 1):
        um = iu0 + (iu1 - iu0) * k / (mullions_u + 1)
        box_ut(f"MullionV_{k}", um - mw / 2, um + mw / 2, t_center - 0.03, t_center + 0.03, iz0, iz1, mats["dark_steel"])
    for k in range(1, mullions_z + 1):
        zm = iz0 + (iz1 - iz0) * k / (mullions_z + 1)
        box_ut(f"MullionH_{k}", iu0, iu1, t_center - 0.03, t_center + 0.03, zm - mw / 2, zm + mw / 2, mats["dark_steel"])

    box_ut("Glass", iu0, iu1, t_center - 0.009, t_center + 0.009, iz0, iz1, mats["glass"])


def build_office_window_with_blinds(
    name,
    u0,
    u1,
    y_center,
    z0,
    z1,
    blind_side_dir,
    blind_tilt_deg,
    blind_drop_frac,
    mats,
    col,
):
    """
    Build a large modern interior glass partition window for a Kommissar office,
    fitted with realistic horizontal Venetian blinds (Jalousien) for Sichtschutz.
    `blind_side_dir`: -1 means inside the front-left/right offices (-Y side of corridor wall);
                      +1 means inside the back-left/right offices (+Y side of corridor wall).
    `blind_tilt_deg`: 0 = horizontal/open, 80 = tilted shut for Sichtschutz.
    `blind_drop_frac`: 0.0..1.0 fraction of glass height covered by lowered blinds.
    """
    fw = 0.055
    fd = 0.18
    t0, t1 = y_center - fd / 2, y_center + fd / 2

    # Clean white-wood / dark-steel framed interior glass window
    create_box(f"{name}_Frame_Bot", u0, u1, t0, t1, z0, z0 + fw, mats["white_wood"], col)
    create_box(f"{name}_Frame_Top", u0, u1, t0, t1, z1 - fw, z1, mats["white_wood"], col)
    create_box(f"{name}_Frame_L", u0, u0 + fw, t0, t1, z0 + fw, z1 - fw, mats["white_wood"], col)
    create_box(f"{name}_Frame_R", u1 - fw, u1, t0, t1, z0 + fw, z1 - fw, mats["white_wood"], col)
    # Modern sill
    create_box(f"{name}_Sill", u0 - 0.03, u1 + 0.03, y_center - 0.12, y_center + 0.12, z0 - 0.03, z0, mats["white_wood"], col)

    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + fw, z1 - fw

    # Center vertical dark-steel mullion splitting the large glass window into 2 wide panes
    um = 0.5 * (iu0 + iu1)
    create_box(f"{name}_Mullion", um - 0.02, um + 0.02, y_center - 0.025, y_center + 0.025, iz0, iz1, mats["dark_steel"], col)

    # Clear Glass Pane
    create_box(f"{name}_Glass", iu0, iu1, y_center - 0.008, y_center + 0.008, iz0, iz1, mats["glass"], col)

    # Venetian Blinds (Jalousien) mounted right in front of the glass pane on `blind_side_dir`
    # Placed ~0.045 m from glass center so slats never intersect the glass!
    blind_y = y_center + blind_side_dir * 0.055
    bu0, bu1 = iu0 + 0.03, iu1 - 0.03

    # Top Headrail Box
    create_box(
        f"{name}_Blind_Headrail",
        bu0, bu1,
        blind_y - 0.028, blind_y + 0.028,
        iz1 - 0.055, iz1 - 0.005,
        mats["blind_rail"], col, bevel=0.004,
    )

    # Slats (Lamellen) stacked cleanly from top down to drop height
    top_z = iz1 - 0.065
    bot_z = iz1 - (iz1 - iz0) * blind_drop_frac + 0.04
    slat_pitch = 0.050
    slat_depth = 0.038
    slat_thick = 0.004

    n_slats = max(2, int((top_z - bot_z) / slat_pitch))
    tilt_rad = math.radians(blind_tilt_deg) * (-1 if blind_side_dir > 0 else 1)

    # Build all slats in a single clean bmesh for optimal game-ready performance
    sbm = bmesh.new()
    rot_m = Matrix.Rotation(tilt_rad, 3, "X")
    for k in range(n_slats):
        sz = top_z - k * slat_pitch
        if sz < bot_z:
            break
        # Create local slat box centered at origin then rotate & translate
        res = bmesh.ops.create_cube(sbm, size=1.0)
        verts = res["verts"]
        for v in verts:
            v.co.x *= (bu1 - bu0)
            v.co.y *= slat_depth
            v.co.z *= slat_thick
            v.co = rot_m @ v.co
            v.co += Vector((0.5 * (bu0 + bu1), blind_y, sz))

    bmesh.ops.recalc_face_normals(sbm, faces=sbm.faces[:])
    smesh = bpy.data.meshes.new(f"{name}_Blinds_Mesh")
    sbm.to_mesh(smesh)
    sbm.free()
    sobj = bpy.data.objects.new(f"{name}_Blinds", smesh)
    sobj.data.materials.append(mats["blind_slat"])
    link_obj(sobj, col)

    # Bottom Weighted Bar
    create_box(
        f"{name}_Blind_BottomBar",
        bu0, bu1,
        blind_y - 0.022, blind_y + 0.022,
        bot_z - 0.028, bot_z - 0.008,
        mats["blind_rail"], col, bevel=0.003,
    )

    # Vertical Ladder Strings (3 across width)
    for frac in [0.12, 0.50, 0.88]:
        cx = bu0 + (bu1 - bu0) * frac
        create_box(
            f"{name}_Blind_Cord_{frac:.2f}",
            cx - 0.003, cx + 0.003,
            blind_y - 0.004, blind_y + 0.004,
            bot_z - 0.01, iz1 - 0.055,
            mats["dark_steel"], col,
        )

    # Tilt Wand (Drehstab) on the right side of the blind so the Sichtschutz control is unmistakable
    wand_x = bu1 - 0.06
    wand_y = blind_y + blind_side_dir * 0.028
    create_cylinder(
        f"{name}_Blind_TiltWand",
        (wand_x, wand_y, 0.5 * (iz1 - 0.05 + max(iz0 + 0.15, bot_z - 0.10))),
        0.007,
        (iz1 - 0.05) - max(iz0 + 0.15, bot_z - 0.10),
        8,
        mats["brushed_steel"],
        col,
    )


def build_door(
    name,
    axis,
    u0,
    u1,
    t_center,
    z0,
    z1,
    mats,
    col,
    leaf_mat_key="white_wood",
    frame_mat_key="white_wood",
    handle_mat_key="brushed_steel",
    double=False,
    glazed=False,
    open_angle=0.0,
    nameplate_text=None,
    nameplate_dir=-1,
):
    """Build a crisp paneled wooden or glazed entrance door with casing, handle & optional nameplate."""
    fw = 0.065
    fd = 0.19
    t0, t1 = t_center - fd / 2, t_center + fd / 2
    leaf_mat = mats[leaf_mat_key]
    frame_mat = mats[frame_mat_key]
    handle_mat = mats[handle_mat_key]

    def box_ut(suffix, ua, ub, ta, tb, za, zb, mat, bevel=0.0):
        if axis == "X":
            return create_box(f"{name}_{suffix}", ua, ub, ta, tb, za, zb, mat, col, bevel=bevel)
        return create_box(f"{name}_{suffix}", ta, tb, ua, ub, za, zb, mat, col, bevel=bevel)

    # Casing Frame
    box_ut("Frame_Top", u0, u1, t0, t1, z1 - fw, z1, frame_mat)
    box_ut("Frame_L", u0, u0 + fw, t0, t1, z0, z1 - fw, frame_mat)
    box_ut("Frame_R", u1 - fw, u1, t0, t1, z0, z1 - fw, frame_mat)

    iu0, iu1 = u0 + fw, u1 - fw
    iz0, iz1 = z0 + 0.01, z1 - fw

    def make_leaf(leaf_name, lu0, lu1, hinge_at_u0=True, angle_deg=0.0):
        leaf_thick = 0.048
        parts = []
        if glazed:
            rail = 0.13
            kick = 0.72
            parts.append(box_ut(f"{leaf_name}_Bot", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz0 + kick, leaf_mat))
            parts.append(box_ut(f"{leaf_name}_Top", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz1 - rail, iz1, leaf_mat))
            parts.append(box_ut(f"{leaf_name}_StileL", lu0, lu0 + rail, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, leaf_mat))
            parts.append(box_ut(f"{leaf_name}_StileR", lu1 - rail, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0 + kick, iz1 - rail, leaf_mat))
            parts.append(box_ut(f"{leaf_name}_Glass", lu0 + rail, lu1 - rail, t_center - 0.008, t_center + 0.008, iz0 + kick, iz1 - rail, mats["glass"]))
        else:
            # Classic paneled white wood door with subtle raised molding rails
            parts.append(box_ut(f"{leaf_name}_Core", lu0, lu1, t_center - leaf_thick / 2, t_center + leaf_thick / 2, iz0, iz1, leaf_mat))
            pw = (lu1 - lu0) * 0.64
            pm = 0.5 * (lu0 + lu1)
            # Lower & Upper raised panels on both faces
            for pz0, pz1, tag in [(iz0 + 0.16, iz0 + 0.86, "Low"), (iz0 + 0.98, iz1 - 0.18, "Up")]:
                parts.append(box_ut(f"{leaf_name}_PanelF_{tag}", pm - pw / 2, pm + pw / 2, t_center - leaf_thick / 2 - 0.008, t_center - leaf_thick / 2, pz0, pz1, leaf_mat, bevel=0.004))
                parts.append(box_ut(f"{leaf_name}_PanelB_{tag}", pm - pw / 2, pm + pw / 2, t_center + leaf_thick / 2, t_center + leaf_thick / 2 + 0.008, pz0, pz1, leaf_mat, bevel=0.004))

        # Door Lever Handle
        hu = lu1 - 0.11 if hinge_at_u0 else lu0 + 0.11
        hz = iz0 + 1.04
        # Backplate
        parts.append(box_ut(f"{leaf_name}_EscF", hu - 0.022, hu + 0.022, t_center - 0.032, t_center - 0.024, hz - 0.08, hz + 0.08, handle_mat))
        parts.append(box_ut(f"{leaf_name}_EscB", hu - 0.022, hu + 0.022, t_center + 0.024, t_center + 0.032, hz - 0.08, hz + 0.08, handle_mat))
        # Lever bar
        lx0 = hu - 0.11 if hinge_at_u0 else hu - 0.01
        lx1 = hu + 0.01 if hinge_at_u0 else hu + 0.11
        parts.append(box_ut(f"{leaf_name}_LeverF", lx0, lx1, t_center - 0.068, t_center - 0.044, hz - 0.012, hz + 0.012, handle_mat))
        parts.append(box_ut(f"{leaf_name}_LeverB", lx0, lx1, t_center + 0.044, t_center + 0.068, hz - 0.012, hz + 0.012, handle_mat))

        # Optional Nameplate mounted on the corridor face of the door
        if nameplate_text:
            np_u = 0.5 * (lu0 + lu1)
            np_t = t_center + nameplate_dir * (leaf_thick / 2 + 0.014)
            parts.append(box_ut(
                f"{leaf_name}_Nameplate",
                np_u - 0.16, np_u + 0.16,
                min(np_t, t_center + nameplate_dir * (leaf_thick / 2 + 0.002)),
                max(np_t, t_center + nameplate_dir * (leaf_thick / 2 + 0.002)),
                iz0 + 1.48, iz0 + 1.58,
                mats["dark_steel"],
            ))

        if abs(angle_deg) > 0.1:
            pivot_u = lu0 if hinge_at_u0 else lu1
            pivot = Vector((pivot_u, t_center, iz0)) if axis == "X" else Vector((t_center, pivot_u, iz0))
            rot = Matrix.Rotation(math.radians(angle_deg), 4, "Z")
            for p in parts:
                for v in p.data.vertices:
                    v.co = pivot + (rot @ (v.co - pivot))

    if double:
        mid = 0.5 * (iu0 + iu1)
        make_leaf("LeafL", iu0 + 0.004, mid - 0.004, hinge_at_u0=True, angle_deg=open_angle)
        make_leaf("LeafR", mid + 0.004, iu1 - 0.004, hinge_at_u0=False, angle_deg=-open_angle)
    else:
        make_leaf("Leaf", iu0 + 0.004, iu1 - 0.004, hinge_at_u0=True, angle_deg=open_angle)


# ==============================================================================
# 1. Exterior Grey Stone Shell, Portico, Forecourt & Freestanding W.C.P.D. Sign
# ==============================================================================
def build_exterior_and_structure(mats, cols):
    ext = cols["ext"]
    intr = cols["int"]
    dw = cols["dw"]

    # 1.1 Forecourt Plaza, Sidewalk & Curb
    create_box("Plaza_Front", -14.8, 14.8, -15.6, -7.5, -0.52, -0.36, mats["paving_plaza"], ext)
    create_box("Plaza_Back", -14.8, 14.8, 7.5, 9.8, -0.52, -0.36, mats["paving_plaza"], ext)
    create_box("Plaza_Left", -14.8, -11.0, -7.5, 7.5, -0.52, -0.36, mats["paving_plaza"], ext)
    create_box("Plaza_Right", 11.0, 14.8, -7.5, 7.5, -0.52, -0.36, mats["paving_plaza"], ext)
    create_box("Plaza_Curb", -14.8, 14.8, -15.9, -15.6, -0.56, -0.32, mats["curb"], ext, bevel=0.02)

    # Grand Entrance Terrace & 3 Wide Granite Steps (rising from -0.36 to 0.00)
    create_box("Portico_Terrace", -4.40, 4.40, -10.30, -7.50, -0.36, 0.00, mats["stone_dark"], ext, bevel=0.015)
    for s_idx in range(3):
        sy0 = -10.30 - (s_idx + 1) * 0.42
        sy1 = -10.30 - s_idx * 0.42
        sz1 = -0.12 * (s_idx + 1)
        if s_idx == 0:
            sz1 = -0.12
        elif s_idx == 1:
            sz1 = -0.24
        else:
            sz1 = -0.34
        # Step treads cleanly stacked from plaza -0.36 up to 0.00
        create_box(f"Portico_Step_{s_idx+1}", -4.40, 4.40, sy0, sy1, -0.36, -0.09 * (s_idx + 1) if False else (-0.10 - 0.09 * s_idx), mats["stone_dark"], ext, bevel=0.01)

    # Checkered/runner plaza path leading up to steps
    create_box("Plaza_Walkway_Accent", -3.40, 3.40, -15.6, -11.56, -0.362, -0.355, mats["stone_dark"], ext)

    # 1.2 Ground Floor Foundation Slab & Interior Floors
    create_box("GF_Foundation_Slab", BLDG_X0, BLDG_X1, BLDG_Y0, BLDG_Y1, -0.52, -0.015, mats["stone_dark"], ext)

    # Ground Floor Lobby Terrazzo (Main Hall) + Oak Briefing/Squad Floor + Slate Inlays
    create_box("GF_Floor_MainLobby", INT_X0, INT_X1, INT_Y0, INT_Y1, -0.015, 0.00, mats["floor_terrazzo"], intr)
    # Decorative modern dark-slate geometric border inlay in grand lobby
    create_box("GF_Inlay_CenterStrip", -2.20, 2.20, -6.60, 0.60, -0.002, 0.003, mats["floor_inlay"], intr)
    create_box("GF_Inlay_InnerTerrazzo", -1.90, 1.90, -6.30, 0.30, 0.002, 0.005, mats["floor_terrazzo"], intr)
    create_box("GF_Floor_BriefingOak", -10.65, -3.60, 1.40, 7.15, 0.00, 0.015, mats["floor_oak"], intr)

    # 1.3 Second Floor Structural Slab (Z: 4.35..4.585) + Finished Floor (Z: 4.585..4.60)
    # Leaves TWO dramatic voids:
    # - Front Double-Height Entrance Atrium: X: -2.40..+2.40, Y: -7.15..-1.20
    # - Back Grand Imperial Stairwell: X: -3.20..+3.20, Y: +1.20..+7.15
    uf_slab_zones = [
        ("LeftWing", INT_X0, -2.40, INT_Y0, 1.20),
        ("RightWing", 2.40, INT_X1, INT_Y0, 1.20),
        ("LeftBack", INT_X0, -3.20, 1.20, INT_Y1),
        ("RightBack", 3.20, INT_X1, 1.20, INT_Y1),
        ("AtriumBridge", -2.40, 2.40, -1.20, 1.20),
    ]
    for zname, x0, x1, y0, y1 in uf_slab_zones:
        create_box(f"UF_Slab_{zname}", x0 + 0.005, x1 - 0.005, y0 + 0.005, y1 - 0.005, GF_CEIL_Z, 4.585, mats["plaster_modern"], intr)
        create_box(f"UF_Floor_Oak_{zname}", x0, x1, y0, y1, 4.585, UF_Z0, mats["floor_oak"], intr)

    # Corridor dark-slate central runner inlay on 2nd floor
    create_box("UF_Corridor_Runner", -10.30, 10.30, -0.55, 0.55, UF_Z0, UF_Z0 + 0.004, mats["floor_inlay"], intr)

    # 2nd Floor Ceiling Slab (Z: 8.60..8.95)
    create_box("UF_Ceiling_Slab", BLDG_X0, BLDG_X1, BLDG_Y0, BLDG_Y1, UF_CEIL_Z, 8.95, mats["plaster_modern"], intr)

    # 1.4 Exterior Grey Stone Walls with Tall Classic Windows & Grand Portal
    front_openings = [
        # Ground Floor (Z: 0.95..3.55, Grand Portal: 0.00..3.65)
        (-9.40, -7.70, 0.95, 3.55),
        (-6.40, -4.70, 0.95, 3.55),
        (-1.75, 1.75, 0.00, 3.65),     # GRAND ENTRANCE PORTAL
        (4.70, 6.40, 0.95, 3.55),
        (7.70, 9.40, 0.95, 3.55),
        # Second Floor (Z: 5.45..7.85)
        (-9.40, -7.70, 5.45, 7.85),
        (-6.40, -4.70, 5.45, 7.85),
        (-1.60, 1.60, 5.20, 7.90),     # Grand Atrium Upper Window
        (4.70, 6.40, 5.45, 7.85),
        (7.70, 9.40, 5.45, 7.85),
    ]
    build_wall_with_openings(
        "Ext_Wall_Front", "X", BLDG_X0, BLDG_X1, BLDG_Y0, INT_Y0, 0.0, UF_CEIL_Z,
        front_openings, mats["stone_wall"], mats["plaster_modern"], ext,
    )

    back_openings = [
        (-9.40, -7.70, 0.95, 3.55),
        (-6.40, -4.70, 0.95, 3.55),
        (-2.10, 2.10, 2.40, 7.75),     # Tall Imperial Stairwell Window
        (4.70, 6.40, 0.95, 3.55),
        (7.70, 9.40, 0.95, 3.55),
        (-9.40, -7.70, 5.45, 7.85),
        (-6.40, -4.70, 5.45, 7.85),
        (4.70, 6.40, 5.45, 7.85),
        (7.70, 9.40, 5.45, 7.85),
    ]
    build_wall_with_openings(
        "Ext_Wall_Back", "X", BLDG_X0, BLDG_X1, INT_Y1, BLDG_Y1, 0.0, UF_CEIL_Z,
        back_openings, mats["plaster_modern"], mats["stone_wall"], ext,
    )

    left_openings = [
        (-5.30, -3.40, 0.95, 3.55),
        (3.40, 5.30, 0.95, 3.55),
        (-5.30, -3.40, 5.45, 7.85),
        (3.40, 5.30, 5.45, 7.85),
    ]
    build_wall_with_openings(
        "Ext_Wall_Left", "Y", INT_Y0, INT_Y1, BLDG_X0, INT_X0, 0.0, UF_CEIL_Z,
        left_openings, mats["stone_wall"], mats["plaster_modern"], ext,
    )

    right_openings = [
        (-5.30, -3.40, 0.95, 3.55),
        (3.40, 5.30, 0.95, 3.55),
        (-5.30, -3.40, 5.45, 7.85),
        (3.40, 5.30, 5.45, 7.85),
    ]
    build_wall_with_openings(
        "Ext_Wall_Right", "Y", INT_Y0, INT_Y1, INT_X1, BLDG_X1, 0.0, UF_CEIL_Z,
        right_openings, mats["plaster_modern"], mats["stone_wall"], ext,
    )

    # 1.5 Exterior Windows & Grand Entrance Double Doors
    for ux0, ux1 in [(-9.40, -7.70), (-6.40, -4.70), (4.70, 6.40), (7.70, 9.40)]:
        build_exterior_window(f"Win_GF_F_{ux0:.0f}", "X", ux0, ux1, -7.32, 0.95, 3.55, mats, dw, mullions_u=1, mullions_z=2, out_dir=-1)
        build_exterior_window(f"Win_UF_F_{ux0:.0f}", "X", ux0, ux1, -7.32, 5.45, 7.85, mats, dw, mullions_u=1, mullions_z=2, out_dir=-1)
        build_exterior_window(f"Win_GF_B_{ux0:.0f}", "X", ux0, ux1, 7.32, 0.95, 3.55, mats, dw, mullions_u=1, mullions_z=2, out_dir=1)
        build_exterior_window(f"Win_UF_B_{ux0:.0f}", "X", ux0, ux1, 7.32, 5.45, 7.85, mats, dw, mullions_u=1, mullions_z=2, out_dir=1)

    build_exterior_window("Win_UF_FrontAtrium", "X", -1.60, 1.60, -7.32, 5.20, 7.90, mats, dw, mullions_u=2, mullions_z=2, out_dir=-1)
    build_exterior_window("Win_Back_Stairwell", "X", -2.10, 2.10, 7.32, 2.40, 7.75, mats, dw, mullions_u=2, mullions_z=3, out_dir=1)

    for uy0, uy1 in [(-5.30, -3.40), (3.40, 5.30)]:
        build_exterior_window(f"Win_GF_L_{uy0:.0f}", "Y", uy0, uy1, -10.82, 0.95, 3.55, mats, dw, mullions_u=1, mullions_z=2, out_dir=-1)
        build_exterior_window(f"Win_UF_L_{uy0:.0f}", "Y", uy0, uy1, -10.82, 5.45, 7.85, mats, dw, mullions_u=1, mullions_z=2, out_dir=-1)
        build_exterior_window(f"Win_GF_R_{uy0:.0f}", "Y", uy0, uy1, 10.82, 0.95, 3.55, mats, dw, mullions_u=1, mullions_z=2, out_dir=1)
        build_exterior_window(f"Win_UF_R_{uy0:.0f}", "Y", uy0, uy1, 10.82, 5.45, 7.85, mats, dw, mullions_u=1, mullions_z=2, out_dir=1)

    # Grand Entrance Double Doors (3.50 m wide x 3.65 m tall, dark steel + brass hardware, slightly open)
    build_door(
        "Door_Main_Entrance", "X", -1.75, 1.75, -7.32, 0.00, 3.65,
        mats, dw,
        leaf_mat_key="dark_steel", frame_mat_key="dark_steel", handle_mat_key="brass",
        double=True, glazed=True, open_angle=22.0,
    )
    # Stone surround molding around Main Entrance Portal
    create_box("Entrance_Surround_L", -2.02, -1.75, -7.62, -7.45, 0.00, 3.92, mats["stone_dark"], ext, bevel=0.015)
    create_box("Entrance_Surround_R", 1.75, 2.02, -7.62, -7.45, 0.00, 3.92, mats["stone_dark"], ext, bevel=0.015)
    create_box("Entrance_Lintel", -2.12, 2.12, -7.66, -7.45, 3.65, 4.10, mats["stone_trim"], ext, bevel=0.018)

    # 1.6 Old-Fashioned Civic Stone Details: Rusticated Base, Quoins, Belt Cornices & Pilasters
    # Dark granite rusticated base plinth around building (split cleanly at front entrance)
    create_box("Ext_Plinth_FrontL", -11.06, -4.40, -7.56, -7.49, -0.36, 0.92, mats["stone_dark"], ext)
    create_box("Ext_Plinth_FrontR", 4.40, 11.06, -7.56, -7.49, -0.36, 0.92, mats["stone_dark"], ext)
    create_box("Ext_Plinth_Back", -11.06, 11.06, 7.49, 7.56, -0.36, 0.92, mats["stone_dark"], ext)
    create_box("Ext_Plinth_Left", -11.06, -10.99, -7.50, 7.50, -0.36, 0.92, mats["stone_dark"], ext)
    create_box("Ext_Plinth_Right", 10.99, 11.06, -7.50, 7.50, -0.36, 0.92, mats["stone_dark"], ext)

    # Corner Stone Quoins (alternating projecting stone blocks at all 4 corners)
    for cx_sign, cx in [(-1, BLDG_X0), (1, BLDG_X1)]:
        for cy_sign, cy in [(-1, BLDG_Y0), (1, BLDG_Y1)]:
            for q_idx in range(11):
                qz0 = 1.00 + q_idx * 0.68
                qz1 = qz0 + 0.56
                qw_x = 0.58 if q_idx % 2 == 0 else 0.36
                qw_y = 0.36 if q_idx % 2 == 0 else 0.58
                qx0 = cx - 0.05 if cx_sign < 0 else cx - qw_x
                qx1 = cx + qw_x if cx_sign < 0 else cx + 0.05
                qy0 = cy - 0.05 if cy_sign < 0 else cy - qw_y
                qy1 = cy + qw_y if cy_sign < 0 else cy + 0.05
                create_box(f"Quoin_{cx_sign}_{cy_sign}_{q_idx}", qx0, qx1, qy0, qy1, qz0, qz1, mats["stone_trim"], ext, bevel=0.01)

    # Vertical Civic Pilasters along front facade between bays
    for px in [-7.12, -3.95, 3.95, 7.12]:
        create_box(f"Front_Pilaster_{px:.1f}", px - 0.24, px + 0.24, -7.58, -7.49, 0.92, 8.60, mats["stone_trim"], ext, bevel=0.012)

    # Mid-floor Belt Cornice (split cleanly around Back Stairwell window)
    create_box("Ext_Belt_FrontL", -11.12, -3.70, -7.62, -7.50, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)
    create_box("Ext_Belt_FrontR", 3.70, 11.12, -7.62, -7.50, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)
    create_box("Ext_Belt_BackL", -11.12, -2.20, 7.50, 7.62, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)
    create_box("Ext_Belt_BackR", 2.20, 11.12, 7.50, 7.62, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)
    create_box("Ext_Belt_Left", -11.12, -11.00, -7.50, 7.50, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)
    create_box("Ext_Belt_Right", 11.00, 11.12, -7.50, 7.50, 4.30, 4.64, mats["stone_trim"], ext, bevel=0.015)

    # Heavy Upper Roof Cornice & Classical Parapet Balustrade
    create_box("Ext_TopCornice_F", -11.24, 11.24, -7.74, -7.50, 8.58, 9.05, mats["stone_trim"], ext, bevel=0.02)
    create_box("Ext_TopCornice_B", -11.24, 11.24, 7.50, 7.74, 8.58, 9.05, mats["stone_trim"], ext, bevel=0.02)
    create_box("Ext_TopCornice_L", -11.24, -11.00, -7.50, 7.50, 8.58, 9.05, mats["stone_trim"], ext, bevel=0.02)
    create_box("Ext_TopCornice_R", 11.00, 11.24, -7.50, 7.50, 8.58, 9.05, mats["stone_trim"], ext, bevel=0.02)

    # Parapet Wall + Stone Coping (skip center front where Pediment sits)
    create_box("Ext_Parapet_FL", -11.08, -4.35, -7.58, -7.25, 9.05, 9.65, mats["stone_wall"], ext)
    create_box("Ext_Parapet_FR", 4.35, 11.08, -7.58, -7.25, 9.05, 9.65, mats["stone_wall"], ext)
    create_box("Ext_Parapet_B", -11.08, 11.08, 7.25, 7.58, 9.05, 9.65, mats["stone_wall"], ext)
    create_box("Ext_Parapet_L", -11.08, -10.75, -7.25, 7.25, 9.05, 9.65, mats["stone_wall"], ext)
    create_box("Ext_Parapet_R", 10.75, 11.08, -7.25, 7.25, 9.05, 9.65, mats["stone_wall"], ext)

    # Hip Slate Roof rising inside the Parapet
    rbm = bmesh.new()
    rx0, rx1, ry0, ry1, rz0 = -10.85, 10.85, -7.35, 7.35, 9.15
    hr_x0, hr_x1, hr_z = -5.20, 5.20, 11.35
    v_fl = rbm.verts.new((rx0, ry0, rz0))
    v_fr = rbm.verts.new((rx1, ry0, rz0))
    v_br = rbm.verts.new((rx1, ry1, rz0))
    v_bl = rbm.verts.new((rx0, ry1, rz0))
    v_rl = rbm.verts.new((hr_x0, 0.0, hr_z))
    v_rr = rbm.verts.new((hr_x1, 0.0, hr_z))
    for f in [
        (v_fl, v_fr, v_rr, v_rl),
        (v_fr, v_br, v_rr),
        (v_br, v_bl, v_rl, v_rr),
        (v_bl, v_fl, v_rl),
        (v_fl, v_bl, v_br, v_fr),
    ]:
        rbm.faces.new(f)
    bmesh.ops.recalc_face_normals(rbm, faces=rbm.faces[:])
    rmesh = bpy.data.meshes.new("Roof_Hip_Slate_Mesh")
    rbm.to_mesh(rmesh)
    rbm.free()
    robj = bpy.data.objects.new("Roof_Hip_Slate", rmesh)
    robj.data.materials.append(mats["slate_roof"])
    link_obj(robj, ext)

    # 1.7 Grand 2-Story Columned Portico + Triangular Classical Pediment
    # 4 Giant Stone Columns along Y = -9.65
    for cx in [-3.85, -2.35, 2.35, 3.85]:
        create_box(f"Portico_ColBase_{cx:.1f}", cx - 0.36, cx + 0.36, -10.01, -9.29, 0.00, 0.42, mats["stone_dark"], ext, bevel=0.015)
        create_frustum(f"Portico_ColShaft_{cx:.1f}", (cx, -9.65, 4.22), 0.27, 0.23, 7.60, 20, mats["stone_trim"], ext)
        create_box(f"Portico_ColCap_{cx:.1f}", cx - 0.35, cx + 0.35, -10.00, -9.30, 8.02, 8.36, mats["stone_dark"], ext, bevel=0.015)

    # Portico Roof Entablature & Frieze Slab (connecting portico columns back to facade)
    create_box("Portico_Entablature", -4.35, 4.35, -10.18, -7.50, 8.36, 9.08, mats["stone_trim"], ext, bevel=0.02)
    create_box("Portico_Frieze_Dark", -4.15, 4.15, -10.20, -10.16, 8.46, 8.98, mats["sign_slate"], ext)

    # Triangular Classical Pediment above Portico (Z: 9.08..10.85)
    pbm = bmesh.new()
    py_f, py_b = -10.24, -7.50
    pz_b, pz_p = 9.08, 10.85
    pv = [
        pbm.verts.new((-4.45, py_f, pz_b)),
        pbm.verts.new((4.45, py_f, pz_b)),
        pbm.verts.new((0.0, py_f, pz_p)),
        pbm.verts.new((-4.45, py_b, pz_b)),
        pbm.verts.new((4.45, py_b, pz_b)),
        pbm.verts.new((0.0, py_b, pz_p)),
    ]
    for f in [(0, 1, 2), (5, 4, 3), (0, 2, 5, 3), (1, 4, 5, 2), (0, 3, 4, 1)]:
        pbm.faces.new([pv[i] for i in f])
    bmesh.ops.recalc_face_normals(pbm, faces=pbm.faces[:])
    pmesh = bpy.data.meshes.new("Portico_Pediment_Mesh")
    pbm.to_mesh(pmesh)
    pbm.free()
    pobj = bpy.data.objects.new("Portico_Pediment", pmesh)
    pobj.data.materials.append(mats["stone_wall"])
    link_obj(pobj, ext)

    # Portico Frieze Brass Lettering ("W.C.P.D.  POLIZEIPRÄSIDIUM")
    create_3d_text(
        "Portico_Sign_Text",
        "W.C.P.D.",
        location=(0.0, -10.21, 8.72),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.40,
        extrude=0.025,
        mat=mats["brass"],
        col=ext,
    )

    # 1.8 Traditional Police Blue Globe Lanterns flanking the Main Entrance + Street Lamps
    for lx in [-2.25, 2.25]:
        # Wall Bracket + Brass Ring + Glowing Blue Precinct Globe
        create_box(f"BlueLantern_Bracket_{lx:.1f}", lx - 0.04, lx + 0.04, -7.82, -7.49, 2.55, 2.62, mats["dark_steel"], ext)
        create_cylinder(f"BlueLantern_Ped_{lx:.1f}", (lx, -7.78, 2.66), 0.11, 0.08, 16, mats["brass"], ext)
        create_uv_sphere(f"BlueLantern_Globe_{lx:.1f}", (lx, -7.78, 2.86), 0.18, mats["police_globe"], ext)

    # Classic Vintage Street Lamps on the Forecourt Plaza
    for sl_name, lx, ly in [
        ("Lamp_Plaza_L", -5.20, -14.20),
        ("Lamp_Plaza_R", 9.60, -14.20),
        ("Lamp_Steps_L", -4.70, -11.30),
    ]:
        create_cylinder(f"{sl_name}_Base", (lx, ly, -0.10), 0.20, 0.52, 16, mats["dark_steel"], ext)
        create_cylinder(f"{sl_name}_Post", (lx, ly, 1.45), 0.065, 2.60, 14, mats["dark_steel"], ext)
        create_frustum(f"{sl_name}_Head", (lx, ly, 2.95), 0.14, 0.24, 0.34, 6, mats["led_warm"], ext)
        create_frustum(f"{sl_name}_Cap", (lx, ly, 3.18), 0.27, 0.04, 0.14, 6, mats["dark_steel"], ext)

    # 1.9 FREESTANDING MONUMENT SIGN IN FRONT OF THE BUILDING ("W.C.P.D. / POLIZEIPRÄSIDIUM")
    # Standing prominently on the front plaza (X: 4.40..8.60, Y: -13.50..-12.65)
    # Unobstructed view from both straight-on and 3/4 exterior views!
    sx0, sx1 = 4.40, 8.60
    sy0, sy1 = -13.50, -12.70
    scx = 0.5 * (sx0 + sx1)

    # Stepped Granite Plinth Base
    create_box("FrontSign_Plinth1", sx0 - 0.22, sx1 + 0.22, sy0 - 0.18, sy1 + 0.18, -0.36, -0.14, mats["stone_dark"], ext, bevel=0.015)
    create_box("FrontSign_Plinth2", sx0 - 0.10, sx1 + 0.10, sy0 - 0.08, sy1 + 0.08, -0.14, 0.08, mats["stone_trim"], ext, bevel=0.012)
    # Main Grey Stone Monument Body + Flanking Stone Piers + Stone Cap
    create_box("FrontSign_Body", sx0, sx1, sy0, sy1, 0.08, 1.56, mats["stone_wall"], ext, bevel=0.015)
    create_box("FrontSign_PierL", sx0 - 0.14, sx0 + 0.24, sy0 - 0.06, sy1 + 0.06, 0.08, 1.72, mats["stone_dark"], ext, bevel=0.015)
    create_box("FrontSign_PierR", sx1 - 0.24, sx1 + 0.14, sy0 - 0.06, sy1 + 0.06, 0.08, 1.72, mats["stone_dark"], ext, bevel=0.015)
    create_box("FrontSign_Cap", sx0 - 0.22, sx1 + 0.22, sy0 - 0.12, sy1 + 0.12, 1.56, 1.78, mats["stone_trim"], ext, bevel=0.02)

    # Dark Slate Plaque + Brass Trim Border on Front Face (-Y)
    create_box("FrontSign_BrassFrame", sx0 + 0.34, sx1 - 0.34, sy0 - 0.03, sy0, 0.24, 1.42, mats["brass"], ext, bevel=0.008)
    create_box("FrontSign_SlateTablet", sx0 + 0.39, sx1 - 0.39, sy0 - 0.045, sy0 - 0.02, 0.29, 1.37, mats["sign_slate"], ext, bevel=0.006)

    # Bold 3D Brass Lettering on Monument Sign
    create_3d_text(
        "FrontSign_Text_WCPD",
        "W.C.P.D.",
        location=(scx, sy0 - 0.052, 1.00),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.44,
        extrude=0.03,
        mat=mats["brass"],
        col=ext,
    )
    create_3d_text(
        "FrontSign_Text_Praesidium",
        "POLIZEIPRÄSIDIUM",
        location=(scx, sy0 - 0.052, 0.56),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.22,
        extrude=0.02,
        mat=mats["plaster_modern"],
        col=ext,
    )

    # Small W.C.P.D. Police Blue Stripe Accent & Brass Shield Emblem on Monument Sign
    create_box("FrontSign_BlueBar", sx0 + 0.55, sx1 - 0.55, sy0 - 0.055, sy0 - 0.042, 0.75, 0.80, mats["police_blue"], ext)

    # Stone Security Bollards across Front Plaza
    for bx in [-9.0, -7.2, -5.4, 3.6, 9.4]:
        create_cylinder(f"Plaza_Bollard_{bx:.1f}", (bx, -14.85, 0.08), 0.13, 0.88, 12, mats["stone_dark"], ext)
        create_uv_sphere(f"Plaza_BollardCap_{bx:.1f}", (bx, -14.85, 0.52), 0.13, mats["brass"], ext, segments=12, rings=8)


# ==============================================================================
# 2. Grand Imperial Staircase & Atrium Gallery Railings
# ==============================================================================
def build_staircase_and_railings(mats, cols):
    intr = cols["int"]

    # Grand Imperial Staircase in X: -3.15..+3.15, Y: 0.60..7.10, Z: 0.00..4.60
    # Lower Central Flight: 13 treads rising from Y=0.60, Z=0.00 -> Y=4.65, Z=2.30
    n_low = 13
    run_low = (4.65 - 0.60) / n_low
    rise = UF_Z0 / (n_low * 2)  # 4.60 / 26 = 0.1769 m
    for i in range(n_low):
        y0 = 0.60 + i * run_low
        y1 = y0 + run_low + 0.02
        z1 = (i + 1) * rise
        create_box(f"Stair_Low_Tread_{i+1}", -1.35, 1.35, y0, y1, z1 - 0.06, z1, mats["oak"], intr, bevel=0.005)
        create_box(f"Stair_Low_Riser_{i+1}", -1.32, 1.32, y0, y0 + 0.03, z1 - rise, z1 - 0.06, mats["stone_trim"], intr)

    # Solid stepped/sloped stringer cheeks under lower flight
    for sx_name, sx in [("L", -1.42), ("R", 1.35)]:
        sbm = bmesh.new()
        v = [
            sbm.verts.new((sx, 0.60, 0.00)),
            sbm.verts.new((sx + 0.07, 0.60, 0.00)),
            sbm.verts.new((sx + 0.07, 4.65, 2.30)),
            sbm.verts.new((sx, 4.65, 2.30)),
            sbm.verts.new((sx, 0.60, 0.22)),
            sbm.verts.new((sx + 0.07, 0.60, 0.22)),
            sbm.verts.new((sx + 0.07, 4.65, 2.52)),
            sbm.verts.new((sx, 4.65, 2.52)),
        ]
        for f in [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (2, 6, 7, 3), (1, 5, 6, 2), (3, 7, 4, 0)]:
            sbm.faces.new([v[k] for k in f])
        bmesh.ops.recalc_face_normals(sbm, faces=sbm.faces[:])
        sm = bpy.data.meshes.new(f"Stair_Low_Stringer_{sx_name}_Mesh")
        sbm.to_mesh(sm)
        sbm.free()
        so = bpy.data.objects.new(f"Stair_Low_Stringer_{sx_name}", sm)
        so.data.materials.append(mats["dark_steel"])
        link_obj(so, intr)

    # Mid-Landing Platform (X: -3.15..+3.15, Y: 4.65..7.10, Z: 2.12..2.30)
    create_box("Stair_MidLanding", -3.15, 3.15, 4.65, 7.10, 2.12, 2.30, mats["floor_terrazzo"], intr)
    create_box("Stair_MidLanding_Facia", -3.15, 3.15, 4.60, 4.66, 2.12, 2.32, mats["oak"], intr)
    # Two supporting stone/steel columns under mid-landing
    create_cylinder("Stair_SupportCol_L", (-2.85, 4.85, 1.06), 0.14, 2.12, 16, mats["stone_dark"], intr)
    create_cylinder("Stair_SupportCol_R", (2.85, 4.85, 1.06), 0.14, 2.12, 16, mats["stone_dark"], intr)

    # Symmetrical Upper Side Flights (Left: X=-3.15..-1.48, Right: X=1.48..3.15)
    # 13 treads returning forward from Y=4.65 (Z=2.30) -> Y=1.20 (Z=4.60)
    n_up = 13
    run_up = (4.65 - 1.20) / n_up
    for side_tag, ux0, ux1 in [("L", -3.15, -1.48), ("R", 1.48, 3.15)]:
        for i in range(n_up):
            y1 = 4.65 - i * run_up
            y0 = y1 - run_up - 0.02
            z1 = 2.30 + (i + 1) * rise
            create_box(f"Stair_Up_{side_tag}_Tread_{i+1}", ux0, ux1, y0, y1, z1 - 0.06, z1, mats["oak"], intr, bevel=0.005)
            create_box(f"Stair_Up_{side_tag}_Riser_{i+1}", ux0 + 0.03, ux1 - 0.03, y1 - 0.03, y1, z1 - rise, z1 - 0.06, mats["stone_trim"], intr)

    # Lower Flight Handrails (dark steel posts + warm oak top rail)
    for sx_name, rx in [("L", -1.39), ("R", 1.39)]:
        for k in range(6):
            frac = k / 5.0
            py = 0.65 + frac * 3.95
            pz = frac * 2.30
            create_box(f"Stair_Low_Post_{sx_name}_{k}", rx - 0.02, rx + 0.02, py - 0.02, py + 0.02, pz, pz + 0.96, mats["dark_steel"], intr)
        # Sloped oak handrail
        hbm = bmesh.new()
        v = [
            hbm.verts.new((rx - 0.035, 0.62, 0.94)),
            hbm.verts.new((rx + 0.035, 0.62, 0.94)),
            hbm.verts.new((rx + 0.035, 4.65, 3.24)),
            hbm.verts.new((rx - 0.035, 4.65, 3.24)),
            hbm.verts.new((rx - 0.035, 0.62, 1.00)),
            hbm.verts.new((rx + 0.035, 0.62, 1.00)),
            hbm.verts.new((rx + 0.035, 4.65, 3.30)),
            hbm.verts.new((rx - 0.035, 4.65, 3.30)),
        ]
        for f in [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (2, 6, 7, 3), (1, 5, 6, 2), (3, 7, 4, 0)]:
            hbm.faces.new([v[k] for k in f])
        bmesh.ops.recalc_face_normals(hbm, faces=hbm.faces[:])
        hm = bpy.data.meshes.new(f"Stair_Low_Handrail_{sx_name}_Mesh")
        hbm.to_mesh(hm)
        hbm.free()
        ho = bpy.data.objects.new(f"Stair_Low_Handrail_{sx_name}", hm)
        ho.data.materials.append(mats["oak"])
        link_obj(ho, intr)

    # Modern Glass & Dark-Steel Balustrades on 2nd Floor Bridge & Atrium Edges
    def build_glass_railing(rname, axis, u0, u1, t_pos, z_base):
        h = 1.02
        if axis == "X":
            create_box(f"{rname}_Glass", u0 + 0.04, u1 - 0.04, t_pos - 0.01, t_pos + 0.01, z_base + 0.06, z_base + h - 0.04, mats["glass"], intr)
            create_box(f"{rname}_TopRail", u0, u1, t_pos - 0.035, t_pos + 0.035, z_base + h - 0.04, z_base + h + 0.01, mats["oak"], intr, bevel=0.006)
            n_posts = max(2, int((u1 - u0) / 1.1) + 1)
            for p in range(n_posts):
                pu = u0 + (u1 - u0) * p / (n_posts - 1)
                create_box(f"{rname}_Post_{p}", pu - 0.02, pu + 0.02, t_pos - 0.025, t_pos + 0.025, z_base, z_base + h - 0.04, mats["dark_steel"], intr)
        else:
            create_box(f"{rname}_Glass", t_pos - 0.01, t_pos + 0.01, u0 + 0.04, u1 - 0.04, z_base + 0.06, z_base + h - 0.04, mats["glass"], intr)
            create_box(f"{rname}_TopRail", t_pos - 0.035, t_pos + 0.035, u0, u1, z_base + h - 0.04, z_base + h + 0.01, mats["oak"], intr, bevel=0.006)
            n_posts = max(2, int((u1 - u0) / 1.1) + 1)
            for p in range(n_posts):
                pu = u0 + (u1 - u0) * p / (n_posts - 1)
                create_box(f"{rname}_Post_{p}", t_pos - 0.025, t_pos + 0.025, pu - 0.02, pu + 0.02, z_base, z_base + h - 0.04, mats["dark_steel"], intr)

    # Bridge overlooking Front Entrance Atrium (Y = -1.16, X: -2.40..+2.40)
    build_glass_railing("Rail_Atrium_Bridge", "X", -2.38, 2.38, -1.16, UF_Z0)
    # Bridge overlooking Back Imperial Stairwell (Y = +1.16, X: -1.48..+1.48 between stair landings!)
    build_glass_railing("Rail_Stair_Gallery", "X", -1.48, 1.48, 1.16, UF_Z0)
    # Atrium Left & Right Side Edges (along X = -2.38 and X = +2.38, Y: -7.12..-1.20)
    # Note: Left and Right office walls sit here with tall interior clerestory glass or balustrade walls!


# ==============================================================================
# 3. Ground Floor Interior (Grand Entrance Lobby + Mixed Heritage/Modern Zones)
# ==============================================================================
def build_ground_floor_interior(mats, cols):
    intr = cols["int"]
    dw = cols["dw"]
    gf = cols["gf"]
    props = cols["props"]

    # Grand Interior Stone Columns framing the double-height Entrance Atrium!
    # Classic heritage stone columns modernized with sleek black steel collar rings
    for cx in [-3.10, 3.10]:
        for cy in [-4.50, -0.60]:
            create_box(f"GF_AtriumCol_Base_{cx:.0f}_{cy:.0f}", cx - 0.34, cx + 0.34, cy - 0.34, cy + 0.34, 0.00, 0.45, mats["stone_dark"], intr, bevel=0.015)
            create_cylinder(f"GF_AtriumCol_Shaft_{cx:.0f}_{cy:.0f}", (cx, cy, 2.30), 0.24, 3.70, 20, mats["stone_trim"], intr)
            create_box(f"GF_AtriumCol_Cap_{cx:.0f}_{cy:.0f}", cx - 0.34, cx + 0.34, cy - 0.34, cy + 0.34, 4.15, GF_CEIL_Z, mats["stone_dark"], intr, bevel=0.015)

    # 3.1 Modern W.C.P.D. Reception / Leitstelle (Left Front Wing: X: -9.8..-4.2, Y: -4.2..-1.2)
    # Accent dark-slate wall behind Reception + vertical warm oak slats + glowing W.C.P.D. sign
    create_box("GF_Reception_BackWall", -10.64, -4.40, 1.18, 1.36, 0.00, GF_CEIL_Z, mats["accent_slate"], intr)
    # Modern vertical oak slat feature panel behind reception
    for i in range(28):
        sx = -9.60 + i * 0.16
        create_box(f"GF_Reception_Slat_{i}", sx, sx + 0.06, 1.14, 1.18, 0.85, 3.65, mats["oak"], gf)
    create_3d_text(
        "GF_Lobby_WCPD_Sign",
        "W.C.P.D. EMPFANG",
        location=(-7.40, 1.12, 2.85),
        rotation=(math.pi / 2.0, 0.0, 0.0),
        size=0.34,
        extrude=0.02,
        mat=mats["brass"],
        col=gf,
    )

    # Curved/L-Shaped Modern Reception Desk (X: -9.2..-4.6, Y: -2.4..-1.3)
    create_box("GF_RecDesk_Body", -9.20, -4.60, -2.35, -1.65, 0.00, 1.05, mats["stone_dark"], gf)
    create_box("GF_RecDesk_Top", -9.26, -4.54, -2.42, -1.58, 1.05, 1.12, mats["oak"], gf, bevel=0.01)
    create_box("GF_RecDesk_Side", -9.20, -8.50, -2.35, 0.40, 0.00, 1.05, mats["stone_dark"], gf)
    create_box("GF_RecDesk_SideTop", -9.26, -8.44, -2.42, 0.44, 1.05, 1.12, mats["oak"], gf, bevel=0.01)
    # Front vertical oak slats on Reception Desk
    for i in range(26):
        sx = -9.05 + i * 0.17
        create_box(f"GF_RecDesk_Slat_{i}", sx, sx + 0.05, -2.38, -2.35, 0.08, 1.04, mats["oak"], gf)
    # Modern Glass Security Screen on top of counter
    create_box("GF_RecDesk_Glass1", -8.30, -5.00, -2.32, -2.30, 1.12, 1.78, mats["glass"], gf)
    for gx in [-8.30, -6.65, -5.00]:
        create_box(f"GF_RecDesk_Post_{gx:.2f}", gx - 0.02, gx + 0.02, -2.34, -2.28, 1.12, 1.80, mats["brushed_steel"], gf)

    # Dual Monitor Reception Workstations
    for idx, mx in enumerate([-7.60, -5.80]):
        make_monitor_setup(f"GF_Rec_PC_{idx}", mx, -1.85, 1.12, 0.0, mats, props)
        make_office_chair(f"GF_Rec_Chair_{idx}", mx, -1.05, 0.00, 0.0, mats, gf)

    # 3.2 Ground Floor Briefing & Evidence Room (Back-Left: X: -10.65..-3.60, Y: 1.36..7.15)
    # Entrance door from lobby on side wall X = -3.60..-3.44
    build_wall_with_openings(
        "GF_Briefing_WallR", "Y", 1.36, 7.15, -3.60, -3.44, 0.00, GF_CEIL_Z,
        [(2.10, 3.20, 0.00, 2.35)], mats["plaster_modern"], mats["plaster_modern"], intr,
    )
    build_door(
        "Door_GF_Briefing", "Y", 2.10, 3.20, -3.52, 0.00, 2.35,
        mats, dw, leaf_mat_key="white_wood", frame_mat_key="white_wood", open_angle=20.0,
    )
    # Briefing Conference Table + 6 Chairs + Digital Wall Display
    create_box("GF_Brief_TableTop", -8.60, -5.20, 3.50, 5.10, 0.74, 0.80, mats["oak"], gf, bevel=0.01)
    for lx in [-8.40, -5.40]:
        for ly in [3.65, 4.95]:
            create_box(f"GF_Brief_Leg_{lx:.1f}_{ly:.1f}", lx - 0.04, lx + 0.04, ly - 0.04, ly + 0.04, 0.00, 0.74, mats["dark_steel"], gf)
    for idx, cx in enumerate([-8.00, -6.90, -5.80]):
        make_visitor_chair(f"GF_Brief_ChairS_{idx}", cx, 3.05, 0.00, 180.0, mats, gf)
        make_visitor_chair(f"GF_Brief_ChairN_{idx}", cx, 5.55, 0.00, 0.0, mats, gf)
    # Large Wall Monitor / Case Display on North Wall
    create_box("GF_Brief_ScreenFrame", -8.20, -5.60, 7.06, 7.14, 1.45, 2.85, mats["dark_steel"], props)
    create_box("GF_Brief_ScreenGlow", -8.12, -5.68, 7.04, 7.07, 1.53, 2.77, mats["screen_glow"], props)

    # 3.3 Public Waiting Lounge & Patrol Duty Desks (Right Wing: X: +3.8..+10.65)
    # Modern Leather Waiting Sofas + Coffee Tables (Front-Right: Y: -6.2..-2.5)
    make_modern_sofa("GF_Wait_Sofa1", 7.40, -5.40, 0.00, 0.0, mats, gf)
    make_modern_sofa("GF_Wait_Sofa2", 7.40, -2.50, 0.00, 180.0, mats, gf)
    create_box("GF_Wait_CoffeeTable", 6.40, 8.40, -4.35, -3.55, 0.42, 0.47, mats["oak"], gf, bevel=0.008)
    for lx in [6.48, 8.32]:
        for ly in [-4.27, -3.63]:
            create_box(f"GF_Wait_CTLeg_{lx:.2f}_{ly:.2f}", lx - 0.025, lx + 0.025, ly - 0.025, ly + 0.025, 0.00, 0.42, mats["dark_steel"], gf)
    create_box("GF_Wait_Rug", 5.60, 9.20, -6.10, -1.80, 0.002, 0.014, mats["rug_modern"], gf)

    # Duty Officer Desks (Mid-Right: X: 5.5..9.8, Y: -0.6..2.2)
    for idx, dy in enumerate([-0.30, 1.50]):
        make_modern_desk(f"GF_DutyDesk_{idx}", 7.60, dy, 0.00, -90.0, mats, gf, props)
        make_office_chair(f"GF_DutyChair_{idx}", 8.55, dy, 0.00, -90.0, mats, gf)

    # Back-Right Processing / WC Partition (X: +3.60..+10.65, Y: +3.40..+7.15)
    build_wall_with_openings(
        "GF_Proc_WallFront", "X", 3.60, INT_X1, 3.40, 3.56, 0.00, GF_CEIL_Z,
        [(4.40, 5.45, 0.00, 2.35), (6.30, 8.80, 1.00, 2.35)],
        mats["plaster_modern"], mats["plaster_modern"], intr,
    )
    build_door("Door_GF_Processing", "X", 4.40, 5.45, 3.48, 0.00, 2.35, mats, dw, leaf_mat_key="white_wood", frame_mat_key="white_wood")
    create_box("GF_Proc_Glass", 6.30, 8.80, 3.47, 3.49, 1.00, 2.35, mats["glass"], dw)

    # Grand Lobby Potted Plants & Chandelier / Linear LED Lighting Fixtures
    for px, py in [(-2.65, -6.55), (2.65, -6.55), (-4.20, -2.60), (9.90, -6.40), (9.90, 2.60)]:
        make_potted_plant(f"GF_Plant_{px:.1f}_{py:.1f}", px, py, 0.00, 1.25, mats, props)

    # Modern Suspended Ring/Linear Chandelier hanging down into the Double-Height Atrium!
    make_atrium_chandelier("Atrium_Chandelier_Main", 0.0, -4.10, UF_CEIL_Z, 5.40, mats, props)


# ==============================================================================
# 4. Second Floor Corridor & 4 LARGE Kommissar Offices
#    Each has: White Wooden Door + Large Interior Glass Window + Venetian Blinds
# ==============================================================================
def build_second_floor_and_offices(mats, cols):
    intr = cols["int"]
    dw = cols["dw"]
    uf = cols["uf"]
    props = cols["props"]

    z0 = UF_Z0
    zc = UF_CEIL_Z

    # 4.1 Atrium Side Enclosure Walls (X = -2.40 and X = +2.40, Y: -7.15..-1.20)
    # Gives Protagonist Office (Front-Left) and Senior Kommissar Office (Front-Right)
    # private walls while letting light through upper clerestory glass!
    for side_tag, wx, t0, t1 in [("L", -2.40, -2.48, -2.32), ("R", 2.40, 2.32, 2.48)]:
        build_wall_with_openings(
            f"UF_Atrium_SideWall_{side_tag}", "Y", INT_Y0, -1.20, t0, t1, z0, zc,
            [(-5.60, -2.60, z0 + 2.35, z0 + 3.45)],
            mats["plaster_modern"], mats["plaster_modern"], intr,
        )
        create_box(f"UF_Atrium_ClerestoryGlass_{side_tag}", t0 + 0.07, t1 - 0.07, -5.60, -2.60, z0 + 2.35, z0 + 3.45, mats["glass_frosted"], dw)

    # --------------------------------------------------------------------------
    # OFFICE 1: PROTAGONIST'S OFFICE (Front-Left: X: -10.65..-2.40, Y: -7.15..-1.20)
    # --------------------------------------------------------------------------
    # Corridor Wall at Y: -1.20..-1.04, X: -10.65..-2.40
    # - White Wood Door at X: -4.25..-3.15
    # - Large Glass Window at X: -9.00..-5.00, Z: z0+0.90..z0+2.75
    build_wall_with_openings(
        "UF_Off1_CorridorWall", "X", INT_X0, -2.40, -1.20, -1.04, z0, zc,
        [
            (-4.25, -3.15, z0, z0 + 2.35),
            (-9.00, -5.00, z0 + 0.90, z0 + 2.75),
        ],
        mats["plaster_modern"], mats["plaster_hall"], intr,
    )
    build_door(
        "Door_UF_Protagonist", "X", -4.25, -3.15, -1.12, z0, z0 + 2.35,
        mats, dw,
        leaf_mat_key="white_wood", frame_mat_key="white_wood", handle_mat_key="dark_steel",
        double=False, glazed=False, open_angle=-16.0,
        nameplate_text="KOMMISSAR", nameplate_dir=1,
    )
    # Corridor 3D brass/slate plaque next to Protagonist's door
    create_box("Plaque_Protagonist_Bg", -4.82, -4.34, -1.04, -1.01, z0 + 1.48, z0 + 1.66, mats["sign_slate"], props)
    create_3d_text(
        "Plaque_Protagonist_Txt",
        "KOMMISSAR",
        location=(-4.58, -1.005, z0 + 1.57),
        rotation=(math.pi / 2.0, 0.0, math.pi),
        size=0.065,
        extrude=0.005,
        mat=mats["brass"],
        col=props,
    )
    # Interior Glass Window + Venetian Blinds (half-open 28 deg tilt, fully lowered)
    build_office_window_with_blinds(
        "Win_UF_Protagonist", -9.00, -5.00, -1.12, z0 + 0.90, z0 + 2.75,
        blind_side_dir=-1, blind_tilt_deg=28.0, blind_drop_frac=0.95,
        mats=mats, col=dw,
    )

    # Protagonist's Office Furnishing (50 m² spacious executive noir-modern room!)
    # Accent wall on West side (X = -10.64)
    create_box("Off1_Accent_Left", -10.65, -10.62, -7.15, -1.20, z0, zc, mats["accent_navy"], intr)
    # Large Executive Desk (facing South-East / toward door & windows)
    make_executive_desk("Off1_ExecDesk", -6.50, -4.20, z0, 0.0, mats, uf, props, with_banker_lamp=True)
    make_office_chair("Off1_ExecChair", -6.50, -3.35, z0, 0.0, mats, uf)
    # Visitor Leather Armchairs in front of desk
    make_visitor_chair("Off1_VisitChair_L", -7.05, -5.25, z0, 165.0, mats, uf, leather=True)
    make_visitor_chair("Off1_VisitChair_R", -5.95, -5.25, z0, 195.0, mats, uf, leather=True)
    # Lounge / Briefing Corner (Front-Left near tall windows: X: -10.1..-7.9, Y: -6.7..-4.6)
    make_modern_sofa("Off1_Sofa", -9.15, -6.30, z0, 0.0, mats, uf, cognac=True)
    create_box("Off1_CoffeeTable", -9.75, -8.55, -5.30, -4.65, z0 + 0.42, z0 + 0.47, mats["walnut"], uf, bevel=0.008)
    for lx in [-9.68, -8.62]:
        for ly in [-5.23, -4.72]:
            create_box(f"Off1_CTLeg_{lx:.2f}_{ly:.2f}", lx - 0.02, lx + 0.02, ly - 0.02, ly + 0.02, z0, z0 + 0.42, mats["dark_steel"], uf)
    create_box("Off1_Rug", -10.15, -5.40, -6.85, -3.20, z0 + 0.002, z0 + 0.015, mats["rug_modern"], uf)
    # Investigation Corkboard on East Wall (X = -2.49)
    make_evidence_board("Off1_EvidenceBoard", -2.50, -3.80, z0 + 1.55, axis="Y", dir_sign=-1, mats=mats, col=props)
    # Tall Bookshelf along West Wall (between the two windows: Y: -2.9..-0.9)
    make_bookshelf("Off1_Bookshelf", -10.58, -10.15, -2.95, -1.45, z0, mats, uf, props)
    # Protagonist Signature Coat & Fedora Hat Rack near Door!
    make_hat_stand_with_fedora("Off1_HatStand", -2.95, -1.75, z0, mats, props)
    make_potted_plant("Off1_Plant", -10.05, -6.65, z0, 1.15, mats, props)
    make_pendant_lamp("Off1_Pendant_Desk", -6.50, -4.20, zc, z0 + 2.55, mats, props)
    make_pendant_lamp("Off1_Pendant_Lounge", -9.15, -5.20, zc, z0 + 2.65, mats, props)

    # --------------------------------------------------------------------------
    # OFFICE 2: SENIOR KOMMISSAR OFFICE (Front-Right: X: +2.40..+10.65, Y: -7.15..-1.20)
    # --------------------------------------------------------------------------
    build_wall_with_openings(
        "UF_Off2_CorridorWall", "X", 2.40, INT_X1, -1.20, -1.04, z0, zc,
        [
            (3.15, 4.25, z0, z0 + 2.35),
            (5.00, 9.00, z0 + 0.90, z0 + 2.75),
        ],
        mats["plaster_modern"], mats["plaster_hall"], intr,
    )
    build_door(
        "Door_UF_Kommissar2", "X", 3.15, 4.25, -1.12, z0, z0 + 2.35,
        mats, dw,
        leaf_mat_key="white_wood", frame_mat_key="white_wood", handle_mat_key="dark_steel",
        double=False, glazed=False, open_angle=0.0,
        nameplate_text="KOMMISSAR II", nameplate_dir=1,
    )
    # Venetian Blinds set NEARLY CLOSED (78 deg Sichtschutz!)
    build_office_window_with_blinds(
        "Win_UF_Kommissar2", 5.00, 9.00, -1.12, z0 + 0.90, z0 + 2.75,
        blind_side_dir=-1, blind_tilt_deg=78.0, blind_drop_frac=0.95,
        mats=mats, col=dw,
    )
    # Office 2 Furnishing
    make_executive_desk("Off2_ExecDesk", 7.80, -5.20, z0, -90.0, mats, uf, props, with_banker_lamp=False)
    make_office_chair("Off2_ExecChair", 8.65, -5.20, z0, -90.0, mats, uf)
    make_visitor_chair("Off2_Visit1", 6.75, -5.65, z0, 90.0, mats, uf, leather=True)
    make_visitor_chair("Off2_Visit2", 6.75, -4.75, z0, 90.0, mats, uf, leather=True)
    # Conference Table inside Senior Kommissar Office
    create_box("Off2_ConfTop", 3.40, 5.40, -5.80, -4.30, z0 + 0.74, z0 + 0.79, mats["oak"], uf, bevel=0.01)
    for lx in [3.55, 5.25]:
        for ly in [-5.65, -4.45]:
            create_box(f"Off2_ConfLeg_{lx:.2f}_{ly:.2f}", lx - 0.03, lx + 0.03, ly - 0.03, ly + 0.03, z0, z0 + 0.74, mats["dark_steel"], uf)
    for idx, cx in enumerate([3.90, 4.90]):
        make_visitor_chair(f"Off2_ConfC_S_{idx}", cx, -6.20, z0, 180.0, mats, uf)
        make_visitor_chair(f"Off2_ConfC_N_{idx}", cx, -3.90, z0, 0.0, mats, uf)
    make_bookshelf("Off2_Bookshelf", 10.15, 10.58, -2.95, -1.45, z0, mats, uf, props)
    make_potted_plant("Off2_Plant", 10.05, -6.65, z0, 1.10, mats, props)
    make_pendant_lamp("Off2_Pendant", 7.60, -5.00, zc, z0 + 2.60, mats, props)

    # --------------------------------------------------------------------------
    # OFFICE 3: KOMMISSAR 3 OFFICE (Back-Left: X: -10.65..-3.20, Y: +1.20..+7.15)
    # --------------------------------------------------------------------------
    build_wall_with_openings(
        "UF_Off3_CorridorWall", "X", INT_X0, -3.20, 1.04, 1.20, z0, zc,
        [
            (-4.65, -3.55, z0, z0 + 2.35),
            (-9.20, -5.30, z0 + 0.90, z0 + 2.75),
        ],
        mats["plaster_hall"], mats["plaster_modern"], intr,
    )
    # Side wall bordering Imperial Stairwell (X = -3.20..-3.04, Y: 1.20..7.15)
    create_box("UF_Off3_StairWall", -3.20, -3.04, 1.20, INT_Y1, z0, zc, mats["plaster_modern"], intr)

    build_door(
        "Door_UF_Kommissar3", "X", -4.65, -3.55, 1.12, z0, z0 + 2.35,
        mats, dw,
        leaf_mat_key="white_wood", frame_mat_key="white_wood", handle_mat_key="dark_steel",
        double=False, glazed=False, open_angle=0.0,
        nameplate_text="KOMMISSAR III", nameplate_dir=-1,
    )
    # Venetian Blinds set CLOSED (82 deg Sichtschutz!)
    build_office_window_with_blinds(
        "Win_UF_Kommissar3", -9.20, -5.30, 1.12, z0 + 0.90, z0 + 2.75,
        blind_side_dir=1, blind_tilt_deg=82.0, blind_drop_frac=0.96,
        mats=mats, col=dw,
    )
    # Office 3 Furnishing
    make_modern_desk("Off3_Desk", -7.20, 4.80, z0, 0.0, mats, uf, props)
    make_office_chair("Off3_Chair", -7.20, 5.65, z0, 0.0, mats, uf)
    make_visitor_chair("Off3_Visit1", -7.70, 3.75, z0, 180.0, mats, uf)
    make_visitor_chair("Off3_Visit2", -6.70, 3.75, z0, 180.0, mats, uf)
    make_filing_cabinets("Off3_Files", -10.55, 5.70, 3, z0, axis="Y", dir_sign=1, mats=mats, col=uf)
    make_evidence_board("Off3_Board", -3.28, 4.40, z0 + 1.55, axis="Y", dir_sign=-1, mats=mats, col=props)
    make_potted_plant("Off3_Plant", -10.05, 6.65, z0, 1.05, mats, props)
    make_pendant_lamp("Off3_Pendant", -7.20, 4.80, zc, z0 + 2.60, mats, props)

    # --------------------------------------------------------------------------
    # OFFICE 4: KOMMISSAR 4 OFFICE (Back-Right: X: +3.20..+10.65, Y: +1.20..+7.15)
    # --------------------------------------------------------------------------
    build_wall_with_openings(
        "UF_Off4_CorridorWall", "X", 3.20, INT_X1, 1.04, 1.20, z0, zc,
        [
            (3.55, 4.65, z0, z0 + 2.35),
            (5.30, 9.20, z0 + 0.90, z0 + 2.75),
        ],
        mats["plaster_hall"], mats["plaster_modern"], intr,
    )
    # Side wall bordering Imperial Stairwell (X = +3.04..+3.20, Y: 1.20..7.15)
    create_box("UF_Off4_StairWall", 3.04, 3.20, 1.20, INT_Y1, z0, zc, mats["plaster_modern"], intr)

    build_door(
        "Door_UF_Kommissar4", "X", 3.55, 4.65, 1.12, z0, z0 + 2.35,
        mats, dw,
        leaf_mat_key="white_wood", frame_mat_key="white_wood", handle_mat_key="dark_steel",
        double=False, glazed=False, open_angle=-22.0,
        nameplate_text="KOMMISSAR IV", nameplate_dir=-1,
    )
    # Venetian Blinds PARTIALLY RAISED (62% dropped, open slats 18 deg)
    build_office_window_with_blinds(
        "Win_UF_Kommissar4", 5.30, 9.20, 1.12, z0 + 0.90, z0 + 2.75,
        blind_side_dir=1, blind_tilt_deg=18.0, blind_drop_frac=0.62,
        mats=mats, col=dw,
    )
    # Office 4 Furnishing
    make_modern_desk("Off4_Desk", 7.20, 4.80, z0, 0.0, mats, uf, props)
    make_office_chair("Off4_Chair", 7.20, 5.65, z0, 0.0, mats, uf)
    make_visitor_chair("Off4_Visit1", 6.70, 3.75, z0, 180.0, mats, uf)
    make_visitor_chair("Off4_Visit2", 7.70, 3.75, z0, 180.0, mats, uf)
    make_bookshelf("Off4_Bookshelf", 10.15, 10.58, 1.55, 3.05, z0, mats, uf, props)
    make_filing_cabinets("Off4_Files", 10.10, 5.70, 3, z0, axis="Y", dir_sign=-1, mats=mats, col=uf)
    make_potted_plant("Off4_Plant", 10.05, 6.65, z0, 1.05, mats, props)
    make_pendant_lamp("Off4_Pendant", 7.20, 4.80, zc, z0 + 2.60, mats, props)

    # 4.2 Second Floor Corridor Modern Touches (LED ceiling strips, plants, coffee station)
    for lx in [-7.5, -3.8, 0.0, 3.8, 7.5]:
        create_box(f"UF_Corridor_LED_{lx:.1f}", lx - 1.10, lx + 1.10, -0.10, 0.10, zc - 0.03, zc, mats["led_warm"], props)
    for px, py in [(-10.15, 0.0), (10.15, 0.0), (-2.75, 0.80), (2.75, 0.80)]:
        make_potted_plant(f"UF_Corr_Plant_{px:.1f}_{py:.1f}", px, py, z0, 1.00, mats, props)


# ==============================================================================
# 5. Reusable Modern + Heritage Furniture & Prop Builders
# ==============================================================================
def make_monitor_setup(name, x, y, z, rot_deg, mats, col):
    parts = []
    # Dual modern monitors facing +Y (toward the chair) + keyboard on +Y side
    for dx, ang in [(-0.28, 10.0), (0.28, -10.0)]:
        parts.append(create_box(f"{name}_Stand_{dx:.2f}", x + dx - 0.05, x + dx + 0.05, y - 0.04, y + 0.04, z, z + 0.14, mats["dark_steel"], col))
        parts.append(create_box(f"{name}_Base_{dx:.2f}", x + dx - 0.10, x + dx + 0.10, y - 0.06, y + 0.08, z, z + 0.015, mats["dark_steel"], col))
        parts.append(create_box(f"{name}_Frame_{dx:.2f}", x + dx - 0.26, x + dx + 0.26, y - 0.035, y - 0.01, z + 0.12, z + 0.44, mats["dark_steel"], col))
        parts.append(create_box(f"{name}_Screen_{dx:.2f}", x + dx - 0.245, x + dx + 0.245, y - 0.012, y + 0.002, z + 0.135, z + 0.425, mats["screen_glow"], col))
    parts.append(create_box(f"{name}_Keyboard", x - 0.20, x + 0.20, y + 0.08, y + 0.22, z, z + 0.018, mats["dark_steel"], col))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))


def make_modern_desk(name, x, y, z, rot_deg, mats, col, props_col):
    parts = []
    parts.append(create_box(f"{name}_Top", x - 0.90, x + 0.90, y - 0.44, y + 0.44, z + 0.72, z + 0.77, mats["oak"], col, bevel=0.008))
    parts.append(create_box(f"{name}_PedL", x - 0.86, x - 0.38, y - 0.40, y + 0.40, z, z + 0.72, mats["accent_slate"], col))
    parts.append(create_box(f"{name}_LegR1", x + 0.80, x + 0.86, y - 0.40, y - 0.34, z, z + 0.72, mats["dark_steel"], col))
    parts.append(create_box(f"{name}_LegR2", x + 0.80, x + 0.86, y + 0.34, y + 0.40, z, z + 0.72, mats["dark_steel"], col))
    parts.append(create_box(f"{name}_Modesty", x - 0.38, x + 0.80, y - 0.38, y - 0.35, z + 0.30, z + 0.72, mats["accent_slate"], col))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))
    # Add monitors after locating rotated desk center
    make_monitor_setup(f"{name}_Mon", x, y, z + 0.77, rot_deg, mats, props_col)


def make_executive_desk(name, x, y, z, rot_deg, mats, col, props_col, with_banker_lamp=True):
    parts = []
    # Main wide walnut top + side return
    parts.append(create_box(f"{name}_Top", x - 1.15, x + 1.15, y - 0.50, y + 0.50, z + 0.72, z + 0.78, mats["walnut"], col, bevel=0.01))
    parts.append(create_box(f"{name}_PedL", x - 1.10, x - 0.52, y - 0.46, y + 0.46, z, z + 0.72, mats["walnut"], col))
    parts.append(create_box(f"{name}_PedR", x + 0.52, x + 1.10, y - 0.46, y + 0.46, z, z + 0.72, mats["walnut"], col))
    parts.append(create_box(f"{name}_Modesty", x - 0.52, x + 0.52, y - 0.44, y - 0.40, z + 0.15, z + 0.72, mats["accent_slate"], col))
    # Case folders & coffee mug on desk
    parts.append(create_box(f"{name}_Folder1", x - 0.85, x - 0.55, y - 0.25, y + 0.05, z + 0.78, z + 0.81, mats["folder_manila"], props_col))
    parts.append(create_box(f"{name}_Folder2", x - 0.82, x - 0.54, y - 0.22, y + 0.06, z + 0.81, z + 0.835, mats["folder_red"], props_col))
    parts.append(create_cylinder(f"{name}_Mug", (x + 0.72, y - 0.22, z + 0.835), 0.045, 0.11, 14, mats["paper"], props_col))
    if with_banker_lamp:
        parts.append(create_cylinder(f"{name}_LampBase", (x - 0.80, y + 0.25, z + 0.80), 0.09, 0.04, 16, mats["brass"], props_col))
        parts.append(create_cylinder(f"{name}_LampStem", (x - 0.80, y + 0.25, z + 0.96), 0.015, 0.30, 12, mats["brass"], props_col))
        parts.append(create_box(f"{name}_LampShade", x - 0.94, x - 0.66, y + 0.16, y + 0.32, z + 1.07, z + 1.16, mats["banker_green"], props_col, bevel=0.015))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))
    make_monitor_setup(f"{name}_Mon", x + (0.12 if abs(rot_deg) < 1 else 0.0), y, z + 0.78, rot_deg, mats, props_col)


def make_office_chair(name, x, y, z, rot_deg, mats, col):
    parts = []
    parts.append(create_cylinder(f"{name}_Gas", (x, y, z + 0.22), 0.03, 0.36, 12, mats["brushed_steel"], col))
    for k in range(5):
        ang = k * (2 * math.pi / 5.0)
        dx, dy = 0.26 * math.cos(ang), 0.26 * math.sin(ang)
        parts.append(create_box(f"{name}_Foot_{k}", min(x, x + dx) - 0.02, max(x, x + dx) + 0.02, min(y, y + dy) - 0.02, max(y, y + dy) + 0.02, z + 0.03, z + 0.06, mats["dark_steel"], col))
    parts.append(create_box(f"{name}_Seat", x - 0.26, x + 0.26, y - 0.25, y + 0.25, z + 0.42, z + 0.50, mats["leather_dark"], col, bevel=0.015))
    parts.append(create_box(f"{name}_Back", x - 0.25, x + 0.25, y + 0.20, y + 0.28, z + 0.52, z + 1.12, mats["leather_dark"], col, bevel=0.015))
    parts.append(create_box(f"{name}_ArmL", x - 0.29, x - 0.24, y - 0.18, y + 0.20, z + 0.62, z + 0.67, mats["dark_steel"], col))
    parts.append(create_box(f"{name}_ArmR", x + 0.24, x + 0.29, y - 0.18, y + 0.20, z + 0.62, z + 0.67, mats["dark_steel"], col))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))


def make_visitor_chair(name, x, y, z, rot_deg, mats, col, leather=False):
    parts = []
    cmat = mats["leather_cognac"] if leather else mats["fabric_navy"]
    parts.append(create_box(f"{name}_Seat", x - 0.25, x + 0.25, y - 0.24, y + 0.24, z + 0.42, z + 0.49, cmat, col, bevel=0.012))
    parts.append(create_box(f"{name}_Back", x - 0.25, x + 0.25, y + 0.18, y + 0.25, z + 0.49, z + 0.88, cmat, col, bevel=0.012))
    for lx in [x - 0.22, x + 0.22]:
        for ly in [y - 0.21, y + 0.21]:
            parts.append(create_box(f"{name}_Leg_{lx:.2f}_{ly:.2f}", lx - 0.018, lx + 0.018, ly - 0.018, ly + 0.018, z, z + 0.42, mats["dark_steel"], col))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))


def make_modern_sofa(name, x, y, z, rot_deg, mats, col, cognac=False):
    parts = []
    smat = mats["leather_cognac"] if cognac else mats["leather_dark"]
    parts.append(create_box(f"{name}_Base", x - 1.15, x + 1.15, y - 0.44, y + 0.44, z + 0.12, z + 0.36, smat, col, bevel=0.015))
    parts.append(create_box(f"{name}_Cush", x - 1.00, x + 1.00, y - 0.40, y + 0.32, z + 0.36, z + 0.48, smat, col, bevel=0.02))
    parts.append(create_box(f"{name}_Back", x - 1.15, x + 1.15, y + 0.30, y + 0.46, z + 0.36, z + 0.86, smat, col, bevel=0.02))
    parts.append(create_box(f"{name}_ArmL", x - 1.16, x - 0.98, y - 0.42, y + 0.44, z + 0.36, z + 0.66, smat, col, bevel=0.015))
    parts.append(create_box(f"{name}_ArmR", x + 0.98, x + 1.16, y - 0.42, y + 0.44, z + 0.36, z + 0.66, smat, col, bevel=0.015))
    for lx in [x - 1.05, x + 1.05]:
        for ly in [y - 0.36, y + 0.36]:
            parts.append(create_cylinder(f"{name}_Foot_{lx:.2f}_{ly:.2f}", (lx, ly, z + 0.06), 0.025, 0.12, 10, mats["brushed_steel"], col))
    if abs(rot_deg) > 0.1:
        pivot = Vector((x, y, z))
        rot = Matrix.Rotation(math.radians(rot_deg), 4, "Z")
        for p in parts:
            for v in p.data.vertices:
                v.co = pivot + (rot @ (v.co - pivot))


def make_bookshelf(name, x0, x1, y0, y1, z0, mats, col, props_col):
    create_box(f"{name}_Back", x0, x0 + 0.03, y0, y1, z0, z0 + 2.35, mats["walnut"], col)
    create_box(f"{name}_SideS", x0, x1, y0, y0 + 0.04, z0, z0 + 2.35, mats["walnut"], col)
    create_box(f"{name}_SideN", x0, x1, y1 - 0.04, y1, z0, z0 + 2.35, mats["walnut"], col)
    book_mats = [mats["folder_blue"], mats["folder_red"], mats["folder_manila"], mats["accent_navy"]]
    for s_idx in range(6):
        sz = z0 + s_idx * 0.44
        create_box(f"{name}_Shelf_{s_idx}", x0 + 0.03, x1, y0 + 0.04, y1 - 0.04, sz, sz + 0.035, mats["oak"], col)
        if s_idx < 4:
            for b in range(7):
                by = y0 + 0.09 + b * 0.19
                bh = 0.25 + ((b * 5 + s_idx * 3) % 4) * 0.025
                create_box(f"{name}_Book_{s_idx}_{b}", x0 + 0.06, x1 - 0.05, by, by + 0.06, sz + 0.035, sz + 0.035 + bh, book_mats[(b + s_idx) % 4], props_col)


def make_filing_cabinets(name, x, y_start, count, z0, axis, dir_sign, mats, col):
    for i in range(count):
        cy = y_start + i * 0.56
        cx0 = x if dir_sign > 0 else x - 0.55
        cx1 = x + 0.55 if dir_sign > 0 else x
        create_box(f"{name}_Cab_{i}", cx0, cx1, cy, cy + 0.50, z0, z0 + 1.38, mats["accent_slate"], col, bevel=0.008)
        for d in range(4):
            dz0 = z0 + 0.08 + d * 0.31
            fx = cx1 + 0.01 if dir_sign > 0 else cx0 - 0.01
            create_box(f"{name}_Handle_{i}_{d}", min(cx0, fx), max(cx1, fx), cy + 0.16, cy + 0.34, dz0 + 0.13, dz0 + 0.16, mats["brushed_steel"], col)


def make_evidence_board(name, x, y, z, axis, dir_sign, mats, col):
    create_box(f"{name}_Frame", x - 0.03, x + 0.03, y - 0.95, y + 0.95, z - 0.55, z + 0.55, mats["walnut"], col)
    px = x + dir_sign * 0.02
    create_box(f"{name}_Cork", min(x, px), max(x, px), y - 0.90, y + 0.90, z - 0.50, z + 0.50, mats["cork"], col)
    # Pinned case cards
    for i, (dy, dz) in enumerate([(-0.55, 0.20), (-0.10, 0.25), (0.45, 0.15), (-0.35, -0.18), (0.25, -0.22)]):
        cx = x + dir_sign * 0.032
        create_box(f"{name}_Card_{i}", min(px, cx), max(px, cx), y + dy - 0.14, y + dy + 0.14, z + dz - 0.11, z + dz + 0.11, mats["paper"], col)
        create_box(f"{name}_Pin_{i}", min(px, cx + dir_sign * 0.008), max(px, cx + dir_sign * 0.008), y + dy - 0.015, y + dy + 0.015, z + dz + 0.07, z + dz + 0.095, mats["folder_red"], col)


def make_hat_stand_with_fedora(name, x, y, z, mats, col):
    create_cylinder(f"{name}_Base", (x, y, z + 0.02), 0.22, 0.04, 16, mats["walnut"], col)
    create_cylinder(f"{name}_Pole", (x, y, z + 0.92), 0.028, 1.80, 12, mats["walnut"], col)
    for ang_deg in [0, 90, 180, 270]:
        rad = math.radians(ang_deg)
        create_box(f"{name}_Hook_{ang_deg}", x + 0.08 * math.cos(rad) - 0.015, x + 0.08 * math.cos(rad) + 0.015, y + 0.08 * math.sin(rad) - 0.015, y + 0.08 * math.sin(rad) + 0.015, z + 1.65, z + 1.72, mats["brass"], col)
    # Protagonist's signature dark-brown Fedora Hat resting on top!
    create_cylinder(f"{name}_FedoraBrim", (x, y, z + 1.82), 0.20, 0.014, 24, mats["fedora_brown"], col)
    create_frustum(f"{name}_FedoraCrown", (x, y, z + 1.88), 0.105, 0.085, 0.12, 20, mats["fedora_brown"], col)
    create_cylinder(f"{name}_FedoraBand", (x, y, z + 1.84), 0.107, 0.025, 20, mats["leather_dark"], col)


def make_potted_plant(name, x, y, z, scale, mats, col):
    create_frustum(f"{name}_Pot", (x, y, z + 0.22 * scale), 0.16 * scale, 0.22 * scale, 0.44 * scale, 16, mats["pot_ceramic"], col)
    create_cylinder(f"{name}_Trunk", (x, y, z + 0.56 * scale), 0.03 * scale, 0.38 * scale, 10, mats["walnut"], col)
    create_uv_sphere(f"{name}_Leaf1", (x, y, z + 0.85 * scale), 0.26 * scale, mats["foliage"], col, segments=14, rings=10)
    create_uv_sphere(f"{name}_Leaf2", (x + 0.12 * scale, y - 0.08 * scale, z + 0.72 * scale), 0.18 * scale, mats["foliage"], col, segments=12, rings=8)


def make_pendant_lamp(name, x, y, z_ceil, z_lamp, mats, col):
    create_cylinder(f"{name}_Cord", (x, y, 0.5 * (z_ceil + z_lamp)), 0.012, z_ceil - z_lamp, 8, mats["dark_steel"], col)
    create_frustum(f"{name}_Shade", (x, y, z_lamp), 0.24, 0.07, 0.16, 20, mats["dark_steel"], col)
    create_uv_sphere(f"{name}_Bulb", (x, y, z_lamp - 0.04), 0.075, mats["led_warm"], col, segments=12, rings=8)


def make_atrium_chandelier(name, x, y, z_ceil, z_drop, mats, col):
    # Modern dual-ring brass & warm LED suspended chandelier in the grand double-height atrium
    create_cylinder(f"{name}_Rod", (x, y, 0.5 * (z_ceil + z_drop)), 0.025, z_ceil - z_drop, 12, mats["dark_steel"], col)
    for r, hz, tag in [(1.15, z_drop + 0.35, "Outer"), (0.68, z_drop, "Inner")]:
        # Octagonal ring frame + glowing LED underside
        n = 16
        for i in range(n):
            a0 = i * (2 * math.pi / n)
            a1 = (i + 1) * (2 * math.pi / n)
            am = 0.5 * (a0 + a1)
            mx, my = x + r * math.cos(am), y + r * math.sin(am)
            seg_len = 2 * r * math.sin(math.pi / n)
            box = create_box(f"{name}_{tag}_{i}", -seg_len / 2, seg_len / 2, -0.04, 0.04, -0.04, 0.04, mats["brass"], col)
            led = create_box(f"{name}_{tag}_LED_{i}", -seg_len / 2, seg_len / 2, -0.025, 0.025, -0.055, -0.04, mats["led_warm"], col)
            for o in (box, led):
                rot = Matrix.Rotation(am + math.pi / 2.0, 4, "Z")
                for v in o.data.vertices:
                    v.co = (rot @ v.co) + Vector((mx, my, hz))


# ==============================================================================
# 6. Lighting & Preview Cameras (Excluded from Game Export)
# ==============================================================================
def setup_lighting_and_cameras(cols):
    cl = cols["cam_light"]
    scene = bpy.context.scene

    world = bpy.data.worlds.new("WCPD_World")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.56, 0.68, 0.84, 1.0)
        bg.inputs["Strength"].default_value = 0.80

    # Afternoon Civic Sunlight
    sun_data = bpy.data.lights.new(name="Sun_Key", type="SUN")
    sun_data.energy = 3.4
    sun_data.color = (1.0, 0.96, 0.88)
    sun_data.angle = math.radians(2.2)
    sun_obj = bpy.data.objects.new(name="Sun_Key", object_data=sun_data)
    sun_obj.rotation_euler = (math.radians(52), math.radians(18), math.radians(-35))
    link_obj(sun_obj, cl)

    # Interior Lights (warm-neutral modern architectural lighting)
    lights = [
        ("Light_Atrium_Main", (0.0, -4.0, 6.2), 600.0, 0.6),
        ("Light_Lobby_Rec", (-6.8, -1.8, 3.6), 320.0, 0.4),
        ("Light_Lobby_Lounge", (7.0, -3.5, 3.6), 320.0, 0.4),
        ("Light_Stairwell", (0.0, 4.5, 6.8), 420.0, 0.5),
        ("Light_Briefing", (-6.8, 4.3, 3.6), 240.0, 0.4),
        ("Light_UF_Corridor_L", (-6.5, 0.0, 8.1), 260.0, 0.4),
        ("Light_UF_Corridor_R", (6.5, 0.0, 8.1), 260.0, 0.4),
        ("Light_Off1_Desk", (-6.5, -4.2, 7.2), 340.0, 0.35),
        ("Light_Off1_Lounge", (-9.0, -5.2, 7.2), 240.0, 0.35),
        ("Light_Off2_Main", (6.5, -4.5, 7.6), 320.0, 0.4),
        ("Light_Off3_Main", (-7.0, 4.5, 7.6), 300.0, 0.4),
        ("Light_Off4_Main", (7.0, 4.5, 7.6), 300.0, 0.4),
    ]
    for lname, loc, power, rad in lights:
        ld = bpy.data.lights.new(name=lname, type="POINT")
        ld.energy = power
        ld.color = (1.0, 0.92, 0.80)
        ld.shadow_soft_size = rad
        lo = bpy.data.objects.new(name=lname, object_data=ld)
        lo.location = loc
        link_obj(lo, cl)

    # Blue accent point lights near entrance precinct globes
    for gx in [-2.25, 2.25]:
        bd = bpy.data.lights.new(name=f"Light_BlueGlobe_{gx:.1f}", type="POINT")
        bd.energy = 35.0
        bd.color = (0.25, 0.58, 1.0)
        bd.shadow_soft_size = 0.18
        bo = bpy.data.objects.new(name=f"Light_BlueGlobe_{gx:.1f}", object_data=bd)
        bo.location = (gx, -7.85, 2.86)
        link_obj(bo, cl)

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
        "exterior": add_cam("Cam_Exterior_3Q", (15.5, -24.5, 6.2), (0.8, -5.5, 3.8), lens=28.0),
        "lobby": add_cam("Cam_Entrance_Lobby", (1.2, -6.5, 2.1), (-1.5, 2.8, 2.6), lens=20.0),
        "uf_corridor": add_cam("Cam_UF_Corridor", (-1.5, 0.0, 6.3), (-7.2, -0.4, 6.0), lens=21.0),
        "protagonist": add_cam("Cam_Protagonist_Office", (-9.9, -6.5, 6.45), (-4.8, -2.5, 5.75), lens=20.0),
        "blinds": add_cam("Cam_Blinds_Detail", (2.6, 0.05, 6.40), (6.8, -1.10, 6.30), lens=26.0),
    }
    scene.camera = cams["exterior"]
    return cams


# ==============================================================================
# 7. Export & Preview Rendering
# ==============================================================================
def export_game_assets(cols):
    bpy.ops.object.select_all(action="DESELECT")
    for key in ["ext", "dw", "int", "gf", "uf", "props"]:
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
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.cycles.transmission_bounces = 4
    scene.cycles.transparent_max_bounces = 6
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1024
    scene.render.resolution_y = 680
    scene.render.image_settings.file_format = "PNG"

    views = [
        ("wcpd_exterior.png", cams["exterior"]),
        ("wcpd_entrance_lobby.png", cams["lobby"]),
        ("wcpd_upper_corridor.png", cams["uf_corridor"]),
        ("wcpd_protagonist_office.png", cams["protagonist"]),
        ("wcpd_blinds_closeup.png", cams["blinds"]),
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
        "dw": get_or_create_collection("02_Doors_Windows_Blinds"),
        "int": get_or_create_collection("03_Structure_Interior"),
        "gf": get_or_create_collection("04_Furniture_GroundFloor"),
        "uf": get_or_create_collection("05_Furniture_UpperFloor"),
        "props": get_or_create_collection("06_Props_Lighting"),
        "cam_light": get_or_create_collection("07_Cameras_Lights"),
    }

    mats = create_palette()
    build_exterior_and_structure(mats, cols)
    build_staircase_and_railings(mats, cols)
    build_ground_floor_interior(mats, cols)
    build_second_floor_and_offices(mats, cols)
    cams = setup_lighting_and_cameras(cols)

    bpy.context.scene.camera = cams["exterior"]
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print(f"Saved BLEND: {BLEND_PATH}")

    export_game_assets(cols)
    render_previews(cams)


if __name__ == "__main__":
    main()
