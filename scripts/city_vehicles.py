import math
import bpy
import bmesh
from city_utils import make_material, create_box, create_cylinder, create_torus


CAR_SPECS = {
    "kleinwagen": {
        "length": 3.85,
        "width": 1.72,
        "ground_z": 0.18,
        "belt_z": 0.88,
        "roof_z": 1.46,
        "hood_len": 0.85,
        "cabin_len": 2.15,
        "trunk_len": 0.35,
        "wheel_r": 0.30,
        "wheel_w": 0.20,
        "wheelbase_f": 1.25,
        "wheelbase_r": -1.25,
        "roof_back_drop": 0.12,
        "hatch_angle": True,
        "roof_rails": False,
        "spoiler": False,
    },
    "limousine": {
        "length": 4.65,
        "width": 1.80,
        "ground_z": 0.17,
        "belt_z": 0.88,
        "roof_z": 1.43,
        "hood_len": 1.25,
        "cabin_len": 1.95,
        "trunk_len": 0.90,
        "wheel_r": 0.32,
        "wheel_w": 0.22,
        "wheelbase_f": 1.45,
        "wheelbase_r": -1.40,
        "roof_back_drop": 0.08,
        "hatch_angle": False,
        "roof_rails": False,
        "spoiler": False,
    },
    "kombi": {
        "length": 4.75,
        "width": 1.80,
        "ground_z": 0.17,
        "belt_z": 0.88,
        "roof_z": 1.47,
        "hood_len": 1.22,
        "cabin_len": 2.70,
        "trunk_len": 0.28,
        "wheel_r": 0.32,
        "wheel_w": 0.22,
        "wheelbase_f": 1.48,
        "wheelbase_r": -1.42,
        "roof_back_drop": 0.05,
        "hatch_angle": True,
        "roof_rails": True,
        "spoiler": False,
    },
    "suv": {
        "length": 4.68,
        "width": 1.92,
        "ground_z": 0.25,
        "belt_z": 1.04,
        "roof_z": 1.74,
        "hood_len": 1.15,
        "cabin_len": 2.65,
        "trunk_len": 0.30,
        "wheel_r": 0.37,
        "wheel_w": 0.25,
        "wheelbase_f": 1.45,
        "wheelbase_r": -1.40,
        "roof_back_drop": 0.04,
        "hatch_angle": True,
        "roof_rails": True,
        "spoiler": False,
    },
    "transporter": {
        "length": 5.10,
        "width": 1.96,
        "ground_z": 0.22,
        "belt_z": 1.12,
        "roof_z": 2.24,
        "hood_len": 0.72,
        "cabin_len": 3.85,
        "trunk_len": 0.05,
        "wheel_r": 0.35,
        "wheel_w": 0.23,
        "wheelbase_f": 1.65,
        "wheelbase_r": -1.55,
        "roof_back_drop": 0.02,
        "hatch_angle": False,
        "roof_rails": False,
        "spoiler": False,
    },
    "sportwagen": {
        "length": 4.42,
        "width": 1.88,
        "ground_z": 0.13,
        "belt_z": 0.78,
        "roof_z": 1.26,
        "hood_len": 1.45,
        "cabin_len": 1.75,
        "trunk_len": 0.65,
        "wheel_r": 0.31,
        "wheel_w": 0.25,
        "wheelbase_f": 1.38,
        "wheelbase_r": -1.32,
        "roof_back_drop": 0.18,
        "hatch_angle": False,
        "roof_rails": False,
        "spoiler": True,
    },
}


def _parent_to(obj, parent):
    obj.parent = parent
    return obj


