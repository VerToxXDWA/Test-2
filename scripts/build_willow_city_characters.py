"""Build Willow City character designs in Blender 5.3.

Creates two detailed stylized-realistic 3D characters in separate collections:
1. Kommissar: Blue trench coat, grey fabric trousers, red tie, black shirt,
   brown leather boots, and dark brown fedora hat casting a dramatic shadow
   over his face with Noir lighting.
2. Polizei_Uniform: Standard W.C.P.D. police uniform with light blue police shirt,
   dark blue trousers, duty belt with pistol holster & service pistol, and a
   crisp gold W.C.P.D. shield badge mounted on the trousers.

Saves `willow_city_characters.blend` and renders Cycles preview shots to `renders/`.
"""

import math
import os
import bpy
import bmesh
from mathutils import Vector, Euler


WORKSPACE_DIR = "/Volumes/Samsung T7/Willow City Gemini"
BLEND_PATH = os.path.join(WORKSPACE_DIR, "willow_city_characters.blend")
RENDERS_DIR = os.path.join(WORKSPACE_DIR, "renders")


def clear_scene():
    """Remove all default objects, meshes, materials, lights, and cameras."""
    bpy.ops.wm.read_factory_settings(use_empty=True)


def get_or_create_collection(name, parent=None):
    """Return a Blender collection, creating it if needed."""
    if name in bpy.data.collections:
        return bpy.data.collections[name]
    col = bpy.data.collections.new(name)
    if parent is None:
        bpy.context.scene.collection.children.link(col)
    else:
        parent.children.link(col)
    return col


def link_to_collection(obj, collection):
    """Link object exclusively to the target collection."""
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    collection.objects.link(obj)


