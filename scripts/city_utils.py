import math
import bpy
import bmesh
from mathutils import Vector, Euler

MAT_CACHE = {}


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MAT_CACHE.clear()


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


def _set_smooth(mesh, smooth=True):
    if smooth:
        for p in mesh.polygons:
            p.use_smooth = True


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


def init_common_materials():
    """Create a rich palette of reusable city, building, interior, nature, and car materials."""
    mats = {
        "asphalt": make_material("Asphalt", (0.11, 0.11, 0.12), roughness=0.85),
        "sidewalk": make_material("Sidewalk", (0.62, 0.62, 0.60), roughness=0.82),
        "curb": make_material("Curb", (0.50, 0.50, 0.49), roughness=0.80),
        "road_white": make_material("RoadLineWhite", (0.92, 0.92, 0.90), roughness=0.6),
        "road_yellow": make_material("RoadLineYellow", (0.90, 0.72, 0.12), roughness=0.6),
        "grass": make_material("Grass", (0.18, 0.42, 0.16), roughness=0.9),
        "forest_floor": make_material("ForestFloor", (0.14, 0.30, 0.12), roughness=0.95),
        "water": make_material("Water", (0.14, 0.45, 0.68), roughness=0.08, alpha=0.75),
        "glass": make_material("Glass", (0.72, 0.85, 0.94), roughness=0.06, metallic=0.05, alpha=0.28),
        "glass_dark": make_material("GlassDark", (0.16, 0.22, 0.28), roughness=0.08, metallic=0.1, alpha=0.45),
        "chrome": make_material("Chrome", (0.86, 0.88, 0.90), roughness=0.15, metallic=0.95),
        "steel": make_material("Steel", (0.45, 0.48, 0.52), roughness=0.35, metallic=0.8),
        "dark_metal": make_material("DarkMetal", (0.14, 0.15, 0.17), roughness=0.4, metallic=0.75),
        "tire": make_material("TireRubber", (0.06, 0.06, 0.065), roughness=0.88),
        "wood_light": make_material("WoodLight", (0.68, 0.50, 0.30), roughness=0.62),
        "wood_dark": make_material("WoodDark", (0.32, 0.20, 0.11), roughness=0.58),
        "wood_floor": make_material("WoodFloor", (0.52, 0.36, 0.21), roughness=0.52),
        "tile_white": make_material("TileWhite", (0.88, 0.88, 0.86), roughness=0.35),
        "tile_marble": make_material("TileMarble", (0.82, 0.80, 0.76), roughness=0.25),
        "concrete": make_material("Concrete", (0.72, 0.71, 0.68), roughness=0.78),
        "stone_cream": make_material("StoneCream", (0.85, 0.82, 0.74), roughness=0.72),
        "rock": make_material("Rock", (0.42, 0.41, 0.39), roughness=0.88),
        "brick_red": make_material("BrickRed", (0.54, 0.22, 0.16), roughness=0.82),
        "brick_warm": make_material("BrickWarm", (0.64, 0.36, 0.24), roughness=0.80),
        "plaster_white": make_material("PlasterWhite", (0.92, 0.91, 0.88), roughness=0.72),
        "plaster_cream": make_material("PlasterCream", (0.89, 0.84, 0.72), roughness=0.72),
        "plaster_sage": make_material("PlasterSage", (0.44, 0.62, 0.54), roughness=0.68),
        "plaster_ochre": make_material("PlasterOchre", (0.82, 0.64, 0.34), roughness=0.72),
        "plaster_terracotta": make_material("PlasterTerracotta", (0.74, 0.43, 0.34), roughness=0.74),
        "roof_slate": make_material("RoofSlate", (0.22, 0.25, 0.29), roughness=0.68),
        "roof_terra": make_material("RoofTerracotta", (0.60, 0.26, 0.18), roughness=0.74),
        "gold": make_material("Gold", (0.86, 0.68, 0.22), roughness=0.25, metallic=0.85),
        "red": make_material("SignRed", (0.82, 0.14, 0.14), roughness=0.45),
        "blue": make_material("SignBlue", (0.14, 0.32, 0.68), roughness=0.45),
        "teal": make_material("HospitalTeal", (0.18, 0.58, 0.58), roughness=0.45),
        "fabric_navy": make_material("FabricNavy", (0.15, 0.22, 0.36), roughness=0.85),
        "fabric_grey": make_material("FabricGrey", (0.42, 0.44, 0.46), roughness=0.85),
        "fabric_beige": make_material("FabricBeige", (0.74, 0.68, 0.58), roughness=0.85),
        "fabric_green": make_material("FabricGreen", (0.24, 0.46, 0.32), roughness=0.85),
        "leather_black": make_material("LeatherBlack", (0.10, 0.10, 0.11), roughness=0.45),
        "leather_tan": make_material("LeatherTan", (0.48, 0.30, 0.18), roughness=0.48),
        "lamp_glow": make_material("LampGlow", (1.0, 0.95, 0.80), roughness=0.2, emission=(1.0, 0.92, 0.72), emission_strength=4.0),
        "headlight": make_material("Headlight", (0.98, 0.98, 0.92), roughness=0.1, emission=(1.0, 0.98, 0.88), emission_strength=3.5),
        "taillight": make_material("Taillight", (0.85, 0.08, 0.08), roughness=0.2, emission=(0.9, 0.1, 0.1), emission_strength=2.2),
        "siren_blue": make_material("SirenBlue", (0.12, 0.35, 1.0), roughness=0.15, emission=(0.15, 0.4, 1.0), emission_strength=4.0),
        "siren_red": make_material("SirenRed", (1.0, 0.12, 0.12), roughness=0.15, emission=(1.0, 0.15, 0.15), emission_strength=4.0),
        "screen_glow": make_material("ScreenGlow", (0.20, 0.55, 0.82), roughness=0.2, emission=(0.25, 0.60, 0.90), emission_strength=1.5),
        "foliage_1": make_material("Foliage1", (0.15, 0.40, 0.14), roughness=0.85),
        "foliage_2": make_material("Foliage2", (0.21, 0.47, 0.17), roughness=0.85),
        "pine_green": make_material("PineGreen", (0.10, 0.27, 0.11), roughness=0.88),
        "bark": make_material("Bark", (0.28, 0.19, 0.12), roughness=0.9),
    }
    return mats


