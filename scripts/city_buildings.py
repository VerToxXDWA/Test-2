import math
import bpy
from city_utils import (
    create_box,
    create_cylinder,
    create_prism_roof,
    create_text_sign,
    build_window_wall,
    add_desk,
    add_chair,
    add_sofa,
    add_table_and_chairs,
    add_bed,
    add_shelf,
    add_counter,
)


def _make_root(name, loc, rot_z, col):
    root = bpy.data.objects.new(name, None)
    root.empty_display_type = "PLAIN_AXES"
    root.empty_display_size = 1.0
    root.location = loc
    root.rotation_euler = (0, 0, rot_z)
    col.objects.link(root)
    return root


def _parent_all(objs, root):
    for o in objs:
        if o and o.parent is None:
            o.parent = root


def _build_shell_floor(
    prefix,
    w,
    d,
    h,
    z_base,
    wall_mat,
    frame_mat,
    glass_mat,
    floor_mat,
    col,
    root,
    win_front=4,
    win_side=3,
    has_front_door=True,
    door_w=1.8,
):
    """Build 4 walls with real windows/doors + floor slab, all parented to root."""
    t = 0.24
    objs = []
    # Floor slab
    objs.append(create_box(f"{prefix}_Floor", (w, d, 0.16), (0, 0, z_base + 0.08), mat=floor_mat, col=col))
    # Front wall (-Y)
    objs.extend(
        build_window_wall(
            f"{prefix}_Front",
            w,
            h,
            t,
            (0, -d * 0.5 + t * 0.5),
            z_base,
            axis="X",
            num_windows=win_front,
            wall_mat=wall_mat,
            frame_mat=frame_mat,
            glass_mat=glass_mat,
            col=col,
            has_door=has_front_door,
            door_w=door_w,
        )
    )
    # Back wall (+Y)
    objs.extend(
        build_window_wall(
            f"{prefix}_Back",
            w,
            h,
            t,
            (0, d * 0.5 - t * 0.5),
            z_base,
            axis="X",
            num_windows=win_front,
            wall_mat=wall_mat,
            frame_mat=frame_mat,
            glass_mat=glass_mat,
            col=col,
            has_door=False,
        )
    )
    # Left wall (-X)
    objs.extend(
        build_window_wall(
            f"{prefix}_Left",
            d - t * 2,
            h,
            t,
            (-w * 0.5 + t * 0.5, 0),
            z_base,
            axis="Y",
            num_windows=win_side,
            wall_mat=wall_mat,
            frame_mat=frame_mat,
            glass_mat=glass_mat,
            col=col,
            has_door=False,
        )
    )
    # Right wall (+X)
    objs.extend(
        build_window_wall(
            f"{prefix}_Right",
            d - t * 2,
            h,
            t,
            (w * 0.5 - t * 0.5, 0),
            z_base,
            axis="Y",
            num_windows=win_side,
            wall_mat=wall_mat,
            frame_mat=frame_mat,
            glass_mat=glass_mat,
            col=col,
            has_door=False,
        )
    )
    _parent_all(objs, root)
    return objs


def _add_stairs(prefix, loc, height, mats, col, root, width=1.6, steps=12):
    sx, sy, sz = loc
    step_h = height / steps
    step_d = 0.28
    for i in range(steps):
        o = create_box(
            f"{prefix}_Step_{i}",
            (width, step_d, step_h),
            (sx, sy + i * step_d, sz + (i + 0.5) * step_h),
            mat=mats["wood_light"],
            col=col,
        )
        o.parent = root