def _make_wheel(name, radius, width, loc, mats, col, parent):
    # Tire (32 smooth segments)
    tire = create_cylinder(
        f"{name}_Tire",
        radius,
        width,
        segments=32,
        loc=loc,
        rot=(0, math.pi / 2, 0),
        mat=mats["tire"],
        col=col,
    )
    _parent_to(tire, parent)
    # Alloy rim
    rim = create_cylinder(
        f"{name}_Rim",
        radius * 0.65,
        width + 0.02,
        segments=24,
        loc=loc,
        rot=(0, math.pi / 2, 0),
        mat=mats["chrome"],
        col=col,
    )
    _parent_to(rim, parent)
    # Inner dark dish
    dish = create_cylinder(
        f"{name}_Dish",
        radius * 0.50,
        width + 0.025,
        segments=24,
        loc=loc,
        rot=(0, math.pi / 2, 0),
        mat=mats["dark_metal"],
        col=col,
    )
    _parent_to(dish, parent)
    # Hubcap center
    hub = create_cylinder(
        f"{name}_Hub",
        radius * 0.20,
        width + 0.035,
        segments=16,
        loc=loc,
        rot=(0, math.pi / 2, 0),
        mat=mats["chrome"],
        col=col,
    )
    _parent_to(hub, parent)