def create_box(name, size, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, col=None, bevel=0.0):
    """Create a box mesh (with optional smooth bevel for detailed non-polygonal look)."""
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    if bevel > 0.001:
        bmesh.ops.bevel(
            bm,
            geom=list(bm.edges),
            offset=min(bevel, min(size) * 0.35),
            segments=2,
            profile=0.5,
            affect="EDGES",
        )
    bm.to_mesh(mesh)
    bm.free()
    if bevel > 0.001:
        _set_smooth(mesh, True)

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def create_cylinder(name, radius, depth, segments=32, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, col=None, radius2=None, smooth=True):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    r2 = radius if radius2 is None else radius2
    bmesh.ops.create_cone(
        bm,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=radius,
        radius2=r2,
        depth=depth,
    )
    bm.to_mesh(mesh)
    bm.free()
    _set_smooth(mesh, smooth)

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def create_sphere(name, radius, segments=28, ring_count=18, loc=(0, 0, 0), scale=(1, 1, 1), mat=None, col=None, smooth=True):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=ring_count, radius=radius)
    if scale != (1, 1, 1):
        bmesh.ops.scale(bm, vec=scale, verts=bm.verts)
    bm.to_mesh(mesh)
    bm.free()
    _set_smooth(mesh, smooth)

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def create_torus(name, major_r, minor_r, major_seg=28, minor_seg=12, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, col=None):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    rings = []
    for i in range(major_seg):
        theta = 2.0 * math.pi * i / major_seg
        ct, st = math.cos(theta), math.sin(theta)
        ring = []
        for j in range(minor_seg):
            phi = 2.0 * math.pi * j / minor_seg
            r = major_r + minor_r * math.cos(phi)
            x = r * ct
            y = r * st
            z = minor_r * math.sin(phi)
            ring.append(bm.verts.new((x, y, z)))
        rings.append(ring)
    for i in range(major_seg):
        ni = (i + 1) % major_seg
        for j in range(minor_seg):
            nj = (j + 1) % minor_seg
            bm.faces.new((rings[i][j], rings[ni][j], rings[ni][nj], rings[i][nj]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    _set_smooth(mesh, True)

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def create_prism_roof(name, width, depth, height, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, col=None):
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm = bmesh.new()
    hw = width * 0.5
    hd = depth * 0.5
    v1 = bm.verts.new((-hw, -hd, 0))
    v2 = bm.verts.new((hw, -hd, 0))
    v3 = bm.verts.new((hw, hd, 0))
    v4 = bm.verts.new((-hw, hd, 0))
    v5 = bm.verts.new((-hw, 0, height))
    v6 = bm.verts.new((hw, 0, height))

    bm.faces.new((v1, v2, v3, v4))
    bm.faces.new((v1, v2, v6, v5))
    bm.faces.new((v3, v4, v5, v6))
    bm.faces.new((v4, v1, v5))
    bm.faces.new((v2, v3, v6))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def create_text_sign(name, text_str, size=0.4, depth=0.05, loc=(0, 0, 0), rot=(math.pi / 2, 0, 0), mat=None, col=None):
    curve = bpy.data.curves.new(name=name + "_Curve", type="FONT")
    curve.body = text_str
    curve.size = size
    curve.extrude = depth
    curve.align_x = "CENTER"
    curve.align_y = "CENTER"

    obj = bpy.data.objects.new(name, curve)
    obj.location = loc
    obj.rotation_euler = rot
    if mat:
        obj.data.materials.append(mat)
    if col:
        col.objects.link(obj)
    else:
        bpy.context.scene.collection.objects.link(obj)
    return obj


def build_window_wall(
    prefix,
    length,
    height,
    thickness,
    center_xy,
    z_base,
    axis="X",
    num_windows=3,
    win_w=1.4,
    win_h=1.5,
    sill_z=0.9,
    wall_mat=None,
    frame_mat=None,
    glass_mat=None,
    col=None,
    has_door=False,
    door_w=1.6,
    door_h=2.3,
):
    """Build a wall along X or Y with clean window openings and a gap-free, unobstructed doorway."""
    objs = []
    if sill_z > 0.05:
        if has_door:
            side_len = (length - door_w) * 0.5
            if side_len > 0.1:
                for sgn in (-1, 1):
                    off = sgn * (door_w * 0.5 + side_len * 0.5)
                    loc = (center_xy[0] + off, center_xy[1], z_base + sill_z * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + off, z_base + sill_z * 0.5)
                    sz = (side_len, thickness, sill_z) if axis == "X" else (thickness, side_len, sill_z)
                    objs.append(create_box(f"{prefix}_Sill_{sgn}", sz, loc, mat=wall_mat, col=col))
        else:
            sz = (length, thickness, sill_z) if axis == "X" else (thickness, length, sill_z)
            objs.append(create_box(f"{prefix}_Sill", sz, (center_xy[0], center_xy[1], z_base + sill_z * 0.5), mat=wall_mat, col=col))

    top_z = sill_z + win_h
    top_h = height - top_z
    if top_h > 0.05:
        sz = (length, thickness, top_h) if axis == "X" else (thickness, length, top_h)
        objs.append(create_box(f"{prefix}_Header", sz, (center_xy[0], center_xy[1], z_base + top_z + top_h * 0.5), mat=wall_mat, col=col))

    slots = num_windows + (1 if has_door else 0)
    if slots <= 0:
        sz = (length, thickness, win_h) if axis == "X" else (thickness, length, win_h)
        objs.append(create_box(f"{prefix}_Mid", sz, (center_xy[0], center_xy[1], z_base + sill_z + win_h * 0.5), mat=wall_mat, col=col))
        return objs

    slot_w = length / slots
    door_slot = slots // 2 if has_door else -1

    for i in range(slots):
        slot_center = -length * 0.5 + (i + 0.5) * slot_w
        if i == door_slot:
            op_w = min(door_w, slot_w - 0.15)
            pillar_w = (slot_w - op_w) * 0.5
            if pillar_w > 0.02:
                for sgn in (-1, 1):
                    p_off = slot_center + sgn * (op_w * 0.5 + pillar_w * 0.5)
                    loc = (center_xy[0] + p_off, center_xy[1], z_base + sill_z + win_h * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + p_off, z_base + sill_z + win_h * 0.5)
                    sz = (pillar_w, thickness, win_h) if axis == "X" else (thickness, pillar_w, win_h)
                    objs.append(create_box(f"{prefix}_DoorPillar_{i}_{sgn}", sz, loc, mat=wall_mat, col=col))
            # Gap-free wall fill from door_h up to top_z (sill_z + win_h)
            if top_z > door_h + 0.01:
                fill_h = top_z - door_h
                fl_loc = (center_xy[0] + slot_center, center_xy[1], z_base + door_h + fill_h * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + slot_center, z_base + door_h + fill_h * 0.5)
                fl_sz = (op_w, thickness, fill_h) if axis == "X" else (thickness, op_w, fill_h)
                objs.append(create_box(f"{prefix}_DoorWallFill", fl_sz, fl_loc, mat=wall_mat, col=col))
            # Door jambs (left/right) + top lintel (no solid blocking slab!)
            for sgn in (-1, 1):
                j_off = slot_center + sgn * (op_w * 0.5 - 0.04)
                j_loc = (center_xy[0] + j_off, center_xy[1], z_base + door_h * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + j_off, z_base + door_h * 0.5)
                j_sz = (0.08, thickness + 0.04, door_h) if axis == "X" else (thickness + 0.04, 0.08, door_h)
                objs.append(create_box(f"{prefix}_DoorJamb_{sgn}", j_sz, j_loc, mat=frame_mat, col=col))
            f_loc = (center_xy[0] + slot_center, center_xy[1], z_base + door_h - 0.04) if axis == "X" else (center_xy[0], center_xy[1] + slot_center, z_base + door_h - 0.04)
            f_sz = (op_w, thickness + 0.04, 0.08) if axis == "X" else (thickness + 0.04, op_w, 0.08)
            objs.append(create_box(f"{prefix}_DoorFrameTop", f_sz, f_loc, mat=frame_mat, col=col))
        else:
            op_w = min(win_w, slot_w - 0.25)
            pillar_w = (slot_w - op_w) * 0.5
            if pillar_w > 0.02:
                for sgn in (-1, 1):
                    p_off = slot_center + sgn * (op_w * 0.5 + pillar_w * 0.5)
                    loc = (center_xy[0] + p_off, center_xy[1], z_base + sill_z + win_h * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + p_off, z_base + sill_z + win_h * 0.5)
                    sz = (pillar_w, thickness, win_h) if axis == "X" else (thickness, pillar_w, win_h)
                    objs.append(create_box(f"{prefix}_Pillar_{i}_{sgn}", sz, loc, mat=wall_mat, col=col))
            g_loc = (center_xy[0] + slot_center, center_xy[1], z_base + sill_z + win_h * 0.5) if axis == "X" else (center_xy[0], center_xy[1] + slot_center, z_base + sill_z + win_h * 0.5)
            g_sz = (op_w - 0.06, 0.03, win_h - 0.06) if axis == "X" else (0.03, op_w - 0.06, win_h - 0.06)
            objs.append(create_box(f"{prefix}_Glass_{i}", g_sz, g_loc, mat=glass_mat, col=col))
            # Sill ledge & top lintel
            s_loc = (center_xy[0] + slot_center, center_xy[1], z_base + sill_z) if axis == "X" else (center_xy[0], center_xy[1] + slot_center, z_base + sill_z)
            s_sz = (op_w + 0.12, thickness + 0.10, 0.07) if axis == "X" else (thickness + 0.10, op_w + 0.12, 0.07)
            objs.append(create_box(f"{prefix}_WinSill_{i}", s_sz, s_loc, mat=frame_mat, col=col))
            l_loc = (center_xy[0] + slot_center, center_xy[1], z_base + top_z) if axis == "X" else (center_xy[0], center_xy[1] + slot_center, z_base + top_z)
            objs.append(create_box(f"{prefix}_WinLintel_{i}", s_sz, l_loc, mat=frame_mat, col=col))
            m_sz = (0.04, 0.06, win_h) if axis == "X" else (0.06, 0.04, win_h)
            objs.append(create_box(f"{prefix}_Mullion_{i}", m_sz, g_loc, mat=frame_mat, col=col))

    return objs


# ==============================================================================
# Interior Furniture Helpers (Detailed & Beveled)
# ==============================================================================
def add_desk(prefix, loc, rot_z, mats, col, with_pc=True):
    dx, dy, dz = loc
    ca, sa = math.cos(rot_z), math.sin(rot_z)
    create_box(f"{prefix}_Top", (1.4, 0.75, 0.06), (dx, dy, dz + 0.74), (0, 0, rot_z), mats["wood_light"], col, bevel=0.012)
    for lx in (-0.62, 0.62):
        for ly in (-0.30, 0.30):
            wx = dx + lx * ca - ly * sa
            wy = dy + lx * sa + ly * ca
            create_cylinder(f"{prefix}_Leg", 0.028, 0.72, 12, (wx, wy, dz + 0.36), mat=mats["dark_metal"], col=col)
    if with_pc:
        mx = dx - 0.15 * sa
        my = dy + 0.15 * ca
        create_box(f"{prefix}_MonStand", (0.14, 0.12, 0.14), (mx, my, dz + 0.84), (0, 0, rot_z), mats["dark_metal"], col)
        create_box(f"{prefix}_Monitor", (0.52, 0.04, 0.32), (mx, my, dz + 1.02), (0, 0, rot_z), mats["screen_glow"], col, bevel=0.008)
    cx = dx + 0.65 * sa
    cy = dy - 0.65 * ca
    add_chair(f"{prefix}_Chair", (cx, cy, dz), rot_z, mats, col, office=True)


def add_chair(prefix, loc, rot_z, mats, col, office=False):
    cx, cy, cz = loc
    ca, sa = math.cos(rot_z), math.sin(rot_z)
    seat_mat = mats["leather_black"] if office else mats["wood_dark"]
    create_box(f"{prefix}_Seat", (0.48, 0.46, 0.06), (cx, cy, cz + 0.45), (0, 0, rot_z), seat_mat, col, bevel=0.015)
    bx = cx + 0.20 * sa
    by = cy - 0.20 * ca
    create_box(f"{prefix}_Back", (0.46, 0.06, 0.48), (bx, by, cz + 0.72), (0, 0, rot_z), seat_mat, col, bevel=0.015)
    if office:
        create_cylinder(f"{prefix}_Stem", 0.035, 0.42, 14, (cx, cy, cz + 0.21), mat=mats["chrome"], col=col)
        create_cylinder(f"{prefix}_Base", 0.26, 0.04, 16, (cx, cy, cz + 0.02), mat=mats["dark_metal"], col=col)
    else:
        for lx in (-0.19, 0.19):
            for ly in (-0.19, 0.19):
                wx = cx + lx * ca - ly * sa
                wy = cy + lx * sa + ly * ca
                create_cylinder(f"{prefix}_Leg", 0.022, 0.43, 10, (wx, wy, cz + 0.215), mat=mats["dark_metal"], col=col)


def add_sofa(prefix, loc, rot_z, mats, col, mat_fabric=None):
    sx, sy, sz = loc
    ca, sa = math.cos(rot_z), math.sin(rot_z)
    fmat = mat_fabric or mats["fabric_navy"]
    create_box(f"{prefix}_Base", (1.9, 0.85, 0.34), (sx, sy, sz + 0.20), (0, 0, rot_z), fmat, col, bevel=0.04)
    bx = sx + 0.33 * sa
    by = sy - 0.33 * ca
    create_box(f"{prefix}_Back", (1.9, 0.18, 0.50), (bx, by, sz + 0.60), (0, 0, rot_z), fmat, col, bevel=0.04)
    for sgn in (-1, 1):
        ax = sx + sgn * 0.86 * ca
        ay = sy + sgn * 0.86 * sa
        create_box(f"{prefix}_Arm", (0.18, 0.85, 0.35), (ax, ay, sz + 0.45), (0, 0, rot_z), fmat, col, bevel=0.03)


def add_table_and_chairs(prefix, loc, mats, col, round_table=True):
    tx, ty, tz = loc
    if round_table:
        create_cylinder(f"{prefix}_Top", 0.55, 0.05, 28, (tx, ty, tz + 0.74), mat=mats["wood_light"], col=col)
        create_cylinder(f"{prefix}_Leg", 0.05, 0.72, 16, (tx, ty, tz + 0.36), mat=mats["dark_metal"], col=col)
        for ang in (0, math.pi / 2, math.pi, 3 * math.pi / 2):
            cx = tx + math.cos(ang) * 0.78
            cy = ty + math.sin(ang) * 0.78
            add_chair(f"{prefix}_C_{int(math.degrees(ang))}", (cx, cy, tz), ang - math.pi / 2, mats, col)
    else:
        create_box(f"{prefix}_Top", (1.5, 0.9, 0.06), (tx, ty, tz + 0.74), mat=mats["wood_light"], col=col, bevel=0.015)
        for lx in (-0.65, 0.65):
            for ly in (-0.35, 0.35):
                create_cylinder(f"{prefix}_Leg", 0.03, 0.72, 10, (tx + lx, ty + ly, tz + 0.36), mat=mats["dark_metal"], col=col)
        for sgn in (-1, 1):
            add_chair(f"{prefix}_C_{sgn}", (tx, ty + sgn * 0.72, tz), 0 if sgn < 0 else math.pi, mats, col)


def add_bed(prefix, loc, rot_z, mats, col, hospital=False):
    bx, by, bz = loc
    ca, sa = math.cos(rot_z), math.sin(rot_z)
    frame_mat = mats["chrome"] if hospital else mats["wood_dark"]
    sheet_mat = mats["tile_white"] if hospital else mats["fabric_beige"]
    blanket_mat = mats["teal"] if hospital else mats["fabric_navy"]
    create_box(f"{prefix}_Frame", (1.1, 2.0, 0.25), (bx, by, bz + 0.25), (0, 0, rot_z), frame_mat, col, bevel=0.02)
    create_box(f"{prefix}_Mattress", (1.02, 1.92, 0.18), (bx, by, bz + 0.45), (0, 0, rot_z), sheet_mat, col, bevel=0.03)
    fx = bx + 0.35 * sa
    fy = by - 0.35 * ca
    create_box(f"{prefix}_Blanket", (1.04, 1.15, 0.06), (fx, fy, bz + 0.56), (0, 0, rot_z), blanket_mat, col, bevel=0.02)
    px = bx - 0.68 * sa
    py = by + 0.68 * ca
    create_box(f"{prefix}_Pillow", (0.70, 0.36, 0.10), (px, py, bz + 0.58), (0, 0, rot_z), mats["plaster_white"], col, bevel=0.03)


def add_shelf(prefix, loc, rot_z, mats, col, width=1.6, height=2.0, tiers=4):
    sx, sy, sz = loc
    ca, sa = math.cos(rot_z), math.sin(rot_z)
    create_box(f"{prefix}_Back", (width, 0.05, height), (sx - 0.18 * sa, sy + 0.18 * ca, sz + height * 0.5), (0, 0, rot_z), mats["wood_dark"], col)
    for t in range(tiers + 1):
        tz = sz + 0.08 + t * ((height - 0.12) / tiers)
        create_box(f"{prefix}_Board_{t}", (width, 0.38, 0.04), (sx, sy, tz), (0, 0, rot_z), mats["wood_light"], col)
    for sgn in (-1, 1):
        wx = sx + sgn * (width * 0.5 - 0.03) * ca
        wy = sy + sgn * (width * 0.5 - 0.03) * sa
        create_box(f"{prefix}_Side_{sgn}", (0.05, 0.38, height), (wx, wy, sz + height * 0.5), (0, 0, rot_z), mats["wood_dark"], col)


def add_counter(prefix, loc, rot_z, length, mats, col, mat_top=None, mat_body=None):
    cx, cy, cz = loc
    tmat = mat_top or mats["tile_marble"]
    bmat = mat_body or mats["wood_dark"]
    create_box(f"{prefix}_Body", (length, 0.68, 0.92), (cx, cy, cz + 0.46), (0, 0, rot_z), bmat, col, bevel=0.015)
    create_box(f"{prefix}_Top", (length + 0.06, 0.76, 0.06), (cx, cy, cz + 0.95), (0, 0, rot_z), tmat, col, bevel=0.015)


# ==============================================================================
# Detailed Organic Trees, Pine Trees, Bushes & Rocks (Smooth, Non-Polygonal)
# ==============================================================================
def add_tree(prefix, loc, mats, col, scale=1.0):
    """Detailed smooth deciduous tree with tapered trunk and 6 overlapping foliage clusters."""
    tx, ty, tz = loc
    create_cylinder(f"{prefix}_Trunk", 0.28 * scale, 2.6 * scale, 20, (tx, ty, tz + 1.3 * scale), mat=mats["bark"], col=col, radius2=0.14 * scale, smooth=True)
    clusters = [
        (0.0, 0.0, 3.2, 1.45, (1.0, 1.0, 0.85), "foliage_1"),
        (0.85, 0.45, 3.0, 1.10, (1.05, 0.95, 0.88), "foliage_2"),
        (-0.80, 0.50, 3.1, 1.05, (0.95, 1.05, 0.90), "foliage_1"),
        (0.45, -0.80, 2.95, 1.00, (1.0, 1.0, 0.88), "foliage_2"),
        (-0.65, -0.65, 3.35, 0.95, (1.0, 1.0, 0.92), "foliage_1"),
        (0.0, 0.0, 4.15, 1.10, (1.0, 1.0, 0.85), "foliage_2"),
    ]
    for idx, (ox, oy, oz, rad, sc, mkey) in enumerate(clusters):
        create_sphere(
            f"{prefix}_C{idx}",
            rad * scale,
            segments=24,
            ring_count=16,
            loc=(tx + ox * scale, ty + oy * scale, tz + oz * scale),
            scale=sc,
            mat=mats[mkey],
            col=col,
            smooth=True,
        )


def add_pine_tree(prefix, loc, mats, col, scale=1.0):
    """Detailed smooth conifer/pine tree for forests."""
    tx, ty, tz = loc
    create_cylinder(f"{prefix}_Trunk", 0.22 * scale, 3.2 * scale, 18, (tx, ty, tz + 1.6 * scale), mat=mats["bark"], col=col, radius2=0.10 * scale, smooth=True)
    tiers = [
        (2.4, 1.8, 2.1),
        (3.8, 1.45, 1.9),
        (5.1, 1.10, 1.7),
        (6.2, 0.72, 1.4),
    ]
    for idx, (cz, rad, h) in enumerate(tiers):
        create_cylinder(f"{prefix}_Tier{idx}", rad * scale, h * scale, 24, (tx, ty, tz + cz * scale), mat=mats["pine_green"], col=col, radius2=0.04 * scale, smooth=True)


def add_bush(prefix, loc, mats, col, scale=1.0):
    bx, by, bz = loc
    for idx, (ox, oy, rad) in enumerate(((0, 0, 0.55), (0.45, 0.2, 0.42), (-0.4, -0.15, 0.40))):
        create_sphere(f"{prefix}_B{idx}", rad * scale, 20, 14, (bx + ox * scale, by + oy * scale, bz + rad * 0.65 * scale), scale=(1.1, 1.0, 0.78), mat=mats["foliage_2"], col=col, smooth=True)


def add_rock(prefix, loc, mats, col, scale=1.0):
    rx, ry, rz = loc
    create_sphere(f"{prefix}_Rock", 0.65 * scale, 18, 12, (rx, ry, rz + 0.28 * scale), scale=(1.3, 0.95, 0.65), mat=mats["rock"], col=col, smooth=True)