# ==============================================================================
# 1. RATHAUS (City Hall)
# ==============================================================================
def build_rathaus(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D = 22.0, 15.0
    H1, H2 = 4.0, 3.8
    # Stone plinth & grand steps
    _parent_all(
        [
            create_box(f"{name}_Plinth", (W + 1.2, D + 2.4, 0.45), (0, -0.5, 0.225), mat=mats["concrete"], col=col),
            create_box(f"{name}_Step1", (8.0, 1.4, 0.15), (0, -D * 0.5 - 1.2, 0.075), mat=mats["stone_cream"], col=col),
            create_box(f"{name}_Step2", (7.4, 1.0, 0.30), (0, -D * 0.5 - 0.8, 0.15), mat=mats["stone_cream"], col=col),
        ],
        root,
    )

    _build_shell_floor(f"{name}_GF", W, D, H1, 0.45, mats["stone_cream"], mats["dark_metal"], mats["glass"], mats["tile_marble"], col, root, win_front=6, win_side=4, has_front_door=True, door_w=2.4)
    _build_shell_floor(f"{name}_UF", W, D, H2, 0.45 + H1, mats["stone_cream"], mats["dark_metal"], mats["glass"], mats["wood_floor"], col, root, win_front=6, win_side=4, has_front_door=False)

    # Portico: 4 tall smooth columns with bases & capitals + triangular pediment
    portico_y = -D * 0.5 - 1.1
    for cx in (-3.2, -1.3, 1.3, 3.2):
        c = create_cylinder(f"{name}_Col_{cx}", 0.34, H1 + H2 - 0.5, 32, (cx, portico_y, 0.45 + (H1 + H2) * 0.5), mat=mats["plaster_white"], col=col, radius2=0.29, smooth=True)
        c.parent = root
        cb = create_box(f"{name}_ColBase_{cx}", (0.86, 0.86, 0.25), (cx, portico_y, 0.45 + 0.125), mat=mats["stone_cream"], col=col, bevel=0.02)
        cb.parent = root
        cc = create_box(f"{name}_ColCap_{cx}", (0.84, 0.84, 0.25), (cx, portico_y, 0.45 + H1 + H2 - 0.125), mat=mats["stone_cream"], col=col, bevel=0.02)
        cc.parent = root
    _parent_all(
        [
            create_box(f"{name}_PorticoRoof", (8.4, 2.6, 0.35), (0, portico_y + 0.6, 0.45 + H1 + H2 + 0.17), mat=mats["stone_cream"], col=col),
            create_prism_roof(f"{name}_Pediment", 2.6, 8.2, 1.8, (0, portico_y + 0.6, 0.45 + H1 + H2 + 0.35), rot=(0, 0, math.pi / 2), mat=mats["stone_cream"], col=col),
            create_box(f"{name}_MainRoof", (W + 0.6, D + 0.6, 0.45), (0, 0, 0.45 + H1 + H2 + 0.22), mat=mats["roof_slate"], col=col),
            # Clock tower cupola
            create_box(f"{name}_TowerBase", (4.4, 4.4, 3.4), (0, -1.0, 0.45 + H1 + H2 + 2.1), mat=mats["plaster_white"], col=col),
            create_cylinder(f"{name}_ClockFace", 0.9, 0.12, 24, (0, -3.22, 0.45 + H1 + H2 + 2.3), rot=(math.pi / 2, 0, 0), mat=mats["gold"], col=col),
            create_prism_roof(f"{name}_TowerRoof", 4.6, 4.6, 2.2, (0, -1.0, 0.45 + H1 + H2 + 3.8), mat=mats["roof_slate"], col=col),
            create_text_sign(f"{name}_Sign", "RATHAUS WILLOW", size=0.52, depth=0.05, loc=(0, portico_y - 0.72, 0.45 + H1 + H2 + 0.18), mat=mats["gold"], col=col),
        ],
        root,
    )

    # Interior: Ground Floor Lobby & Reception
    z1 = 0.45 + 0.16
    int_objs = []
    add_counter(f"{name}_Reception", (0, -2.2, z1), 0, 4.6, mats, col)
    add_sofa(f"{name}_WaitL", (-6.8, -3.8, z1), math.pi / 2, mats, col, mats["leather_tan"])
    add_sofa(f"{name}_WaitR", (6.8, -3.8, z1), -math.pi / 2, mats, col, mats["leather_tan"])
    _add_stairs(f"{name}_Stairs", (0, 2.2, z1), H1, mats, col, root, width=2.4, steps=14)
    # Side offices on GF
    add_desk(f"{name}_Clerk1", (-6.8, 3.2, z1), 0, mats, col)
    add_desk(f"{name}_Clerk2", (6.8, 3.2, z1), 0, mats, col)

    # Interior: Upper Floor Council Chamber & Mayor's Office
    z2 = 0.45 + H1 + 0.16
    # Long council table
    int_objs.append(create_box(f"{name}_CouncilTable", (6.4, 2.2, 0.08), (-3.5, 2.0, z2 + 0.75), mat=mats["wood_dark"], col=col))
    int_objs.append(create_box(f"{name}_CouncilBase", (5.6, 1.4, 0.72), (-3.5, 2.0, z2 + 0.36), mat=mats["wood_dark"], col=col))
    for i, cx in enumerate((-5.8, -4.2, -2.6, -1.0)):
        add_chair(f"{name}_CouncilCN_{i}", (cx, 3.4, z2), math.pi, mats, col, office=True)
        add_chair(f"{name}_CouncilCS_{i}", (cx, 0.6, z2), 0, mats, col, office=True)
    # Mayor's office on right
    add_desk(f"{name}_MayorDesk", (6.5, 2.5, z2), 0, mats, col)
    add_shelf(f"{name}_MayorShelf", (9.2, 3.5, z2), -math.pi / 2, mats, col, width=2.2, height=2.2)
    add_sofa(f"{name}_MayorSofa", (6.5, -2.5, z2), 0, mats, col, mats["leather_tan"])

    # Parent any unparented interior items in col created near origin
    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 2. KRANKENHAUS (Willow City Hospital)
# ==============================================================================
def build_krankenhaus(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D = 24.0, 15.0
    H = 3.5
    for fl in range(3):
        _build_shell_floor(
            f"{name}_F{fl}",
            W,
            D,
            H,
            fl * H,
            mats["plaster_white"],
            mats["teal"],
            mats["glass"],
            mats["tile_white"],
            col,
            root,
            win_front=6,
            win_side=4,
            has_front_door=(fl == 0),
            door_w=2.6,
        )

    # Teal accent bands, Ambulance Canopy, Red Cross & Helipad
    top_z = 3 * H
    _parent_all(
        [
            create_box(f"{name}_Band1", (W + 0.16, D + 0.16, 0.25), (0, 0, H), mat=mats["teal"], col=col),
            create_box(f"{name}_Band2", (W + 0.16, D + 0.16, 0.25), (0, 0, 2 * H), mat=mats["teal"], col=col),
            create_box(f"{name}_Roof", (W + 0.4, D + 0.4, 0.35), (0, 0, top_z + 0.17), mat=mats["concrete"], col=col),
            # Ambulance Entrance Canopy
            create_box(f"{name}_Canopy", (7.5, 3.6, 0.25), (0, -D * 0.5 - 1.7, 3.2), mat=mats["plaster_white"], col=col),
            create_cylinder(f"{name}_CanopyP1", 0.18, 3.2, 12, (-3.4, -D * 0.5 - 3.2, 1.6), mat=mats["teal"], col=col),
            create_cylinder(f"{name}_CanopyP2", 0.18, 3.2, 12, (3.4, -D * 0.5 - 3.2, 1.6), mat=mats["teal"], col=col),
            # Red Cross emblem on facade
            create_box(f"{name}_CrossV", (0.55, 0.12, 1.8), (0, -D * 0.5 - 0.08, 2 * H + 1.8), mat=mats["red"], col=col),
            create_box(f"{name}_CrossH", (1.8, 0.12, 0.55), (0, -D * 0.5 - 0.08, 2 * H + 1.8), mat=mats["red"], col=col),
            create_text_sign(f"{name}_Sign", "KRANKENHAUS", size=0.58, depth=0.05, loc=(0, -D * 0.5 - 3.55, 3.45), mat=mats["red"], col=col),
            # Rooftop Helipad
            create_cylinder(f"{name}_Helipad", 4.2, 0.08, 24, (-4.5, 0, top_z + 0.39), mat=mats["dark_metal"], col=col),
            create_box(f"{name}_HeliH1", (0.35, 2.4, 0.03), (-5.3, 0, top_z + 0.44), mat=mats["road_yellow"], col=col),
            create_box(f"{name}_HeliH2", (0.35, 2.4, 0.03), (-3.7, 0, top_z + 0.44), mat=mats["road_yellow"], col=col),
            create_box(f"{name}_HeliH3", (1.6, 0.35, 0.03), (-4.5, 0, top_z + 0.44), mat=mats["road_yellow"], col=col),
            # HVAC units on roof
            create_box(f"{name}_HVAC1", (2.4, 1.8, 1.0), (6.0, 2.0, top_z + 0.85), mat=mats["steel"], col=col),
            create_box(f"{name}_HVAC2", (2.4, 1.8, 1.0), (6.0, -2.0, top_z + 0.85), mat=mats["steel"], col=col),
        ],
        root,
    )

    # Interior GF: Triage Reception, Waiting Room, Exam Beds
    z0 = 0.16
    add_counter(f"{name}_Triage", (-4.5, -2.8, z0), 0, 3.8, mats, col, mat_top=mats["tile_white"], mat_body=mats["teal"])
    for i in range(4):
        add_chair(f"{name}_WaitC_{i}", (3.0 + i * 1.1, -3.6, z0), 0, mats, col)
    # Exam / Emergency beds on GF
    for i, bx in enumerate((-8.0, -3.0, 3.0, 8.0)):
        add_bed(f"{name}_GFBed_{i}", (bx, 3.8, z0), 0, mats, col, hospital=True)
        create_box(f"{name}_MedMonitor_{i}", (0.4, 0.2, 0.35), (bx + 0.8, 4.4, z0 + 1.1), mat=mats["screen_glow"], col=col)
    # Pharmacy shelf
    add_shelf(f"{name}_PharmShelf", (-10.5, 0, z0), math.pi / 2, mats, col, width=2.4, height=2.1)

    # Interior F1 & F2: Patient Wards
    for fl in (1, 2):
        zf = fl * H + 0.16
        for i, bx in enumerate((-8.5, -4.5, 4.5, 8.5)):
            add_bed(f"{name}_F{fl}Bed_{i}", (bx, 3.5, zf), 0, mats, col, hospital=True)
            add_bed(f"{name}_F{fl}BedB_{i}", (bx, -3.5, zf), math.pi, mats, col, hospital=True)
        add_desk(f"{name}_F{fl}Nurse", (0, 0, zf), 0, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 3. POLIZEIWACHE (W.C.P.D.)
# ==============================================================================
def build_polizeiwache(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D = 18.0, 14.0
    H1, H2 = 3.6, 3.4
    _build_shell_floor(f"{name}_GF", W, D, H1, 0.25, mats["concrete"], mats["dark_metal"], mats["glass"], mats["tile_white"], col, root, win_front=4, win_side=3, has_front_door=True, door_w=2.0)
    _build_shell_floor(f"{name}_UF", W, D, H2, 0.25 + H1, mats["concrete"], mats["dark_metal"], mats["glass"], mats["wood_floor"], col, root, win_front=4, win_side=3, has_front_door=False)

    top_z = 0.25 + H1 + H2
    _parent_all(
        [
            create_box(f"{name}_Plinth", (W + 0.5, D + 0.8, 0.25), (0, -0.2, 0.125), mat=mats["dark_metal"], col=col),
            create_box(f"{name}_Canopy", (4.8, 1.8, 0.22), (0, -D * 0.5 - 0.8, 3.1), mat=mats["dark_metal"], col=col),
            create_cylinder(f"{name}_GlobeL", 0.22, 0.35, 12, (-2.0, -D * 0.5 - 1.5, 3.35), mat=mats["siren_blue"], col=col),
            create_cylinder(f"{name}_GlobeR", 0.22, 0.35, 12, (2.0, -D * 0.5 - 1.5, 3.35), mat=mats["siren_blue"], col=col),
            create_box(f"{name}_Cornice", (W + 0.6, D + 0.6, 0.35), (0, 0, top_z + 0.17), mat=mats["dark_metal"], col=col),
            create_text_sign(f"{name}_Sign", "W.C.P.D. POLIZEI", size=0.50, depth=0.05, loc=(0, -D * 0.5 - 0.18, H1 + 0.35), mat=mats["gold"], col=col),
        ],
        root,
    )

    # Interior GF: Reception, Briefing Desks, Holding Cell
    z1 = 0.25 + 0.16
    add_counter(f"{name}_Desk", (-2.5, -2.5, z1), 0, 3.6, mats, col)
    add_sofa(f"{name}_Wait", (4.5, -3.5, z1), 0, mats, col, mats["fabric_navy"])
    # Holding cell in back-left corner
    for bx in (-7.2, -6.5, -5.8, -5.1):
        create_cylinder(f"{name}_Bar_{bx}", 0.035, 2.8, 8, (bx, 2.5, z1 + 1.4), mat=mats["steel"], col=col)
    create_box(f"{name}_CellBench", (2.4, 0.55, 0.45), (-6.2, 5.2, z1 + 0.225), mat=mats["steel"], col=col)
    # Detective desks on right
    add_desk(f"{name}_Det1", (4.5, 2.8, z1), 0, mats, col)
    add_desk(f"{name}_Det2", (4.5, 0.2, z1), 0, mats, col)
    _add_stairs(f"{name}_Stairs", (-7.2, -1.0, z1), H1, mats, col, root, width=1.4, steps=12)

    # Waffenlager / Arsenal in back-right (Gitter-Abtrennung, Gun Cabinet, Westen-Schrank, Sitzbank, Wand-PC, W.C.P.D. Logo)
    # Gitter-Trennwand bei X = 5.2 (trennt Waffen-Haelfte [5.2..8.6] von Kleidungs-Haelfte [1.5..5.2])
    create_box(f"{name}_ArmGridBase", (0.08, 1.8, 0.90), (5.2, 5.8, z1 + 0.45), mat=mats["dark_metal"], col=col)
    for gy in (5.0, 5.2, 5.4, 5.6, 5.8, 6.0, 6.2, 6.4, 6.6):
        create_cylinder(f"{name}_ArmBar_{gy}", 0.02, 2.6, 8, (5.2, gy, z1 + 1.9), mat=mats["dark_metal"], col=col)
    # Gun Cabinet (Waffenschrank) an der Ostwand
    create_box(f"{name}_GunCab", (0.45, 2.0, 2.2), (8.4, 5.6, z1 + 1.1), mat=mats["dark_metal"], col=col)
    for ry in (5.0, 5.4, 5.8, 6.2):
        create_box(f"{name}_Rifle_{ry}", (0.08, 0.08, 0.95), (8.3, ry, z1 + 1.2), mat=mats["steel"], col=col)
    # Schusssichere-Westen-Schrank + 3 Westen + Sitzbank + Wand-PC + W.C.P.D. Logo
    create_box(f"{name}_VestCab", (2.0, 0.48, 2.2), (3.2, 6.5, z1 + 1.1), mat=mats["dark_metal"], col=col)
    for vx in (2.6, 3.2, 3.8):
        create_box(f"{name}_Vest_{vx}", (0.38, 0.18, 0.52), (vx, 6.45, z1 + 1.3), mat=mats["fabric_navy"], col=col)
    create_box(f"{name}_ArmBench", (1.8, 0.46, 0.46), (3.2, 4.8, z1 + 0.23), mat=mats["wood_light"], col=col)
    create_box(f"{name}_WallPC", (0.60, 0.06, 0.36), (4.6, 6.55, z1 + 1.45), mat=mats["screen_glow"], col=col)
    create_text_sign(f"{name}_ArmLogo", "W.C.P.D. WAFFENLAGER", size=0.22, depth=0.03, loc=(3.2, 6.52, z1 + 2.55), mat=mats["gold"], col=col)

    # Interior UF: Chief's Office & Briefing Room
    z2 = 0.25 + H1 + 0.16
    add_desk(f"{name}_ChiefDesk", (-5.0, 2.5, z2), 0, mats, col)
    add_shelf(f"{name}_Files", (-7.5, 3.0, z2), math.pi / 2, mats, col)
    add_table_and_chairs(f"{name}_BriefTable", (4.0, 1.5, z2), mats, col, round_table=False)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 4. FEUERWACHE (Fire Station)
# ==============================================================================
def build_feuerwache(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D = 18.0, 14.0
    H1, H2 = 4.2, 3.2
    # Ground floor has 2 wide garage bays on front
    _parent_all(
        [
            create_box(f"{name}_Floor0", (W, D, 0.16), (0, 0, 0.08), mat=mats["concrete"], col=col),
            # Back, Left, Right walls
            create_box(f"{name}_BackW", (W, 0.25, H1), (0, D * 0.5 - 0.125, H1 * 0.5), mat=mats["brick_red"], col=col),
            create_box(f"{name}_LeftW", (0.25, D, H1), (-W * 0.5 + 0.125, 0, H1 * 0.5), mat=mats["brick_red"], col=col),
            create_box(f"{name}_RightW", (0.25, D, H1), (W * 0.5 - 0.125, 0, H1 * 0.5), mat=mats["brick_red"], col=col),
            # Front piers & 2 red garage doors (semi-transparent/ribbed)
            create_box(f"{name}_PierL", (2.0, 0.3, H1), (-W * 0.5 + 1.0, -D * 0.5 + 0.15, H1 * 0.5), mat=mats["brick_red"], col=col),
            create_box(f"{name}_PierM", (1.8, 0.3, H1), (0, -D * 0.5 + 0.15, H1 * 0.5), mat=mats["brick_red"], col=col),
            create_box(f"{name}_PierR", (2.0, 0.3, H1), (W * 0.5 - 1.0, -D * 0.5 + 0.15, H1 * 0.5), mat=mats["brick_red"], col=col),
            create_box(f"{name}_Header", (W, 0.3, 0.8), (0, -D * 0.5 + 0.15, H1 - 0.4), mat=mats["brick_red"], col=col),
            # Garage doors with glass windows
            create_box(f"{name}_BayL", (6.0, 0.08, 3.2), (-4.0, -D * 0.5 + 0.15, 1.6), mat=mats["glass"], col=col),
            create_box(f"{name}_BayR", (6.0, 0.08, 3.2), (4.0, -D * 0.5 + 0.15, 1.6), mat=mats["glass"], col=col),
        ],
        root,
    )
    _build_shell_floor(f"{name}_UF", W, D, H2, H1, mats["brick_red"], mats["plaster_white"], mats["glass"], mats["wood_floor"], col, root, win_front=4, win_side=3, has_front_door=False)

    # Hose drying tower on right rear
    _parent_all(
        [
            create_box(f"{name}_Tower", (3.6, 3.6, 11.5), (W * 0.5 - 1.9, D * 0.5 - 1.9, 5.75), mat=mats["brick_red"], col=col),
            create_box(f"{name}_TowerCap", (3.9, 3.9, 0.3), (W * 0.5 - 1.9, D * 0.5 - 1.9, 11.65), mat=mats["dark_metal"], col=col),
            create_box(f"{name}_Roof", (W + 0.4, D + 0.4, 0.35), (0, 0, H1 + H2 + 0.17), mat=mats["dark_metal"], col=col),
            create_text_sign(f"{name}_Sign", "FEUERWEHR", size=0.58, depth=0.05, loc=(0, -D * 0.5 - 0.18, H1 - 0.35), mat=mats["plaster_white"], col=col),
        ],
        root,
    )

    # Interior GF: Gear lockers & workbench
    z1 = 0.16
    add_shelf(f"{name}_Gear1", (-6.0, 5.5, z1), 0, mats, col, width=2.4, height=2.1)
    add_shelf(f"{name}_Gear2", (0.0, 5.5, z1), 0, mats, col, width=2.4, height=2.1)
    add_desk(f"{name}_Dispatch", (5.5, 4.5, z1), 0, mats, col)

    # Interior UF: Crew lounge, kitchen, bunks
    z2 = H1 + 0.16
    add_table_and_chairs(f"{name}_CrewTable", (-4.5, -2.0, z2), mats, col, round_table=False)
    add_sofa(f"{name}_CrewSofa", (-4.5, 3.0, z2), 0, mats, col, mats["fabric_navy"])
    add_bed(f"{name}_Bunk1", (4.5, 3.0, z2), 0, mats, col)
    add_bed(f"{name}_Bunk2", (6.5, 3.0, z2), 0, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 5. SUPERMARKT (Willow Markt)
# ==============================================================================
def build_supermarkt(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 18.0, 14.0, 4.6
    _build_shell_floor(f"{name}_GF", W, D, H, 0.0, mats["plaster_terracotta"], mats["plaster_sage"], mats["glass"], mats["tile_white"], col, root, win_front=4, win_side=2, has_front_door=True, door_w=2.4)

    _parent_all(
        [
            create_box(f"{name}_Parapet", (W + 0.4, D + 0.4, 0.7), (0, 0, H + 0.35), mat=mats["plaster_terracotta"], col=col),
            create_box(f"{name}_ParapetTop", (8.0, 0.4, 0.8), (0, -D * 0.5, H + 1.0), mat=mats["plaster_sage"], col=col),
            create_box(f"{name}_Awning", (W - 1.0, 2.0, 0.12), (0, -D * 0.5 - 0.9, 3.1), rot=(math.radians(15), 0, 0), mat=mats["plaster_sage"], col=col),
            create_text_sign(f"{name}_Sign", "WILLOW MARKT", size=0.56, depth=0.05, loc=(0, -D * 0.5 - 0.25, H + 0.95), mat=mats["plaster_white"], col=col),
        ],
        root,
    )

    # Interior: Checkout lanes & 4 stocked shopping aisles
    z0 = 0.16
    for cx in (-4.5, 0.0, 4.5):
        add_counter(f"{name}_Checkout_{cx}", (cx, -4.0, z0), math.pi / 2, 2.2, mats, col, mat_top=mats["steel"], mat_body=mats["plaster_sage"])
    for ax in (-6.0, -2.0, 2.0, 6.0):
        add_shelf(f"{name}_Aisle_{ax}", (ax, 1.5, z0), math.pi / 2, mats, col, width=4.8, height=1.9, tiers=4)
        # Colorful product boxes on shelves
        for py in (-0.5, 1.5, 3.5):
            create_box(f"{name}_Prod_{ax}_{py}", (0.3, 0.8, 0.3), (ax, py, z0 + 1.1), mat=mats["red"] if py < 0 else mats["blue"], col=col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 6. SCHULE (Willow Schule)
# ==============================================================================
def build_schule(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 20.0, 13.0, 3.6
    _build_shell_floor(f"{name}_GF", W, D, H, 0.0, mats["brick_warm"], mats["stone_cream"], mats["glass"], mats["wood_floor"], col, root, win_front=6, win_side=3, has_front_door=True, door_w=2.2)
    _build_shell_floor(f"{name}_UF", W, D, H, H, mats["brick_warm"], mats["stone_cream"], mats["glass"], mats["wood_floor"], col, root, win_front=6, win_side=3, has_front_door=False)

    _parent_all(
        [
            create_prism_roof(f"{name}_Roof", W + 0.8, D + 0.8, 2.8, (0, 0, 2 * H), mat=mats["roof_slate"], col=col),
            create_text_sign(f"{name}_Sign", "WILLOW SCHULE", size=0.52, depth=0.05, loc=(0, -D * 0.5 - 0.16, H + 0.15), mat=mats["stone_cream"], col=col),
        ],
        root,
    )

    # Interior: Classrooms with teacher desk, blackboard & student desks
    for fl in (0, 1):
        zf = fl * H + 0.16
        for side, sx in (("L", -5.0), ("R", 5.0)):
            create_box(f"{name}_Board_{fl}_{side}", (3.2, 0.08, 1.4), (sx, 5.8, zf + 1.6), mat=mats["fabric_green"], col=col)
            add_desk(f"{name}_Teacher_{fl}_{side}", (sx, 4.2, zf), 0, mats, col)
            for r in (1.5, -0.5, -2.5):
                for c in (-1.5, 1.5):
                    add_desk(f"{name}_Stud_{fl}_{side}_{r}_{c}", (sx + c, r, zf), math.pi, mats, col, with_pc=False)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 7. CAFÉ & BÄCKEREI (Willow Café)
# ==============================================================================
def build_cafe(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 12.0, 10.5, 3.5
    _build_shell_floor(f"{name}_GF", W, D, H, 0.0, mats["plaster_sage"], mats["wood_dark"], mats["glass"], mats["wood_floor"], col, root, win_front=3, win_side=2, has_front_door=True, door_w=1.6)
    _build_shell_floor(f"{name}_UF", W, D, H, H, mats["plaster_cream"], mats["wood_dark"], mats["glass"], mats["wood_floor"], col, root, win_front=3, win_side=2, has_front_door=False)

    _parent_all(
        [
            create_prism_roof(f"{name}_Roof", W + 0.8, D + 0.8, 2.4, (0, 0, 2 * H), mat=mats["roof_slate"], col=col),
            create_box(f"{name}_Awning", (W - 0.8, 1.8, 0.10), (0, -D * 0.5 - 0.8, 2.9), rot=(math.radians(18), 0, 0), mat=mats["plaster_sage"], col=col),
            create_text_sign(f"{name}_Sign", "WILLOW CAFE", size=0.45, depth=0.05, loc=(0, -D * 0.5 - 0.16, H + 0.15), mat=mats["wood_dark"], col=col),
        ],
        root,
    )

    # Interior & Patio
    z0 = 0.16
    add_counter(f"{name}_BarCounter", (0, 2.6, z0), 0, 4.8, mats, col)
    create_box(f"{name}_Espresso", (0.7, 0.5, 0.55), (-1.2, 2.7, z0 + 1.25), mat=mats["chrome"], col=col)
    add_table_and_chairs(f"{name}_InT1", (-3.2, -1.5, z0), mats, col, round_table=True)
    add_table_and_chairs(f"{name}_InT2", (3.2, -1.5, z0), mats, col, round_table=True)
    # Outdoor sidewalk patio tables
    add_table_and_chairs(f"{name}_Patio1", (-3.2, -D * 0.5 - 2.2, 0.0), mats, col, round_table=True)
    add_table_and_chairs(f"{name}_Patio2", (3.2, -D * 0.5 - 2.2, 0.0), mats, col, round_table=True)
    # Upper lounge
    z1 = H + 0.16
    add_sofa(f"{name}_LoungeSofa", (-2.5, 2.0, z1), 0, mats, col, mats["fabric_beige"])
    add_shelf(f"{name}_Books", (3.5, 3.0, z1), 0, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 8. TANKSTELLE (Willow Gas Station)
# ==============================================================================
def build_tankstelle(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    # Shop behind
    W, D, H = 11.0, 7.5, 3.5
    _build_shell_floor(f"{name}_Shop", W, D, H, 0.0, mats["plaster_white"], mats["blue"], mats["glass"], mats["tile_white"], col, root, win_front=3, win_side=2, has_front_door=True, door_w=1.8)
    # Canopy in front (-Y)
    _parent_all(
        [
            create_box(f"{name}_ShopRoof", (W + 0.4, D + 0.4, 0.3), (0, 0, H + 0.15), mat=mats["blue"], col=col),
            create_box(f"{name}_Canopy", (13.0, 7.0, 0.45), (0, -8.5, 4.4), mat=mats["plaster_white"], col=col),
            create_box(f"{name}_CanopyTrim", (13.1, 7.1, 0.22), (0, -8.5, 4.55), mat=mats["blue"], col=col),
            create_cylinder(f"{name}_PillarL", 0.24, 4.4, 12, (-4.5, -8.5, 2.2), mat=mats["steel"], col=col),
            create_cylinder(f"{name}_PillarR", 0.24, 4.4, 12, (4.5, -8.5, 2.2), mat=mats["steel"], col=col),
            # 2 Fuel Pump Islands
            create_box(f"{name}_IslandL", (1.2, 3.2, 0.18), (-2.5, -8.5, 0.09), mat=mats["concrete"], col=col),
            create_box(f"{name}_PumpL1", (0.7, 0.6, 1.7), (-2.5, -7.6, 0.95), mat=mats["blue"], col=col),
            create_box(f"{name}_PumpL2", (0.7, 0.6, 1.7), (-2.5, -9.4, 0.95), mat=mats["blue"], col=col),
            create_box(f"{name}_IslandR", (1.2, 3.2, 0.18), (2.5, -8.5, 0.09), mat=mats["concrete"], col=col),
            create_box(f"{name}_PumpR1", (0.7, 0.6, 1.7), (2.5, -7.6, 0.95), mat=mats["blue"], col=col),
            create_box(f"{name}_PumpR2", (0.7, 0.6, 1.7), (2.5, -9.4, 0.95), mat=mats["blue"], col=col),
            create_text_sign(f"{name}_Sign", "WILLOW TANK", size=0.52, depth=0.05, loc=(0, -12.15, 4.55), mat=mats["gold"], col=col),
        ],
        root,
    )
    # Shop interior
    add_counter(f"{name}_Counter", (-2.5, 1.0, 0.16), 0, 3.2, mats, col)
    add_shelf(f"{name}_Snacks", (2.8, 1.5, 0.16), 0, mats, col, width=3.2, height=1.9)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 9. MODERNES APARTMENTHAUS (Residential A)
# ==============================================================================
def build_apartment_modern(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 15.0, 12.0, 3.2
    for fl in range(3):
        _build_shell_floor(f"{name}_F{fl}", W, D, H, fl * H, mats["plaster_cream"], mats["dark_metal"], mats["glass"], mats["wood_floor"], col, root, win_front=4, win_side=3, has_front_door=(fl == 0), door_w=1.8)
        if fl > 0:
            # Balconies on front
            for bx in (-4.2, 4.2):
                bz = fl * H
                _parent_all(
                    [
                        create_box(f"{name}_Balc_{fl}_{bx}", (4.2, 1.4, 0.14), (bx, -D * 0.5 - 0.7, bz + 0.07), mat=mats["concrete"], col=col),
                        create_box(f"{name}_BalcRail_{fl}_{bx}", (4.2, 0.05, 0.95), (bx, -D * 0.5 - 1.38, bz + 0.55), mat=mats["glass"], col=col),
                    ],
                    root,
                )
    _parent_all(
        [
            create_box(f"{name}_Roof", (W + 0.4, D + 0.4, 0.35), (0, 0, 3 * H + 0.17), mat=mats["dark_metal"], col=col),
        ],
        root,
    )
    # Furnished apartments on all 3 floors
    for fl in range(3):
        zf = fl * H + 0.16
        add_sofa(f"{name}_Sofa_{fl}", (-4.2, -1.5, zf), 0, mats, col, mats["fabric_grey"])
        add_table_and_chairs(f"{name}_Table_{fl}", (-4.2, 2.5, zf), mats, col, round_table=False)
        add_bed(f"{name}_Bed_{fl}", (4.2, 2.5, zf), 0, mats, col)
        add_shelf(f"{name}_Wardrobe_{fl}", (6.5, -2.5, zf), -math.pi / 2, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 10. STADTHAUS / ALTBAU (Residential B)
# ==============================================================================
def build_stadthaus(name, loc, rot_z, mats, col, wall_key="plaster_ochre"):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 12.0, 11.0, 3.3
    _build_shell_floor(f"{name}_GF", W, D, H, 0.0, mats[wall_key], mats["wood_dark"], mats["glass"], mats["wood_floor"], col, root, win_front=3, win_side=2, has_front_door=True, door_w=1.5)
    _build_shell_floor(f"{name}_UF", W, D, H, H, mats[wall_key], mats["wood_dark"], mats["glass"], mats["wood_floor"], col, root, win_front=3, win_side=2, has_front_door=False)
    _parent_all(
        [
            create_prism_roof(f"{name}_Roof", W + 0.8, D + 0.8, 2.6, (0, 0, 2 * H), mat=mats["roof_terra"], col=col),
            create_box(f"{name}_Chimney", (0.7, 0.7, 1.8), (3.5, 1.5, 2 * H + 2.2), mat=mats["brick_red"], col=col),
        ],
        root,
    )
    # Interior
    add_sofa(f"{name}_Sofa", (-2.8, 1.5, 0.16), 0, mats, col, mats["fabric_beige"])
    add_table_and_chairs(f"{name}_Dining", (2.8, 1.5, 0.16), mats, col, round_table=True)
    add_bed(f"{name}_Bed", (-2.8, 2.0, H + 0.16), 0, mats, col)
    add_desk(f"{name}_Study", (2.8, 2.0, H + 0.16), 0, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root


# ==============================================================================
# 11. BÜROGEBÄUDE / WILLOW BANK (4-story Commercial)
# ==============================================================================
def build_buerogebaeude(name, loc, rot_z, mats, col):
    root = _make_root(name, loc, rot_z, col)
    W, D, H = 16.0, 13.0, 3.4
    for fl in range(4):
        _build_shell_floor(f"{name}_F{fl}", W, D, H, fl * H, mats["steel"], mats["dark_metal"], mats["glass_dark"] if fl > 0 else mats["glass"], mats["tile_marble"] if fl == 0 else mats["tile_white"], col, root, win_front=5, win_side=4, has_front_door=(fl == 0), door_w=2.2)

    _parent_all(
        [
            create_box(f"{name}_Roof", (W + 0.5, D + 0.5, 0.4), (0, 0, 4 * H + 0.2), mat=mats["dark_metal"], col=col),
            create_text_sign(f"{name}_Sign", "WILLOW BANK", size=0.52, depth=0.05, loc=(0, -D * 0.5 - 0.18, H + 0.2), mat=mats["gold"], col=col),
        ],
        root,
    )
    # GF Bank Lobby
    add_counter(f"{name}_Tellers", (0, 2.2, 0.16), 0, 7.0, mats, col)
    add_sofa(f"{name}_WaitL", (-4.5, -2.5, 0.16), 0, mats, col, mats["leather_black"])
    # Upper floors open-plan offices
    for fl in (1, 2, 3):
        zf = fl * H + 0.16
        for ox in (-4.5, 0.0, 4.5):
            add_desk(f"{name}_Desk_{fl}_{ox}", (ox, 2.5, zf), 0, mats, col)
            add_desk(f"{name}_DeskB_{fl}_{ox}", (ox, -2.0, zf), math.pi, mats, col)

    for o in col.objects:
        if o.name.startswith(name) and o != root and o.parent is None:
            o.parent = root
    return root