def _add_car_interior(name, spec, mats, col, parent):
    """Build detailed interior: floor pan, center console, dashboard, steering wheel, front seats, rear bench, mirror."""
    w = spec["width"]
    gz = spec["ground_z"]
    bz = spec["belt_z"]
    rz = spec["roof_z"]
    hl = spec["hood_len"]
    cl = spec["cabin_len"]
    half_len = spec["length"] * 0.5

    # Cabin Y bounds (front of cabin is just behind hood)
    cab_front_y = half_len - hl - 0.10
    cab_rear_y = cab_front_y - cl + 0.20
    floor_z = gz + 0.06
    seat_mat = mats["leather_black"]
    trim_mat = mats["dark_metal"]

    # 1. Floor pan & carpet
    _parent_to(
        create_box(
            f"{name}_FloorPan",
            (w - 0.22, cl - 0.25, 0.06),
            (0, (cab_front_y + cab_rear_y) * 0.5, floor_z),
            mat=trim_mat,
            col=col,
        ),
        parent,
    )

    # 2. Dashboard
    dash_y = cab_front_y - 0.24
    dash_z = bz - 0.08
    _parent_to(
        create_box(
            f"{name}_Dashboard",
            (w - 0.24, 0.42, 0.28),
            (0, dash_y, dash_z),
            mat=trim_mat,
            col=col,
        ),
        parent,
    )
    # Infotainment screen in center
    _parent_to(
        create_box(
            f"{name}_Infotainment",
            (0.24, 0.04, 0.14),
            (0, dash_y - 0.19, dash_z + 0.08),
            mat=mats["screen_glow"],
            col=col,
        ),
        parent,
    )
    # Instrument cluster gauge hood (driver side = -X)
    drv_x = -w * 0.24
    _parent_to(
        create_box(
            f"{name}_Gauges",
            (0.28, 0.05, 0.12),
            (drv_x, dash_y - 0.18, dash_z + 0.08),
            mat=mats["screen_glow"],
            col=col,
        ),
        parent,
    )

    # 3. Steering column & wheel (driver left side: -X)
    sw_y = dash_y - 0.30
    sw_z = dash_z + 0.04
    _parent_to(
        create_cylinder(
            f"{name}_SteerCol",
            0.035,
            0.26,
            10,
            (drv_x, dash_y - 0.16, sw_z - 0.02),
            rot=(math.radians(72), 0, 0),
            mat=trim_mat,
            col=col,
        ),
        parent,
    )
    # Steering wheel torus rim + hub + spokes
    _parent_to(
        create_torus(
            f"{name}_SteerWheel",
            0.165,
            0.020,
            major_seg=28,
            minor_seg=10,
            loc=(drv_x, sw_y, sw_z),
            rot=(math.radians(72), 0, 0),
            mat=seat_mat,
            col=col,
        ),
        parent,
    )
    _parent_to(
        create_cylinder(
            f"{name}_SteerHub",
            0.055,
            0.04,
            16,
            (drv_x, sw_y, sw_z),
            rot=(math.radians(72), 0, 0),
            mat=mats["chrome"],
            col=col,
        ),
        parent,
    )

    # 4. Center console & gear shifter
    _parent_to(
        create_box(
            f"{name}_Console",
            (0.22, 0.95, 0.26),
            (0, dash_y - 0.62, floor_z + 0.15),
            mat=trim_mat,
            col=col,
        ),
        parent,
    )
    _parent_to(
        create_cylinder(
            f"{name}_GearStick",
            0.018,
            0.16,
            8,
            (0, dash_y - 0.48, floor_z + 0.33),
            rot=(math.radians(-10), 0, 0),
            mat=mats["chrome"],
            col=col,
        ),
        parent,
    )
    _parent_to(
        create_box(
            f"{name}_GearKnob",
            (0.045, 0.045, 0.05),
            (0, dash_y - 0.46, floor_z + 0.41),
            mat=seat_mat,
            col=col,
        ),
        parent,
    )

    # 5. Front Bucket Seats (Driver -X, Passenger +X)
    front_seat_y = dash_y - 0.72
    for sgn, tag in ((-1, "Driver"), (1, "Pass")):
        sx = sgn * (w * 0.24)
        # Cushion
        _parent_to(
            create_box(
                f"{name}_Seat{tag}_Base",
                (0.46, 0.48, 0.14),
                (sx, front_seat_y, floor_z + 0.18),
                mat=seat_mat,
                col=col,
            ),
            parent,
        )
        # Backrest (slightly reclined)
        _parent_to(
            create_box(
                f"{name}_Seat{tag}_Back",
                (0.44, 0.13, 0.56),
                (sx, front_seat_y - 0.22, floor_z + 0.48),
                rot=(math.radians(-14), 0, 0),
                mat=seat_mat,
                col=col,
            ),
            parent,
        )
        # Headrest
        _parent_to(
            create_box(
                f"{name}_Seat{tag}_Head",
                (0.24, 0.10, 0.16),
                (sx, front_seat_y - 0.30, floor_z + 0.82),
                rot=(math.radians(-10), 0, 0),
                mat=seat_mat,
                col=col,
            ),
            parent,
        )

    # 6. Rear Bench Seat (except cargo area of transporter if desired, or keep 2nd row bench)
    rear_seat_y = front_seat_y - 0.85
    if rear_seat_y > cab_rear_y + 0.25:
        _parent_to(
            create_box(
                f"{name}_RearBench_Base",
                (w - 0.34, 0.48, 0.15),
                (0, rear_seat_y, floor_z + 0.19),
                mat=seat_mat,
                col=col,
            ),
            parent,
        )
        _parent_to(
            create_box(
                f"{name}_RearBench_Back",
                (w - 0.36, 0.14, 0.52),
                (0, rear_seat_y - 0.22, floor_z + 0.48),
                rot=(math.radians(-12), 0, 0),
                mat=seat_mat,
                col=col,
            ),
            parent,
        )
        for hx in (-w * 0.26, w * 0.26):
            _parent_to(
                create_box(
                    f"{name}_RearHead",
                    (0.22, 0.09, 0.14),
                    (hx, rear_seat_y - 0.29, floor_z + 0.79),
                    mat=seat_mat,
                    col=col,
                ),
                parent,
            )

    # 7. Rearview Mirror
    _parent_to(
        create_box(
            f"{name}_RearviewMirror",
            (0.20, 0.04, 0.06),
            (0, cab_front_y - 0.28, rz - 0.14),
            mat=trim_mat,
            col=col,
        ),
        parent,
    )