def make_pbr_material(
    name,
    base_color,
    roughness=0.5,
    metallic=0.0,
    specular=0.5,
    sheen=0.0,
    coat=0.0,
    bump_scale=0.0,
    bump_strength=0.0,
):
    """Create a procedural PBR Principled BSDF material compatible with Blender 5.3."""
    if name in bpy.data.materials:
        return bpy.data.materials[name]

    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nodes = nt.nodes
    links = nt.links

    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*base_color[:3], 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Specular IOR Level"].default_value = specular
    bsdf.inputs["Sheen Weight"].default_value = sheen
    bsdf.inputs["Sheen Roughness"].default_value = 0.45
    bsdf.inputs["Coat Weight"].default_value = coat
    bsdf.inputs["Coat Roughness"].default_value = 0.25

    if bump_strength > 0.0 and bump_scale > 0.0:
        tex_coord = nodes.new("ShaderNodeTexCoord")
        noise = nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = bump_scale
        noise.inputs["Detail"].default_value = 3.0
        noise.inputs["Roughness"].default_value = 0.65

        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = bump_strength
        bump.inputs["Distance"].default_value = 0.004

        links.new(tex_coord.outputs["Object"], noise.inputs["Vector"])
        links.new(noise.outputs["Fac"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def create_materials():
    """Build all materials used by both characters and the stage."""
    return {
        "skin_shadowed": make_pbr_material(
            "Mat_Skin_Noir", (0.50, 0.36, 0.29), roughness=0.58, specular=0.32
        ),
        "skin_officer": make_pbr_material(
            "Mat_Skin_Officer", (0.64, 0.47, 0.37), roughness=0.54, specular=0.35
        ),
        "hair_dark": make_pbr_material(
            "Mat_Hair_Dark", (0.045, 0.034, 0.028), roughness=0.64, specular=0.35
        ),
        "eye_dark": make_pbr_material(
            "Mat_Eye_Dark", (0.03, 0.03, 0.04), roughness=0.14, coat=0.5
        ),
        # Kommissar materials
        "coat_blue": make_pbr_material(
            "Mat_Kommissar_Coat_Blue",
            (0.015, 0.048, 0.155),
            roughness=0.84,
            specular=0.24,
            sheen=0.35,
            bump_scale=180.0,
            bump_strength=0.08,
        ),
        "trousers_grey": make_pbr_material(
            "Mat_Kommissar_Trousers_Grey",
            (0.20, 0.215, 0.24),
            roughness=0.86,
            specular=0.22,
            sheen=0.25,
            bump_scale=220.0,
            bump_strength=0.07,
        ),
        "shirt_black": make_pbr_material(
            "Mat_Kommissar_Shirt_Black",
            (0.018, 0.018, 0.022),
            roughness=0.76,
            specular=0.24,
            sheen=0.15,
            bump_scale=240.0,
            bump_strength=0.05,
        ),
        "tie_red": make_pbr_material(
            "Mat_Kommissar_Tie_Red",
            (0.52, 0.022, 0.030),
            roughness=0.36,
            specular=0.52,
            sheen=0.45,
            bump_scale=320.0,
            bump_strength=0.03,
        ),
        "boots_brown": make_pbr_material(
            "Mat_Kommissar_Boots_Brown",
            (0.145, 0.058, 0.022),
            roughness=0.35,
            specular=0.55,
            coat=0.18,
            bump_scale=95.0,
            bump_strength=0.09,
        ),
        "sole_dark": make_pbr_material(
            "Mat_Sole_Dark", (0.026, 0.018, 0.014), roughness=0.65, specular=0.3
        ),
        "hat_dark_brown": make_pbr_material(
            "Mat_Kommissar_Hat_DarkBrown",
            (0.032, 0.015, 0.008),
            roughness=0.90,
            specular=0.14,
            sheen=0.35,
            bump_scale=260.0,
            bump_strength=0.10,
        ),
        "hat_band": make_pbr_material(
            "Mat_Kommissar_Hat_Band", (0.012, 0.007, 0.005), roughness=0.45, sheen=0.35
        ),
        "button_horn": make_pbr_material(
            "Mat_Button_Horn", (0.025, 0.025, 0.032), roughness=0.26, specular=0.6
        ),
        "buckle_brass": make_pbr_material(
            "Mat_Buckle_Brass", (0.62, 0.46, 0.16), roughness=0.26, metallic=0.95
        ),
        # Police Uniform materials
        "shirt_light_blue": make_pbr_material(
            "Mat_Polizei_Shirt_LightBlue",
            (0.24, 0.51, 0.80),
            roughness=0.72,
            specular=0.3,
            sheen=0.22,
            bump_scale=230.0,
            bump_strength=0.05,
        ),
        "trousers_dark_blue": make_pbr_material(
            "Mat_Polizei_Trousers_DarkBlue",
            (0.010, 0.020, 0.068),
            roughness=0.84,
            specular=0.22,
            sheen=0.20,
            bump_scale=210.0,
            bump_strength=0.06,
        ),
        "leather_black": make_pbr_material(
            "Mat_Polizei_Leather_Black",
            (0.020, 0.020, 0.024),
            roughness=0.35,
            specular=0.55,
            coat=0.12,
            bump_scale=110.0,
            bump_strength=0.07,
        ),
        "gunmetal": make_pbr_material(
            "Mat_Gunmetal", (0.09, 0.095, 0.105), roughness=0.30, metallic=0.90
        ),
        "silver_metal": make_pbr_material(
            "Mat_Silver_Metal", (0.74, 0.76, 0.80), roughness=0.22, metallic=0.96
        ),
        "gold_badge": make_pbr_material(
            "Mat_Badge_Gold", (0.96, 0.74, 0.22), roughness=0.28, metallic=1.0, coat=0.12
        ),
        "badge_enamel": make_pbr_material(
            "Mat_Badge_Enamel_Dark", (0.012, 0.018, 0.045), roughness=0.18, coat=0.45
        ),
        "stage_floor": make_pbr_material(
            "Mat_Stage_Floor",
            (0.042, 0.048, 0.062),
            roughness=0.52,
            specular=0.45,
            bump_scale=18.0,
            bump_strength=0.06,
        ),
    }


def make_ellipse_ring(cx, cy, z, rx, ry, segments=20, tilt_x=0.0, tilt_y=0.0, squish_y_front=1.0):
    """Generate a closed 3D ring of vertices around (cx, cy, z)."""
    pts = []
    for i in range(segments):
        ang = (2.0 * math.pi * i) / segments
        px = math.cos(ang) * rx
        py = math.sin(ang) * ry
        if py < 0:
            py *= squish_y_front
        pz = py * math.sin(tilt_x) + px * math.sin(tilt_y)
        pts.append((cx + px, cy + py, z + pz))
    return pts


def create_loft_object(
    name,
    rings,
    material,
    collection,
    cap_start=True,
    cap_end=True,
    subsurf_levels=1,
    solidify=0.0,
    parent=None,
):
    """Create a smooth lofted mesh from ordered vertex rings."""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()

    ring_verts = []
    for r in rings:
        ring_verts.append([bm.verts.new(v) for v in r])

    n_rings = len(ring_verts)
    n_seg = len(ring_verts[0])

    for i in range(n_rings - 1):
        r0 = ring_verts[i]
        r1 = ring_verts[i + 1]
        for j in range(n_seg):
            jn = (j + 1) % n_seg
            bm.faces.new((r0[j], r0[jn], r1[jn], r1[j]))

    if cap_start:
        bm.faces.new(list(reversed(ring_verts[0])))
    if cap_end:
        bm.faces.new(ring_verts[-1])

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    link_to_collection(obj, collection)
    obj.data.materials.append(material)

    for poly in obj.data.polygons:
        poly.use_smooth = True

    if solidify > 0.0:
        mod_sol = obj.modifiers.new("Solidify", "SOLIDIFY")
        mod_sol.thickness = solidify
        mod_sol.offset = 0.0
        mod_sol.use_rim = True

    if subsurf_levels > 0:
        mod_sub = obj.modifiers.new("Subsurf", "SUBSURF")
        mod_sub.levels = subsurf_levels
        mod_sub.render_levels = subsurf_levels

    if parent is not None:
        obj.parent = parent

    return obj


def create_open_loft_object(
    name,
    strips,
    material,
    collection,
    subsurf_levels=1,
    solidify=0.008,
    parent=None,
):
    """Create an open-arc lofted cloth sheet from ordered non-closed vertex strips."""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()

    strip_verts = []
    for s in strips:
        strip_verts.append([bm.verts.new(v) for v in s])

    for i in range(len(strip_verts) - 1):
        s0 = strip_verts[i]
        s1 = strip_verts[i + 1]
        for j in range(len(s0) - 1):
            bm.faces.new((s0[j], s0[j + 1], s1[j + 1], s1[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    link_to_collection(obj, collection)
    obj.data.materials.append(material)

    for poly in obj.data.polygons:
        poly.use_smooth = True

    if solidify > 0.0:
        mod_sol = obj.modifiers.new("Solidify", "SOLIDIFY")
        mod_sol.thickness = solidify
        mod_sol.offset = 1.0
        mod_sol.use_rim = True

    if subsurf_levels > 0:
        mod_sub = obj.modifiers.new("Subsurf", "SUBSURF")
        mod_sub.levels = subsurf_levels
        mod_sub.render_levels = subsurf_levels

    if parent is not None:
        obj.parent = parent

    return obj


def add_uv_sphere(name, loc, scale, material, collection, segments=20, rings=14, parent=None):
    """Create a scaled smooth UV sphere."""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=1.0)
    bmesh.ops.scale(bm, vec=scale, verts=bm.verts)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    link_to_collection(obj, collection)
    obj.data.materials.append(material)
    for p in obj.data.polygons:
        p.use_smooth = True
    if parent is not None:
        obj.parent = parent
    return obj


def add_box_beveled(name, loc, size, rot_euler, material, collection, bevel=0.004, parent=None):
    """Create a beveled box mesh."""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=size, verts=bm.verts)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot_euler
    link_to_collection(obj, collection)
    obj.data.materials.append(material)
    for p in obj.data.polygons:
        p.use_smooth = True

    if bevel > 0.0:
        mod = obj.modifiers.new("Bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 2

    if parent is not None:
        obj.parent = parent
    return obj


def add_cylinder(name, loc, radius, depth, rot_euler, material, collection, segs=20, parent=None):
    """Create a smooth cylinder."""
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=segs, radius1=radius, radius2=radius, depth=depth
    )
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    obj.location = loc
    obj.rotation_euler = rot_euler
    link_to_collection(obj, collection)
    obj.data.materials.append(material)
    for p in obj.data.polygons:
        p.use_smooth = True
    if parent is not None:
        obj.parent = parent
    return obj


def build_head_and_neck(prefix, root, skin_mat, hair_mat, eye_mat, collection, with_hair=False):
    """Sculpt a proportional stylized-realistic head with defined jaw, chin, brow, nose, and ears."""
    # Neck (shorter, well-proportioned) + Head loft with sculpted jawline & brow contour
    head_specs = [
        # (cx, cy, z, rx, ry, front_squish, chin_jut)
        (0.00, 0.018, 1.440, 0.060, 0.062, 1.00, 0.000),  # neck base
        (0.00, 0.012, 1.500, 0.055, 0.058, 1.00, 0.000),  # mid neck
        (0.00, 0.005, 1.535, 0.054, 0.062, 1.00, 0.000),  # upper neck under jaw
        (0.00, -0.026, 1.560, 0.064, 0.090, 1.08, -0.018), # crisp chin / jaw overhang
        (0.00, -0.020, 1.600, 0.078, 0.098, 1.02, -0.008), # mouth / jaw angle
        (0.00, -0.012, 1.642, 0.082, 0.104, 1.00, 0.000),  # cheekbones
        (0.00, -0.010, 1.678, 0.084, 0.107, 1.04, -0.007), # brow ridge integrated
        (0.00, -0.004, 1.718, 0.083, 0.106, 1.00, 0.000),  # forehead
        (0.00, 0.006, 1.760, 0.070, 0.092, 1.00, 0.000),   # upper cranium
        (0.00, 0.012, 1.786, 0.036, 0.050, 1.00, 0.000),   # crown
    ]
    rings = []
    segs = 28
    for cx, cy, z, rx, ry, sq, jut in head_specs:
        ring = []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            px = math.cos(ang) * rx
            py = math.sin(ang) * ry
            if py < 0:
                py *= sq
                # Front center chin/brow projection
                center_weight = max(0.0, -math.sin(ang)) ** 2
                py += jut * center_weight
            ring.append((cx + px, cy + py, z))
        rings.append(ring)

    create_loft_object(f"{prefix}_Head", rings, skin_mat, collection, subsurf_levels=2, parent=root)

    # Sculpted nose bridge & tip
    nose_specs = [
        (0.0, -0.104, 1.676, 0.012, 0.011),
        (0.0, -0.120, 1.648, 0.013, 0.015),
        (0.0, -0.128, 1.628, 0.014, 0.016),
        (0.0, -0.112, 1.620, 0.011, 0.010),
    ]
    nose_rings = [make_ellipse_ring(cx, cy, z, rx, ry, 12) for cx, cy, z, rx, ry in nose_specs]
    create_loft_object(f"{prefix}_Nose", nose_rings, skin_mat, collection, subsurf_levels=1, parent=root)

    # Ears & recessed eyes
    for side, sx in [("L", 1.0), ("R", -1.0)]:
        add_uv_sphere(
            f"{prefix}_Ear_{side}",
            (sx * 0.084, 0.002, 1.648),
            (0.014, 0.020, 0.032),
            skin_mat,
            collection,
            segments=12,
            rings=10,
            parent=root,
        )
        add_uv_sphere(
            f"{prefix}_Eye_{side}",
            (sx * 0.032, -0.109, 1.662),
            (0.011, 0.010, 0.008),
            eye_mat,
            collection,
            segments=12,
            rings=10,
            parent=root,
        )

    if with_hair:
        # Neat short police haircut
        hair_specs = [
            (0.00, 0.026, 1.645, 0.086, 0.088),
            (0.00, 0.012, 1.692, 0.089, 0.103),
            (0.00, -0.004, 1.732, 0.088, 0.110),
            (0.00, 0.002, 1.768, 0.075, 0.096),
            (0.00, 0.010, 1.796, 0.042, 0.056),
        ]
        hrings = [make_ellipse_ring(cx, cy, z, rx, ry, 24) for cx, cy, z, rx, ry in hair_specs]
        create_loft_object(f"{prefix}_Hair", hrings, hair_mat, collection, subsurf_levels=2, parent=root)


def build_arm_and_hand(prefix, side, sx, shoulder, elbow, wrist, sleeve_mat, skin_mat, collection, root, cuff_style="coat"):
    """Build a seamless shoulder-to-wrist sleeve and connected wrist + hand."""
    # Start shoulder inside torso deltoid zone so there is zero shoulder seam
    pts = [
        (shoulder + Vector((-sx * 0.045, 0.0, 0.008)), 0.056, 0.068),
        (shoulder, 0.064, 0.072),
        (shoulder.lerp(elbow, 0.42), 0.056, 0.058),
        (elbow, 0.052, 0.054),
        (elbow.lerp(wrist, 0.55), 0.050, 0.052),
        (wrist, 0.048 if cuff_style == "coat" else 0.042, 0.050 if cuff_style == "coat" else 0.043),
    ]
    rings = []
    for idx, (pos, rx, ry) in enumerate(pts):
        if idx < len(pts) - 1:
            tangent = (pts[idx + 1][0] - pos).normalized()
        else:
            tangent = (pos - pts[idx - 1][0]).normalized()
        rot = tangent.to_track_quat("-Z", "Y").to_matrix()
        ring = []
        for k in range(18):
            ang = 2.0 * math.pi * k / 18
            local_v = Vector((math.cos(ang) * rx, math.sin(ang) * ry, 0.0))
            world_v = pos + rot @ local_v
            ring.append((world_v.x, world_v.y, world_v.z))
        rings.append(ring)

    create_loft_object(f"{prefix}_Sleeve_{side}", rings, sleeve_mat, collection, subsurf_levels=1, parent=root)

    # Cuff band
    cuff_dir = (wrist - elbow).normalized()
    cuff_rot = cuff_dir.to_track_quat("-Z", "Y").to_euler()
    if cuff_style == "coat":
        add_cylinder(
            f"{prefix}_CoatCuffStrap_{side}",
            wrist - cuff_dir * 0.025,
            0.052,
            0.028,
            cuff_rot,
            sleeve_mat,
            collection,
            segs=18,
            parent=root,
        )
    else:
        add_cylinder(
            f"{prefix}_ShirtCuff_{side}",
            wrist - cuff_dir * 0.018,
            0.044,
            0.032,
            cuff_rot,
            sleeve_mat,
            collection,
            segs=18,
            parent=root,
        )

    # Seamless wrist bridge extending inside the cuff into the palm
    wrist_pos = wrist + cuff_dir * 0.008
    add_cylinder(
        f"{prefix}_Wrist_{side}",
        wrist_pos,
        0.029,
        0.068,
        cuff_rot,
        skin_mat,
        collection,
        segs=16,
        parent=root,
    )

    # Palm + fingers + thumb overlapping cleanly with wrist
    palm_pos = wrist + cuff_dir * 0.046
    add_box_beveled(
        f"{prefix}_Palm_{side}",
        palm_pos,
        (0.032, 0.068, 0.082),
        cuff_rot,
        skin_mat,
        collection,
        bevel=0.011,
        parent=root,
    )
    fingers_pos = palm_pos + cuff_dir * 0.058 + Vector((-sx * 0.004, 0.004, 0.0))
    add_box_beveled(
        f"{prefix}_Fingers_{side}",
        fingers_pos,
        (0.024, 0.060, 0.062),
        Euler((cuff_rot.x + 0.12, cuff_rot.y - sx * 0.10, cuff_rot.z)),
        skin_mat,
        collection,
        bevel=0.008,
        parent=root,
    )
    thumb_pos = palm_pos + Vector((-sx * 0.011, -0.036, 0.006))
    add_box_beveled(
        f"{prefix}_Thumb_{side}",
        thumb_pos,
        (0.019, 0.020, 0.048),
        Euler((cuff_rot.x - 0.30, cuff_rot.y, cuff_rot.z)),
        skin_mat,
        collection,
        bevel=0.006,
        parent=root,
    )


def build_seamless_trousers(prefix, mat, collection, root, end_z=0.14, leg_spread=0.104):
    """Build a single seamless bifurcated trouser mesh (pelvis + crotch + both legs)."""
    mesh = bpy.data.meshes.new(prefix)
    bm = bmesh.new()

    # 24-vertex waist/hip rings split cleanly at x=0 (index 6=back center, index 18=front center)
    # Using angles starting at 0 (+X), going CCW:
    # 0..6: +X to +Y (back), 6..12: +Y to -X, 12..18: -X to -Y (front), 18..24: -Y to +X
    n_waist = 24
    waist_specs = [
        (0.995, 0.164, 0.114),
        (0.935, 0.172, 0.120),
        (0.875, 0.170, 0.118),
        (0.825, 0.166, 0.112),  # crotch level
    ]
    waist_rings = []
    for z, rx, ry in waist_specs:
        ring = []
        for i in range(n_waist):
            ang = 2.0 * math.pi * i / n_waist
            px = math.cos(ang) * rx
            py = math.sin(ang) * ry
            # Gently pinch center front/back at the crotch ring
            if z < 0.84 and i in (6, 18):
                py *= 0.62
            ring.append(bm.verts.new((px, py, z)))
        waist_rings.append(ring)

    # Connect waist rings
    for r_idx in range(len(waist_rings) - 1):
        r0 = waist_rings[r_idx]
        r1 = waist_rings[r_idx + 1]
        for j in range(n_waist):
            jn = (j + 1) % n_waist
            bm.faces.new((r0[j], r0[jn], r1[jn], r1[j]))

    # Cap top waist
    bm.faces.new(waist_rings[0])

    # Crotch center vertex bridging front (idx 18) and back (idx 6) of the lowest waist ring
    crotch_ring = waist_rings[-1]
    v_crotch = bm.verts.new((0.0, 0.0, 0.805))

    # Build Left (+X) and Right (-X) leg top loops sharing the crotch bridge
    # Left leg top loop from crotch_ring: indices [18, 19, 20, 21, 22, 23, 0, 1, 2, 3, 4, 5, 6] + v_crotch (14 verts)
    left_top_loop = [crotch_ring[i] for i in [18, 19, 20, 21, 22, 23, 0, 1, 2, 3, 4, 5, 6]] + [v_crotch]
    # Right leg top loop: indices [6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18] + v_crotch (14 verts)
    right_top_loop = [crotch_ring[i] for i in [6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18]] + [v_crotch]

    n_leg = 14
    leg_levels = [
        (0.76, 0.088, 0.095),
        (0.64, 0.079, 0.085),
        (0.50, 0.068, 0.073),
        (0.33, 0.066, 0.070),
        (end_z, 0.056, 0.060),
    ]

    for side_tag, sx, top_loop, ang_offset in [
        ("L", 1.0, left_top_loop, -math.pi * 0.5),
        ("R", -1.0, right_top_loop, math.pi * 0.5),
    ]:
        prev_loop = top_loop
        for lvl_idx, (z, rx, ry) in enumerate(leg_levels):
            cx = sx * (leg_spread + 0.008 * (lvl_idx / 4.0))
            cy = 0.003
            new_loop = []
            for k in range(n_leg):
                ang = ang_offset + (2.0 * math.pi * k / n_leg)
                new_loop.append(bm.verts.new((cx + math.cos(ang) * rx, cy + math.sin(ang) * ry, z)))
            for k in range(n_leg):
                kn = (k + 1) % n_leg
                bm.faces.new((prev_loop[k], prev_loop[kn], new_loop[kn], new_loop[k]))
            prev_loop = new_loop
        # Cap ankle bottom
        bm.faces.new(list(reversed(prev_loop)))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(prefix, mesh)
    link_to_collection(obj, collection)
    obj.data.materials.append(mat)
    for p in obj.data.polygons:
        p.use_smooth = True

    mod_sub = obj.modifiers.new("Subsurf", "SUBSURF")
    mod_sub.levels = 2
    mod_sub.render_levels = 2
    obj.parent = root
    return obj


def build_boots(prefix, boot_mat, sole_mat, buckle_mat, collection, root, height=0.31, leg_spread=0.112, with_strap=True):
    """Build tailored leather boots with matched sole footprint, heel, toe box, and strap."""
    for side, sx in [("L", 1.0), ("R", -1.0)]:
        bx = sx * leg_spread
        # Boot shaft
        shaft_specs = [
            (bx, -0.012, 0.058, 0.048, 0.064),
            (bx, 0.002, 0.130, 0.053, 0.060),
            (bx, 0.004, 0.220, 0.059, 0.063),
            (bx, 0.004, height, 0.063, 0.067),
        ]
        srings = [make_ellipse_ring(cx, cy, z, rx, ry, 18) for cx, cy, z, rx, ry in shaft_specs]
        create_loft_object(f"{prefix}_BootShaft_{side}", srings, boot_mat, collection, subsurf_levels=1, parent=root)

        # Boot foot + toe box extending forward toward -Y
        foot_specs = [
            (bx, 0.032, 0.054, 0.046, 0.038),   # heel back
            (bx, -0.020, 0.064, 0.050, 0.040),  # instep
            (bx, -0.085, 0.052, 0.048, 0.033),  # vamp
            (bx, -0.140, 0.044, 0.043, 0.026),  # toe box
            (bx, -0.168, 0.037, 0.029, 0.017),  # toe tip
        ]
        frings = []
        for cx, cy, cz, rx, rz in foot_specs:
            ring = []
            for k in range(16):
                ang = 2.0 * math.pi * k / 16
                px = cx + math.cos(ang) * rx
                pz = cz + math.sin(ang) * rz
                if pz < 0.022:
                    pz = 0.022
                ring.append((px, cy, pz))
            frings.append(ring)
        create_loft_object(f"{prefix}_BootFoot_{side}", frings, boot_mat, collection, subsurf_levels=1, parent=root)

        # Sleek matched sole loft (no protruding corners!)
        sole_specs = [
            (bx, 0.034, 0.014, 0.048, 0.012),
            (bx, -0.020, 0.014, 0.051, 0.011),
            (bx, -0.088, 0.013, 0.050, 0.010),
            (bx, -0.146, 0.013, 0.044, 0.010),
            (bx, -0.172, 0.014, 0.028, 0.008),
        ]
        sole_rings = []
        for cx, cy, cz, rx, rz in sole_specs:
            ring = []
            for k in range(14):
                ang = 2.0 * math.pi * k / 14
                ring.append((cx + math.cos(ang) * rx, cy, max(0.002, cz + math.sin(ang) * rz)))
            sole_rings.append(ring)
        create_loft_object(f"{prefix}_BootSole_{side}", sole_rings, sole_mat, collection, subsurf_levels=1, parent=root)

        # Stacked heel block
        add_box_beveled(
            f"{prefix}_BootHeel_{side}",
            (bx, 0.016, 0.014),
            (0.088, 0.068, 0.026),
            (0.0, 0.0, 0.0),
            sole_mat,
            collection,
            bevel=0.006,
            parent=root,
        )

        if with_strap:
            add_cylinder(
                f"{prefix}_BootStrap_{side}",
                (bx, 0.002, 0.145),
                0.057,
                0.020,
                (0.0, 0.0, 0.0),
                boot_mat,
                collection,
                segs=18,
                parent=root,
            )
            add_box_beveled(
                f"{prefix}_BootBuckle_{side}",
                (bx + sx * 0.056, 0.002, 0.145),
                (0.007, 0.020, 0.022),
                (0.0, 0.0, 0.0),
                buckle_mat,
                collection,
                bevel=0.002,
                parent=root,
            )


def build_fedora_hat(collection, mats, root):
    """Build a dark brown fedora tilted forward over the brow to darken the Kommissar's face."""
    hat_pivot = bpy.data.objects.new("Kommissar_HatPivot", None)
    hat_pivot.location = (0.0, -0.011, 1.720)
    hat_pivot.rotation_euler = Euler((math.radians(15.5), math.radians(-2.5), 0.0))
    link_to_collection(hat_pivot, collection)
    hat_pivot.parent = root

    # Crown with fedora pinch & center crease
    crown_levels = [
        (0.000, 0.094, 0.117, 0.0, 0.0),
        (0.032, 0.090, 0.112, 0.05, 0.0),
        (0.072, 0.081, 0.102, 0.18, 0.0),
        (0.104, 0.070, 0.091, 0.25, -0.012),
        (0.114, 0.050, 0.074, 0.18, -0.022),
    ]
    crown_rings = []
    segs = 32
    for z_h, rx, ry, pinch, center_dip in crown_levels:
        ring = []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            cx = math.cos(ang) * rx
            cy = math.sin(ang) * ry
            if cy < -0.02:
                cx *= 1.0 - pinch * ((-cy / ry) ** 1.3)
            dip = center_dip * math.exp(-(cx / 0.032) ** 2)
            ring.append((cx, cy, z_h + dip))
        crown_rings.append(ring)

    create_loft_object(
        "Kommissar_Fedora_Crown", crown_rings, mats["hat_dark_brown"], collection, subsurf_levels=2, parent=hat_pivot
    )

    # Dark hat ribbon band
    band_rings = [
        make_ellipse_ring(0.0, 0.0, 0.002, 0.0955, 0.1185, 32),
        make_ellipse_ring(0.0, 0.0, 0.028, 0.0925, 0.1145, 32),
    ]
    create_loft_object(
        "Kommissar_Fedora_Band", band_rings, mats["hat_band"], collection, cap_start=False, cap_end=False, subsurf_levels=1, solidify=0.003, parent=hat_pivot
    )

    # Wide snap-brim dipping down in front (-Y) to shadow the eyes and upper face
    brim_rings = []
    radii = [0.98, 1.30, 1.68, 2.02]
    for scale in radii:
        ring = []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            px = math.cos(ang) * 0.094 * scale
            py = math.sin(ang) * 0.117 * scale
            t = max(0.0, (scale - 0.98) / 1.04)
            front_dip = -0.032 * (t ** 1.2) * max(0.0, -math.sin(ang))
            side_curl = 0.015 * (t ** 1.3) * (abs(math.cos(ang)) ** 1.5)
            back_curl = 0.010 * (t ** 1.3) * max(0.0, math.sin(ang))
            pz = 0.002 + front_dip + side_curl + back_curl
            ring.append((px, py, pz))
        brim_rings.append(ring)

    create_loft_object(
        "Kommissar_Fedora_Brim",
        brim_rings,
        mats["hat_dark_brown"],
        collection,
        cap_start=False,
        cap_end=False,
        subsurf_levels=2,
        solidify=0.005,
        parent=hat_pivot,
    )


def build_kommissar(collection, mats, location_x=-0.65):
    """Build Character 1: Kommissar in Willow City."""
    root = bpy.data.objects.new("Kommissar_Root", None)
    root.location = (location_x, 0.0, 0.0)
    link_to_collection(root, collection)

    # 1. Head & shadowed face + dark brown fedora
    build_head_and_neck(
        "Kommissar", root, mats["skin_shadowed"], mats["hair_dark"], mats["eye_dark"], collection, with_hair=False
    )
    build_fedora_hat(collection, mats, root)

    # 2. Black shirt (torso + collar)
    shirt_specs = [
        (0.0, 0.004, 0.98, 0.158, 0.106),
        (0.0, 0.002, 1.15, 0.165, 0.112),
        (0.0, -0.004, 1.32, 0.186, 0.124),
        (0.0, 0.000, 1.42, 0.190, 0.115),
        (0.0, 0.008, 1.46, 0.068, 0.068),
    ]
    srings = [make_ellipse_ring(cx, cy, z, rx, ry, 24) for cx, cy, z, rx, ry in shirt_specs]
    create_loft_object("Kommissar_Shirt_Black", srings, mats["shirt_black"], collection, subsurf_levels=1, parent=root)

    for side, sx in [("L", 1.0), ("R", -1.0)]:
        add_box_beveled(
            f"Kommissar_ShirtCollar_{side}",
            (sx * 0.042, -0.062, 1.448),
            (0.066, 0.022, 0.048),
            (math.radians(-22), math.radians(sx * 18), math.radians(-sx * 24)),
            mats["shirt_black"],
            collection,
            bevel=0.003,
            parent=root,
        )

    # 3. Red tie: one continuous sculpted Windsor knot + flat-front blade resting on black shirt
    tie_rings = [
        make_ellipse_ring(0.0, -0.104, 1.055, 0.004, 0.004, 12),   # sharp tip
        make_ellipse_ring(0.0, -0.112, 1.095, 0.036, 0.006, 12),   # wide lower blade
        make_ellipse_ring(0.0, -0.123, 1.220, 0.032, 0.007, 12),   # mid blade
        make_ellipse_ring(0.0, -0.122, 1.340, 0.024, 0.007, 12),   # upper blade
        make_ellipse_ring(0.0, -0.108, 1.410, 0.015, 0.008, 12),   # neck under knot
        make_ellipse_ring(0.0, -0.095, 1.430, 0.022, 0.013, 12),   # Windsor knot lower
        make_ellipse_ring(0.0, -0.088, 1.456, 0.026, 0.014, 12),   # Windsor knot top
    ]
    create_loft_object("Kommissar_Tie_Red", tie_rings, mats["tie_red"], collection, subsurf_levels=1, parent=root)

    # 4. Seamless grey fabric trousers & tailored brown leather boots
    build_seamless_trousers("Kommissar_Trousers_Grey", mats["trousers_grey"], collection, root, end_z=0.22, leg_spread=0.104)
    build_boots("Kommissar", mats["boots_brown"], mats["sole_dark"], mats["buckle_brass"], collection, root, height=0.31, leg_spread=0.112, with_strap=True)

    # 5. Blue Trench Coat (open-front tailored overcoat with lapels, collar, waist belt, flare skirt)
    coat_levels = [
        (0.42, 0.255, 0.184, 34.0, 0.010),
        (0.62, 0.232, 0.166, 28.0, 0.008),
        (0.82, 0.202, 0.146, 22.0, 0.004),
        (0.98, 0.178, 0.126, 17.0, 0.000),
        (1.14, 0.186, 0.132, 19.0, -0.002),
        (1.30, 0.206, 0.142, 24.0, -0.004),
        (1.41, 0.210, 0.132, 30.0, 0.000),
        (1.46, 0.088, 0.088, 42.0, 0.010),
    ]
    strips = []
    n_arc = 28
    for z, rx, ry, gap_deg, y_off in coat_levels:
        start_ang = math.radians(-90.0 + gap_deg)
        end_ang = math.radians(270.0 - gap_deg)
        strip = []
        for i in range(n_arc + 1):
            t = i / n_arc
            ang = start_ang + (end_ang - start_ang) * t
            px = math.cos(ang) * rx
            py = math.sin(ang) * ry + y_off
            if z < 0.90 and math.sin(ang) > 0.3:
                py += 0.006 * math.sin(ang * 6.0) * (0.90 - z) * 2.0
            strip.append((px, py, z))
        strips.append(strip)

    create_open_loft_object(
        "Kommissar_TrenchCoat_Blue", strips, mats["coat_blue"], collection, subsurf_levels=2, solidify=0.011, parent=root
    )

    for side, sx in [("L", 1.0), ("R", -1.0)]:
        # Epaulet straps tucked smoothly onto shoulders
        add_box_beveled(
            f"Kommissar_CoatEpaulet_{side}",
            (sx * 0.142, 0.000, 1.435),
            (0.110, 0.036, 0.010),
            (0.0, math.radians(sx * 12), 0.0),
            mats["coat_blue"],
            collection,
            bevel=0.003,
            parent=root,
        )
        # Wide notched lapels
        add_box_beveled(
            f"Kommissar_Lapel_{side}",
            (sx * 0.090, -0.128, 1.312),
            (0.068, 0.016, 0.240),
            (math.radians(8), math.radians(-sx * 16), math.radians(sx * 16)),
            mats["coat_blue"],
            collection,
            bevel=0.004,
            parent=root,
        )

    # Turned-up detective storm collar
    collar_strips = []
    for z, rx, ry in [(1.455, 0.086, 0.088), (1.505, 0.093, 0.095), (1.535, 0.100, 0.098)]:
        strip = []
        for i in range(21):
            ang = math.radians(-42.0 + (264.0 * i / 20.0))
            strip.append((math.cos(ang) * rx, math.sin(ang) * ry + 0.008, z))
        collar_strips.append(strip)
    create_open_loft_object(
        "Kommissar_CoatCollar", collar_strips, mats["coat_blue"], collection, subsurf_levels=1, solidify=0.008, parent=root
    )

    # Coat waist belt (proud of coat body + brass buckle on left front flap)
    belt_strips = []
    for z in [0.958, 1.005]:
        strip = []
        for i in range(29):
            ang = math.radians(-70.0 + (320.0 * i / 28.0))
            strip.append((math.cos(ang) * 0.192, math.sin(ang) * 0.138, z))
        belt_strips.append(strip)
    create_open_loft_object(
        "Kommissar_CoatBelt", belt_strips, mats["coat_blue"], collection, subsurf_levels=1, solidify=0.009, parent=root
    )
    add_box_beveled(
        "Kommissar_CoatBeltBuckle",
        (0.068, -0.132, 0.982),
        (0.032, 0.012, 0.048),
        (0.0, 0.0, math.radians(-26)),
        mats["buckle_brass"],
        collection,
        bevel=0.002,
        parent=root,
    )

    # Double-breasted horn buttons
    for side_x in [-0.078, 0.078]:
        for bz in [1.18, 1.07, 0.90]:
            add_cylinder(
                f"Kommissar_Button_{side_x:.2f}_{bz:.2f}",
                (side_x, -0.133, bz),
                0.011,
                0.007,
                (math.radians(90), 0.0, 0.0),
                mats["button_horn"],
                collection,
                segs=14,
                parent=root,
            )

    # Coat sleeves + hands
    build_arm_and_hand(
        "Kommissar", "L", 1.0,
        Vector((0.200, 0.002, 1.39)),
        Vector((0.258, 0.014, 1.12)),
        Vector((0.278, -0.040, 0.87)),
        mats["coat_blue"], mats["skin_shadowed"], collection, root, cuff_style="coat",
    )
    build_arm_and_hand(
        "Kommissar", "R", -1.0,
        Vector((-0.200, 0.002, 1.39)),
        Vector((-0.258, 0.014, 1.12)),
        Vector((-0.278, -0.040, 0.87)),
        mats["coat_blue"], mats["skin_shadowed"], collection, root, cuff_style="coat",
    )
    return root


def build_pistol_holster(collection, mats, root):
    """Build a snug black duty holster with visible service pistol on the officer's right hip (-X)."""
    holster_pivot = bpy.data.objects.new("Polizei_HolsterPivot", None)
    holster_pivot.location = (-0.172, -0.008, 0.890)
    holster_pivot.rotation_euler = Euler((math.radians(8.0), math.radians(-4.0), math.radians(10.0)))
    link_to_collection(holster_pivot, collection)
    holster_pivot.parent = root

    # Belt drop attachment
    add_box_beveled(
        "Polizei_Holster_BeltLoop",
        (0.008, 0.0, 0.085),
        (0.016, 0.050, 0.072),
        (0.0, 0.0, 0.0),
        mats["leather_black"],
        collection,
        bevel=0.003,
        parent=holster_pivot,
    )

    # Molded holster body
    holster_rings = [
        make_ellipse_ring(-0.012, -0.015, -0.095, 0.018, 0.032, 14),
        make_ellipse_ring(-0.013, -0.008, -0.020, 0.024, 0.048, 14),
        make_ellipse_ring(-0.013, 0.000, 0.055, 0.026, 0.056, 14),
    ]
    create_loft_object(
        "Polizei_Holster_Body", holster_rings, mats["leather_black"], collection, subsurf_levels=1, parent=holster_pivot
    )

    # Retention strap + silver snap button
    add_box_beveled(
        "Polizei_Holster_RetentionStrap",
        (-0.015, 0.012, 0.060),
        (0.046, 0.022, 0.016),
        (math.radians(-16), 0.0, 0.0),
        mats["leather_black"],
        collection,
        bevel=0.003,
        parent=holster_pivot,
    )
    add_cylinder(
        "Polizei_Holster_Snap",
        (-0.038, 0.010, 0.058),
        0.006,
        0.005,
        (0.0, math.radians(90), 0.0),
        mats["silver_metal"],
        collection,
        segs=12,
        parent=holster_pivot,
    )

    # Snug thigh strap centered directly around the right thigh (-0.104, 0.003, 0.78)
    add_cylinder(
        "Polizei_Holster_LegStrap",
        (0.065, 0.011, -0.105),
        0.083,
        0.020,
        (math.radians(-8.0), math.radians(4.0), 0.0),
        mats["leather_black"],
        collection,
        segs=24,
        parent=holster_pivot,
    )

    # Service pistol slide & grip extending cleanly out of holster top
    add_box_beveled(
        "Polizei_Pistol_Slide",
        (-0.014, -0.004, 0.066),
        (0.025, 0.100, 0.032),
        (math.radians(-62), 0.0, 0.0),
        mats["gunmetal"],
        collection,
        bevel=0.003,
        parent=holster_pivot,
    )
    add_box_beveled(
        "Polizei_Pistol_Grip",
        (-0.014, 0.046, 0.102),
        (0.027, 0.044, 0.095),
        (math.radians(38), 0.0, 0.0),
        mats["leather_black"],
        collection,
        bevel=0.005,
        parent=holster_pivot,
    )


def build_wcpd_badge(collection, mats, root):
    """Build a small gold shield badge with crisp 'W.C.P.D' text on the officer's dark blue trousers."""
    badge_pivot = bpy.data.objects.new("Polizei_BadgePivot", None)
    badge_pivot.location = (0.090, -0.111, 0.908)
    badge_pivot.rotation_euler = Euler((math.radians(-4.0), math.radians(2.0), math.radians(24.0)))
    link_to_collection(badge_pivot, collection)
    badge_pivot.parent = root

    # Gold Shield silhouette (front face at Y = -0.0040)
    shield_pts = [
        (0.000, 0.028),
        (0.022, 0.024),
        (0.029, 0.013),
        (0.026, -0.013),
        (0.014, -0.029),
        (0.000, -0.037),
        (-0.014, -0.029),
        (-0.026, -0.013),
        (-0.029, 0.013),
        (-0.022, 0.024),
    ]

    mesh = bpy.data.meshes.new("Polizei_WCPD_Badge_Shield")
    bm = bmesh.new()
    front_v = [bm.verts.new((x, -0.0040, z)) for x, z in shield_pts]
    back_v = [bm.verts.new((x, 0.0025, z)) for x, z in shield_pts]
    bm.faces.new(list(reversed(front_v)))
    bm.faces.new(back_v)
    for i in range(len(shield_pts)):
        jn = (i + 1) % len(shield_pts)
        bm.faces.new((front_v[i], front_v[jn], back_v[jn], back_v[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()

    shield_obj = bpy.data.objects.new("Polizei_WCPD_Badge_Shield", mesh)
    link_to_collection(shield_obj, collection)
    shield_obj.data.materials.append(mats["gold_badge"])
    mod_bev = shield_obj.modifiers.new("Bevel", "BEVEL")
    mod_bev.width = 0.0016
    mod_bev.segments = 2
    shield_obj.parent = badge_pivot

    # Dark enamel banner cleanly recessed behind W.C.P.D text (front face at Y = -0.0054)
    add_box_beveled(
        "Polizei_WCPD_Banner",
        (0.0, -0.0046, -0.002),
        (0.052, 0.0012, 0.017),
        (0.0, 0.0, 0.0),
        mats["badge_enamel"],
        collection,
        bevel=0.0002,
        parent=badge_pivot,
    )

    # Raised gold 5-point star above the banner (front face at Y = -0.0066)
    star_mesh = bpy.data.meshes.new("Polizei_WCPD_Star")
    bm = bmesh.new()
    star_front = []
    star_back = []
    for i in range(10):
        ang = math.radians(90.0 + i * 36.0)
        r = 0.0085 if i % 2 == 0 else 0.0038
        sx = math.cos(ang) * r
        sz = math.sin(ang) * r + 0.0155
        star_front.append(bm.verts.new((sx, -0.0064, sz)))
        star_back.append(bm.verts.new((sx, -0.0038, sz)))
    bm.faces.new(list(reversed(star_front)))
    bm.faces.new(star_back)
    for i in range(10):
        jn = (i + 1) % 10
        bm.faces.new((star_front[i], star_front[jn], star_back[jn], star_back[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(star_mesh)
    bm.free()
    star_obj = bpy.data.objects.new("Polizei_WCPD_Star", star_mesh)
    link_to_collection(star_obj, collection)
    star_obj.data.materials.append(mats["gold_badge"])
    star_obj.parent = badge_pivot

    # Raised bright gold 3D text: W.C.P.D standing cleanly in front of the enamel banner
    curve_data = bpy.data.curves.new(name="Polizei_WCPD_TextCurve", type="FONT")
    curve_data.body = "W.C.P.D"
    curve_data.align_x = "CENTER"
    curve_data.align_y = "CENTER"
    curve_data.size = 0.0108
    curve_data.extrude = 0.0010
    curve_data.bevel_depth = 0.00012
    curve_data.space_character = 1.12

    text_obj = bpy.data.objects.new("Polizei_WCPD_Text", curve_data)
    text_obj.location = (0.0, -0.0072, -0.0020)
    text_obj.rotation_euler = Euler((math.radians(90.0), 0.0, 0.0))
    link_to_collection(text_obj, collection)
    text_obj.data.materials.append(mats["gold_badge"])
    text_obj.parent = badge_pivot


def build_polizei_uniform(collection, mats, location_x=0.65):
    """Build Character 2: Standard W.C.P.D. Police Uniform."""
    root = bpy.data.objects.new("Polizei_Root", None)
    root.location = (location_x, 0.0, 0.0)
    link_to_collection(root, collection)

    # 1. Head & neat hair
    build_head_and_neck(
        "Polizei", root, mats["skin_officer"], mats["hair_dark"], mats["eye_dark"], collection, with_hair=True
    )

    # 2. Light blue police shirt
    shirt_specs = [
        (0.0, 0.004, 0.96, 0.158, 0.106),
        (0.0, 0.000, 1.12, 0.164, 0.112),
        (0.0, -0.006, 1.29, 0.186, 0.125),
        (0.0, -0.002, 1.41, 0.190, 0.115),
        (0.0, 0.008, 1.455, 0.068, 0.068),
    ]
    srings = [make_ellipse_ring(cx, cy, z, rx, ry, 24) for cx, cy, z, rx, ry in shirt_specs]
    create_loft_object("Polizei_Shirt_LightBlue", srings, mats["shirt_light_blue"], collection, subsurf_levels=1, parent=root)

    for side, sx in [("L", 1.0), ("R", -1.0)]:
        add_box_beveled(
            f"Polizei_ShirtCollar_{side}",
            (sx * 0.044, -0.064, 1.448),
            (0.068, 0.022, 0.045),
            (math.radians(-26), math.radians(sx * 16), math.radians(-sx * 24)),
            mats["shirt_light_blue"],
            collection,
            bevel=0.003,
            parent=root,
        )
        add_box_beveled(
            f"Polizei_Epaulet_{side}",
            (sx * 0.130, 0.002, 1.423),
            (0.102, 0.036, 0.010),
            (0.0, math.radians(sx * 14), 0.0),
            mats["shirt_light_blue"],
            collection,
            bevel=0.003,
            parent=root,
        )
        add_cylinder(
            f"Polizei_EpauletButton_{side}",
            (sx * 0.088, 0.002, 1.438),
            0.006,
            0.004,
            (0.0, math.radians(sx * 14), 0.0),
            mats["silver_metal"],
            collection,
            segs=12,
            parent=root,
        )
        add_box_beveled(
            f"Polizei_ChestPocket_{side}",
            (sx * 0.086, -0.115, 1.280),
            (0.068, 0.014, 0.082),
            (math.radians(-6), math.radians(-sx * 8), math.radians(-sx * 10)),
            mats["shirt_light_blue"],
            collection,
            bevel=0.003,
            parent=root,
        )
        add_box_beveled(
            f"Polizei_ChestPocketFlap_{side}",
            (sx * 0.086, -0.123, 1.315),
            (0.072, 0.012, 0.024),
            (math.radians(-6), math.radians(-sx * 8), math.radians(-sx * 10)),
            mats["shirt_light_blue"],
            collection,
            bevel=0.003,
            parent=root,
        )
        add_cylinder(
            f"Polizei_PocketButton_{side}",
            (sx * 0.086, -0.130, 1.311),
            0.0055,
            0.004,
            (math.radians(84), 0.0, math.radians(-sx * 10)),
            mats["silver_metal"],
            collection,
            segs=12,
            parent=root,
        )

    add_box_beveled(
        "Polizei_ShirtPlacket",
        (0.0, -0.122, 1.215),
        (0.026, 0.012, 0.41),
        (math.radians(-3), 0.0, 0.0),
        mats["shirt_light_blue"],
        collection,
        bevel=0.002,
        parent=root,
    )
    for bz in [1.38, 1.30, 1.21, 1.12, 1.03]:
        add_cylinder(
            f"Polizei_ShirtButton_{bz:.2f}",
            (0.0, -0.127 if bz > 1.20 else -0.115, bz),
            0.006,
            0.004,
            (math.radians(90), 0.0, 0.0),
            mats["button_horn"],
            collection,
            segs=12,
            parent=root,
        )

    # Shirt sleeves + hands
    build_arm_and_hand(
        "Polizei", "L", 1.0,
        Vector((0.195, 0.000, 1.38)),
        Vector((0.254, 0.014, 1.11)),
        Vector((0.274, -0.040, 0.87)),
        mats["shirt_light_blue"], mats["skin_officer"], collection, root, cuff_style="shirt",
    )
    build_arm_and_hand(
        "Polizei", "R", -1.0,
        Vector((-0.195, 0.000, 1.38)),
        Vector((-0.254, 0.014, 1.11)),
        Vector((-0.274, -0.040, 0.87)),
        mats["shirt_light_blue"], mats["skin_officer"], collection, root, cuff_style="shirt",
    )

    # 3. Seamless dark blue uniform trousers & black police boots
    build_seamless_trousers("Polizei_Trousers_DarkBlue", mats["trousers_dark_blue"], collection, root, end_z=0.14, leg_spread=0.104)
    build_boots("Polizei", mats["leather_black"], mats["sole_dark"], mats["silver_metal"], collection, root, height=0.22, leg_spread=0.112, with_strap=False)

    # 4. Black duty belt + silver buckle
    belt_rings = [
        make_ellipse_ring(0.0, 0.0, 0.955, 0.169, 0.118, 28),
        make_ellipse_ring(0.0, 0.0, 1.005, 0.169, 0.118, 28),
    ]
    create_loft_object(
        "Polizei_DutyBelt", belt_rings, mats["leather_black"], collection, cap_start=False, cap_end=False, subsurf_levels=1, solidify=0.010, parent=root
    )
    add_box_beveled(
        "Polizei_BeltBuckle",
        (0.0, -0.123, 0.980),
        (0.056, 0.014, 0.052),
        (0.0, 0.0, 0.0),
        mats["silver_metal"],
        collection,
        bevel=0.003,
        parent=root,
    )

    # 5. Pistol holster on right hip (-X)
    build_pistol_holster(collection, mats, root)

    # 6. Small gold W.C.P.D. badge on the dark blue trousers
    build_wcpd_badge(collection, mats, root)
    return root


def add_spot_light(name, loc, target, energy, spot_deg, blend, radius, color, collection):
    """Create a targeted spot light for controlled noir shadowing."""
    light_data = bpy.data.lights.new(name=name, type="SPOT")
    light_data.energy = energy
    light_data.spot_size = math.radians(spot_deg)
    light_data.spot_blend = blend
    light_data.shadow_soft_size = radius
    light_data.color = color

    light_obj = bpy.data.objects.new(name=name, object_data=light_data)
    light_obj.location = loc
    direction = (Vector(target) - Vector(loc)).normalized()
    light_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    link_to_collection(light_obj, collection)
    return light_obj


def setup_stage_and_lighting(mats):
    """Create dark moody studio floor, world, and character-specific Noir + Uniform lighting."""
    stage_col = get_or_create_collection("Lighting_And_Stage")

    world = bpy.data.worlds.new("WillowCity_World")
    bpy.context.scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.015, 0.020, 0.032, 1.0)
    bg.inputs["Strength"].default_value = 0.45

    mesh = bpy.data.meshes.new("Studio_Floor")
    bm = bmesh.new()
    bmesh.ops.create_circle(bm, cap_ends=True, radius=10.0, segments=48)
    bm.to_mesh(mesh)
    bm.free()
    floor = bpy.data.objects.new("Studio_Floor", mesh)
    link_to_collection(floor, stage_col)
    floor.data.materials.append(mats["stage_floor"])

    # --- KOMMISSAR NOIR LIGHTING (x = -0.65) ---
    # Steep overhead streetlamp key: hits hat top, shoulders, lapels, red tie, casts deep shadow from brim across eyes/face!
    add_spot_light(
        "Light_Kommissar_NoirTopKey",
        loc=(-0.82, -0.95, 3.25),
        target=(-0.65, -0.02, 1.42),
        energy=420.0,
        spot_deg=32.0,
        blend=0.45,
        radius=0.07,
        color=(1.0, 0.87, 0.70),
        collection=stage_col,
    )
    # Cool Willow-City rim light from behind-left
    add_spot_light(
        "Light_Kommissar_NoirRim",
        loc=(-1.75, 1.75, 2.25),
        target=(-0.65, 0.0, 1.15),
        energy=360.0,
        spot_deg=42.0,
        blend=0.50,
        radius=0.16,
        color=(0.45, 0.68, 1.0),
        collection=stage_col,
    )
    # Low front fill aimed strictly at torso/coat/trousers/boots so face stays darkened under hat brim
    add_spot_light(
        "Light_Kommissar_LowerFill",
        loc=(-0.25, -2.25, 0.55),
        target=(-0.65, 0.0, 0.58),
        energy=155.0,
        spot_deg=42.0,
        blend=0.65,
        radius=0.35,
        color=(0.78, 0.86, 1.0),
        collection=stage_col,
    )

    # --- POLIZEI UNIFORM LIGHTING (x = +0.65) ---
    add_spot_light(
        "Light_Polizei_Key",
        loc=(1.70, -2.10, 2.25),
        target=(0.65, 0.0, 1.10),
        energy=310.0,
        spot_deg=42.0,
        blend=0.55,
        radius=0.35,
        color=(1.0, 0.97, 0.94),
        collection=stage_col,
    )
    add_spot_light(
        "Light_Polizei_Rim",
        loc=(1.65, 1.85, 2.15),
        target=(0.65, 0.0, 1.15),
        energy=270.0,
        spot_deg=44.0,
        blend=0.50,
        radius=0.20,
        color=(0.55, 0.76, 1.0),
        collection=stage_col,
    )
    add_spot_light(
        "Light_Polizei_BadgeFill",
        loc=(0.45, -1.65, 1.00),
        target=(0.72, -0.08, 0.90),
        energy=145.0,
        spot_deg=36.0,
        blend=0.65,
        radius=0.30,
        color=(1.0, 0.96, 0.88),
        collection=stage_col,
    )

    return stage_col


def add_camera(name, loc, target, lens, collection):
    """Create a targeted camera."""
    cam_data = bpy.data.cameras.new(name=name)
    cam_data.lens = lens
    cam_data.clip_start = 0.02
    cam_obj = bpy.data.objects.new(name=name, object_data=cam_data)
    cam_obj.location = loc
    direction = (Vector(target) - Vector(loc)).normalized()
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    link_to_collection(cam_obj, collection)
    return cam_obj


def setup_render_engine(samples=24, res_x=960, res_y=660):
    """Configure fast Cycles CPU rendering with adaptive sampling and denoising."""
    bpy.ops.preferences.addon_enable(module="cycles")
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.035
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transmission_bounces = 2
    scene.cycles.volume_bounces = 0
    scene.cycles.transparent_max_bounces = 2
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.view_settings.view_transform = "AgX" if "AgX" in [i.identifier for i in scene.view_settings.bl_rna.properties["view_transform"].enum_items] else "Filmic"


def main():
    os.makedirs(RENDERS_DIR, exist_ok=True)
    clear_scene()
    mats = create_materials()

    col_kommissar = get_or_create_collection("Kommissar")
    col_polizei = get_or_create_collection("Polizei_Uniform")

    build_kommissar(col_kommissar, mats, location_x=-0.65)
    build_polizei_uniform(col_polizei, mats, location_x=0.65)

    stage_col = setup_stage_and_lighting(mats)

    cam_overview = add_camera("Cam_Overview", (0.0, -3.75, 1.05), (0.0, 0.0, 0.96), 45.0, stage_col)
    cam_kommissar = add_camera("Cam_Kommissar_Noir", (-1.06, -2.05, 1.36), (-0.65, -0.02, 1.22), 52.0, stage_col)
    cam_polizei = add_camera("Cam_Polizei_Uniform", (1.02, -2.25, 1.15), (0.65, -0.02, 1.02), 50.0, stage_col)
    cam_badge = add_camera("Cam_Badge_Holster_Closeup", (0.62, -0.78, 0.93), (0.65, -0.06, 0.90), 56.0, stage_col)

    bpy.context.scene.camera = cam_overview
    setup_render_engine(samples=24, res_x=960, res_y=660)

    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print(f"Saved blend file: {BLEND_PATH}", flush=True)

    shots = [
        (cam_overview, "overview.png", 960, 660, 20),
        (cam_kommissar, "kommissar_noir.png", 680, 840, 24),
        (cam_polizei, "polizei_uniform.png", 680, 840, 20),
        (cam_badge, "badge_holster_closeup.png", 800, 600, 28),
    ]
    scene = bpy.context.scene
    for cam, filename, rx, ry, smp in shots:
        scene.camera = cam
        scene.render.resolution_x = rx
        scene.render.resolution_y = ry
        scene.cycles.samples = smp
        out_path = os.path.join(RENDERS_DIR, filename)
        scene.render.filepath = out_path
        bpy.ops.render.render(write_still=True)
        print(f"Rendered: {out_path}", flush=True)

    scene.camera = cam_overview
    scene.render.resolution_x = 1280
    scene.render.resolution_y = 960
    scene.cycles.samples = 48
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)


if __name__ == "__main__":
    main()