def build_car(name, body_style, color_rgb, loc, rot_z, mats, col, variant=None):
    """Build a complete car with distinct Karosserieform and full interior."""
    spec = CAR_SPECS[body_style]
    L = spec["length"]
    W = spec["width"]
    gz = spec["ground_z"]
    bz = spec["belt_z"]
    rz = spec["roof_z"]
    hl = spec["hood_len"]
    cl = spec["cabin_len"]
    tl = spec["trunk_len"]
    half_L = L * 0.5

    # Parent empty for clean placement
    root = bpy.data.objects.new(name, None)
    root.empty_display_type = "PLAIN_AXES"
    root.empty_display_size = 0.4
    root.location = loc
    root.rotation_euler = (0, 0, rot_z)
    col.objects.link(root)

    body_mat = make_material(f"CarPaint_{name}", color_rgb, roughness=0.22, metallic=0.35)
    trim_mat = mats["dark_metal"]
    glass_mat = mats["glass"]

    # --- Lower Body Shell (beveled, smooth non-polygonal panels) ---
    # Front hood block (+Y)
    hood_y = half_L - hl * 0.5
    hood_h = bz - gz
    _parent_to(
        create_box(
            f"{name}_Hood",
            (W - 0.04, hl, hood_h),
            (0, hood_y, gz + hood_h * 0.5),
            mat=body_mat,
            col=col,
            bevel=0.05,
        ),
        root,
    )

    # Rear trunk / lower rear block (-Y)
    if tl > 0.08:
        trunk_y = -half_L + tl * 0.5
        trunk_h = bz - gz + (0.04 if body_style == "limousine" else 0.0)
        _parent_to(
            create_box(
                f"{name}_Trunk",
                (W - 0.04, tl, trunk_h),
                (0, trunk_y, gz + trunk_h * 0.5),
                mat=body_mat,
                col=col,
                bevel=0.05,
            ),
            root,
        )

    # Left & Right lower doors / body sides around the cabin
    cab_front_y = half_L - hl
    cab_rear_y = -half_L + tl
    cab_mid_y = (cab_front_y + cab_rear_y) * 0.5
    cab_actual_len = cab_front_y - cab_rear_y
    door_h = bz - gz
    door_thick = 0.09
    door_mat = make_material(f"CarDoor_{name}", (0.95, 0.95, 0.95), roughness=0.25) if variant == "police" else body_mat

    for sgn, side in ((-1, "L"), (1, "R")):
        _parent_to(
            create_box(
                f"{name}_Side_{side}",
                (door_thick, cab_actual_len, door_h),
                (sgn * (W * 0.5 - door_thick * 0.5 - 0.01), cab_mid_y, gz + door_h * 0.5),
                mat=door_mat,
                col=col,
                bevel=0.025,
            ),
            root,
        )
        # Door handle
        _parent_to(
            create_box(
                f"{name}_Handle_{side}",
                (0.03, 0.14, 0.035),
                (sgn * (W * 0.5 - 0.005), cab_mid_y + 0.15, bz - 0.14),
                mat=mats["chrome"],
                col=col,
                bevel=0.008,
            ),
            root,
        )
        # Side mirror
        _parent_to(
            create_box(
                f"{name}_Mirror_{side}",
                (0.14, 0.09, 0.08),
                (sgn * (W * 0.5 + 0.05), cab_front_y - 0.25, bz + 0.06),
                mat=trim_mat,
                col=col,
                bevel=0.018,
            ),
            root,
        )

    # Front & Rear Bumpers (beveled)
    _parent_to(
        create_box(f"{name}_BumperF", (W + 0.02, 0.16, 0.22), (0, half_L + 0.02, gz + 0.11), mat=trim_mat, col=col, bevel=0.04),
        root,
    )
    _parent_to(
        create_box(f"{name}_BumperR", (W + 0.02, 0.16, 0.22), (0, -half_L - 0.02, gz + 0.11), mat=trim_mat, col=col, bevel=0.04),
        root,
    )

    # Front Grille & Headlights
    _parent_to(
        create_box(f"{name}_Grille", (W * 0.44, 0.04, 0.20), (0, half_L + 0.01, gz + hood_h * 0.52), mat=trim_mat, col=col),
        root,
    )
    for sgn in (-1, 1):
        _parent_to(
            create_box(f"{name}_Headlight_{sgn}", (0.28, 0.05, 0.13), (sgn * (W * 0.34), half_L + 0.01, gz + hood_h * 0.62), mat=mats["headlight"], col=col),
            root,
        )
        _parent_to(
            create_box(f"{name}_Taillight_{sgn}", (0.28, 0.05, 0.14), (sgn * (W * 0.34), -half_L - 0.01, bz - 0.10), mat=mats["taillight"], col=col),
            root,
        )

    # License plates
    _parent_to(
        create_box(f"{name}_PlateF", (0.42, 0.02, 0.10), (0, half_L + 0.09, gz + 0.12), mat=mats["plaster_white"], col=col),
        root,
    )
    _parent_to(
        create_box(f"{name}_PlateR", (0.42, 0.02, 0.10), (0, -half_L - 0.09, gz + 0.14), mat=mats["plaster_white"], col=col),
        root,
    )

    # --- Upper Greenhouse (Roof, Pillars, Transparent Windows) ---
    greenhouse_h = rz - bz
    # Roof panel (set back from hood for windshield rake, and forward from rear depending on body style)
    ws_rake = 0.38 if body_style != "transporter" else 0.18
    rear_rake = 0.28 if spec["hatch_angle"] else (0.36 if body_style in ("limousine", "sportwagen") else 0.08)
    roof_front_y = cab_front_y - ws_rake
    roof_rear_y = cab_rear_y + rear_rake
    roof_len = max(0.8, roof_front_y - roof_rear_y)
    roof_mid_y = (roof_front_y + roof_rear_y) * 0.5
    roof_w = W - 0.20

    _parent_to(
        create_box(
            f"{name}_Roof",
            (roof_w, roof_len, 0.07),
            (0, roof_mid_y, rz - 0.035),
            mat=body_mat,
            col=col,
        ),
        root,
    )

    # Windshield (transparent glass)
    ws_dx = roof_front_y - cab_front_y  # negative
    ws_dz = greenhouse_h
    ws_len = math.hypot(ws_dx, ws_dz)
    ws_ang = math.atan2(-ws_dx, ws_dz)
    _parent_to(
        create_box(
            f"{name}_Windshield",
            (roof_w - 0.08, 0.03, ws_len),
            (0, (cab_front_y + roof_front_y) * 0.5, bz + greenhouse_h * 0.5),
            rot=(ws_ang, 0, 0),
            mat=glass_mat,
            col=col,
        ),
        root,
    )

    # Rear Window (transparent glass)
    rw_dx = cab_rear_y - roof_rear_y  # negative
    rw_dz = greenhouse_h
    rw_len = math.hypot(rw_dx, rw_dz)
    rw_ang = math.atan2(-rw_dx, rw_dz)
    _parent_to(
        create_box(
            f"{name}_RearWindow",
            (roof_w - 0.08, 0.03, rw_len),
            (0, (cab_rear_y + roof_rear_y) * 0.5, bz + greenhouse_h * 0.5),
            rot=(-rw_ang, 0, 0),
            mat=glass_mat,
            col=col,
        ),
        root,
    )

    # Side Windows (transparent glass) & Pillars
    for sgn, side in ((-1, "L"), (1, "R")):
        win_x = sgn * (W * 0.5 - 0.08)
        # Side glass pane
        _parent_to(
            create_box(
                f"{name}_SideGlass_{side}",
                (0.03, roof_len - 0.06, greenhouse_h - 0.06),
                (win_x, roof_mid_y, bz + greenhouse_h * 0.5),
                mat=glass_mat,
                col=col,
            ),
            root,
        )
        # A-pillar
        _parent_to(
            create_box(
                f"{name}_PillarA_{side}",
                (0.06, 0.07, ws_len),
                (sgn * (roof_w * 0.5 - 0.02), (cab_front_y + roof_front_y) * 0.5, bz + greenhouse_h * 0.5),
                rot=(ws_ang, 0, 0),
                mat=body_mat,
                col=col,
            ),
            root,
        )
        # B-pillar
        _parent_to(
            create_box(
                f"{name}_PillarB_{side}",
                (0.06, 0.09, greenhouse_h),
                (win_x, roof_mid_y + 0.05, bz + greenhouse_h * 0.5),
                mat=trim_mat,
                col=col,
            ),
            root,
        )
        # C/D-pillar
        _parent_to(
            create_box(
                f"{name}_PillarC_{side}",
                (0.07, 0.12, rw_len),
                (sgn * (roof_w * 0.5 - 0.02), (cab_rear_y + roof_rear_y) * 0.5, bz + greenhouse_h * 0.5),
                rot=(-rw_ang, 0, 0),
                mat=body_mat,
                col=col,
            ),
            root,
        )

    # Optional Roof Rails (Kombi & SUV)
    if spec["roof_rails"]:
        for sgn in (-1, 1):
            _parent_to(
                create_box(
                    f"{name}_RoofRail_{sgn}",
                    (0.04, roof_len * 0.82, 0.05),
                    (sgn * (roof_w * 0.40), roof_mid_y, rz + 0.035),
                    mat=mats["chrome"],
                    col=col,
                ),
                root,
            )

    # Optional Rear Spoiler (Sportwagen)
    if spec["spoiler"]:
        _parent_to(
            create_box(
                f"{name}_Spoiler",
                (W * 0.86, 0.22, 0.04),
                (0, -half_L + 0.16, bz + 0.14),
                mat=trim_mat,
                col=col,
            ),
            root,
        )
        for sgn in (-1, 1):
            _parent_to(
                create_box(
                    f"{name}_SpoilerStrut_{sgn}",
                    (0.05, 0.08, 0.12),
                    (sgn * W * 0.28, -half_L + 0.16, bz + 0.06),
                    mat=trim_mat,
                    col=col,
                ),
                root,
            )

    # Emergency Variants
    if variant == "police":
        # Lightbar on roof
        _parent_to(
            create_box(f"{name}_LightbarB", (0.45, 0.20, 0.10), (-0.26, roof_mid_y + 0.1, rz + 0.06), mat=mats["siren_blue"], col=col),
            root,
        )
        _parent_to(
            create_box(f"{name}_LightbarR", (0.45, 0.20, 0.10), (0.26, roof_mid_y + 0.1, rz + 0.06), mat=mats["siren_red"], col=col),
            root,
        )
        # Front pushbar
        _parent_to(
            create_box(f"{name}_Pushbar", (0.85, 0.08, 0.30), (0, half_L + 0.12, gz + 0.22), mat=trim_mat, col=col),
            root,
        )
    elif variant == "ambulance":
        # Red side stripe & roof lightbar
        for sgn in (-1, 1):
            _parent_to(
                create_box(f"{name}_AmbStripe_{sgn}", (0.02, cab_actual_len * 0.9, 0.14), (sgn * (W * 0.5 - 0.005), cab_mid_y, gz + door_h * 0.55), mat=mats["red"], col=col),
                root,
            )
        _parent_to(
            create_box(f"{name}_AmbLightbar", (1.1, 0.22, 0.12), (0, roof_front_y - 0.25, rz + 0.06), mat=mats["siren_blue"], col=col),
            root,
        )

    # --- 4 Wheels ---
    wx = W * 0.5 - spec["wheel_w"] * 0.42
    wz = spec["wheel_r"]
    _make_wheel(f"{name}_FL", spec["wheel_r"], spec["wheel_w"], (-wx, spec["wheelbase_f"], wz), mats, col, root)
    _make_wheel(f"{name}_FR", spec["wheel_r"], spec["wheel_w"], (wx, spec["wheelbase_f"], wz), mats, col, root)
    _make_wheel(f"{name}_RL", spec["wheel_r"], spec["wheel_w"], (-wx, spec["wheelbase_r"], wz), mats, col, root)
    _make_wheel(f"{name}_RR", spec["wheel_r"], spec["wheel_w"], (wx, spec["wheelbase_r"], wz), mats, col, root)

    # --- Full Interior ---
    _add_car_interior(name, spec, mats, col, root)

    return root
