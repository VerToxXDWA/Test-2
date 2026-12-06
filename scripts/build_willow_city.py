import math
import os
import random
import sys
import bpy
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

BASE_DIR = os.path.dirname(SCRIPT_DIR)
RENDER_DIR = os.path.join(BASE_DIR, "renders")
os.makedirs(RENDER_DIR, exist_ok=True)
BLEND_PATH = os.path.join(BASE_DIR, "willow_city_complete.blend")

from city_utils import (
    clear_scene,
    get_or_create_collection,
    init_common_materials,
    create_box,
    create_cylinder,
    add_tree,
    add_pine_tree,
    add_bush,
    add_rock,
)
from city_vehicles import build_car
from city_buildings import (
    build_rathaus,
    build_krankenhaus,
    build_polizeiwache,
    build_feuerwache,
    build_supermarkt,
    build_schule,
    build_cafe,
    build_tankstelle,
    build_apartment_modern,
    build_stadthaus,
    build_buerogebaeude,
)

# Streets are 0.5x thinner: 6.5m wide (half-width = 3.25m) instead of 12m!
ROAD_HALF = 3.25


def build_road_network(mats, col):
    """Build 12x larger map (640m x 540m) with 0.5x thinner streets (6.5m), sidewalks, and country roads."""
    # Forest / meadow ground covering 640m x 540m (345,600 m^2 = 12.04x larger than 184x156!)
    create_box("World_Meadow_Base", (640.0, 540.0, 0.30), (0, 0, -0.25), mat=mats["forest_floor"], col=col)

    # Downtown asphalt grid (184m x 156m)
    create_box("City_Asphalt_Base", (184.0, 156.0, 0.20), (0, 0, -0.10), mat=mats["asphalt"], col=col)

    # 4 Landstrassen (Country Roads, 6.5m wide = 0.5x thinner) extending out to +-320m / +-270m
    # West & East Landstrasse (Y = 0)
    create_box("Landstrasse_West", (228.0, ROAD_HALF * 2, 0.20), (-206.0, 0.0, -0.10), mat=mats["asphalt"], col=col)
    create_box("Landstrasse_Ost", (228.0, ROAD_HALF * 2, 0.20), (206.0, 0.0, -0.10), mat=mats["asphalt"], col=col)
    # North & South Landstrasse (X = 0)
    create_box("Landstrasse_Nord", (ROAD_HALF * 2, 192.0, 0.20), (0.0, 174.0, -0.10), mat=mats["asphalt"], col=col)
    create_box("Landstrasse_Sued", (ROAD_HALF * 2, 192.0, 0.20), (0.0, -174.0, -0.10), mat=mats["asphalt"], col=col)

    # Sidewalk blocks (widened to meet the 0.5x thinner 6.5m streets cleanly!)
    # Road centers: X = -56, 0, 56; Y = -48, 0, 48. Road edges are +-3.25m from center.
    blocks = [
        ("Block_NW", (-28.0, 24.0), (49.5, 41.5)),
        ("Block_NE", (28.0, 24.0), (49.5, 41.5)),
        ("Block_SW", (-28.0, -24.0), (49.5, 41.5)),
        ("Block_SE", (28.0, -24.0), (49.5, 41.5)),
        ("Block_N_W", (-28.0, 65.0), (49.5, 27.5)),
        ("Block_N_E", (28.0, 65.0), (49.5, 27.5)),
        ("Block_S_W", (-28.0, -65.0), (49.5, 27.5)),
        ("Block_S_E", (28.0, -65.0), (49.5, 27.5)),
        ("Block_West_Mid", (-75.0, 24.0), (31.5, 41.5)),
        ("Block_West_Low", (-75.0, -24.0), (31.5, 41.5)),
        ("Block_East_Mid", (75.0, 24.0), (31.5, 41.5)),
        ("Block_East_Low", (75.0, -24.0), (31.5, 41.5)),
    ]
    for bname, (bx, by), (bw, bd) in blocks:
        create_box(bname, (bw, bd, 0.16), (bx, by, 0.08), mat=mats["sidewalk"], col=col)

    # Dashed lane centerlines & edge lines on city streets + Landstrassen
    for ry in (-48.0, 0.0, 48.0):
        x_start, x_end = (-316, 318) if ry == 0.0 else (-88, 90)
        for dx in range(x_start, x_end, 6):
            if abs(dx) < 5 or abs(dx - 56) < 5 or abs(dx + 56) < 5:
                continue
            create_box(f"Dash_X_{ry}_{dx}", (2.6, 0.12, 0.01), (dx, ry, 0.006), mat=mats["road_white"], col=col)

    for rx in (-56.0, 0.0, 56.0):
        y_start, y_end = (-266, 268) if rx == 0.0 else (-74, 76)
        for dy in range(y_start, y_end, 6):
            if abs(dy) < 5 or abs(dy - 48) < 5 or abs(dy + 48) < 5:
                continue
            create_box(f"Dash_Y_{rx}_{dy}", (0.12, 2.6, 0.01), (rx, dy, 0.006), mat=mats["road_white"], col=col)

    # Crosswalks (Zebrastreifen) sized for 6.5m roads
    for ix in (-56.0, 0.0, 56.0):
        for iy in (-48.0, 0.0, 48.0):
            for sgn in (-1, 1):
                cy = iy + sgn * 4.5
                for sx in (-2.2, -1.1, 0.0, 1.1, 2.2):
                    create_box(f"CW_NS_{ix}_{iy}_{sgn}_{sx}", (0.5, 1.8, 0.012), (ix + sx, cy, 0.007), mat=mats["road_white"], col=col)
            for sgn in (-1, 1):
                cx = ix + sgn * 4.5
                for sy in (-2.2, -1.1, 0.0, 1.1, 2.2):
                    create_box(f"CW_EW_{ix}_{iy}_{sgn}_{sy}", (1.8, 0.5, 0.012), (cx, iy + sy, 0.007), mat=mats["road_white"], col=col)

    # Country Road Guardrails (Leitplanken) & Reflector Posts (Leitpfosten)
    for side_y in (-ROAD_HALF - 0.5, ROAD_HALF + 0.5):
        for rx in (-200.0, 200.0):
            create_box(f"Guardrail_X_{rx}_{side_y}", (180.0, 0.12, 0.65), (rx, side_y, 0.35), mat=mats["steel"], col=col)
        for px in range(-310, -96, 25):
            create_cylinder(f"Post_W_{px}_{side_y}", 0.06, 0.95, 12, (px, side_y, 0.45), mat=mats["plaster_white"], col=col)
        for px in range(100, 315, 25):
            create_cylinder(f"Post_E_{px}_{side_y}", 0.06, 0.95, 12, (px, side_y, 0.45), mat=mats["plaster_white"], col=col)

    for side_x in (-ROAD_HALF - 0.5, ROAD_HALF + 0.5):
        for ry in (-170.0, 170.0):
            create_box(f"Guardrail_Y_{ry}_{side_x}", (0.12, 150.0, 0.65), (side_x, ry, 0.35), mat=mats["steel"], col=col)
        for py in range(-260, -80, 25):
            create_cylinder(f"Post_S_{py}_{side_x}", 0.06, 0.95, 12, (side_x, py, 0.45), mat=mats["plaster_white"], col=col)
        for py in range(84, 264, 25):
            create_cylinder(f"Post_N_{py}_{side_x}", 0.06, 0.95, 12, (side_x, py, 0.45), mat=mats["plaster_white"], col=col)


def build_willow_park(mats, col):
    """Build detailed Willow Park on Block SE."""
    px, py = 20.0, -24.0
    create_box("Park_Grass", (24.0, 32.0, 0.04), (px, py, 0.18), mat=mats["grass"], col=col)
    create_box("Park_Path_EW", (24.0, 2.8, 0.05), (px, py, 0.19), mat=mats["stone_cream"], col=col)
    create_box("Park_Path_NS", (2.8, 32.0, 0.05), (px, py, 0.19), mat=mats["stone_cream"], col=col)
    create_cylinder("Park_FountainRim", 3.2, 0.45, 36, (px, py, 0.40), mat=mats["stone_cream"], col=col)
    create_cylinder("Park_FountainWater", 2.8, 0.35, 36, (px, py, 0.42), mat=mats["water"], col=col)
    create_cylinder("Park_FountainPillar", 0.45, 1.8, 24, (px, py, 1.10), mat=mats["stone_cream"], col=col)
    for bx, by, rz in ((16.0, -20.5, 0), (24.0, -20.5, 0), (16.0, -27.5, math.pi), (24.0, -27.5, math.pi)):
        create_box(f"Park_Bench_{bx}_{by}", (1.8, 0.55, 0.45), (bx, by, 0.42), (0, 0, rz), mat=mats["wood_dark"], col=col, bevel=0.02)
    for idx, (tx, ty) in enumerate(((12.0, -12.0), (28.0, -12.0), (12.0, -36.0), (28.0, -36.0), (12.0, -24.0))):
        add_tree(f"Park_Tree_{idx}", (tx, ty, 0.18), mats, col, scale=1.05)


def build_forests(mats, col):
    """Build dense forests (Waelder), bushes, and rocks in all 4 outer quadrants around Willow City."""
    rng = random.Random(42)
    tree_idx = 0
    for qx in (-1, 1):
        for qy in (-1, 1):
            for _ in range(42):
                fx = qx * rng.uniform(96.0, 305.0)
                fy = qy * rng.uniform(82.0, 255.0)
                # Keep clear of Landstrassen
                if abs(fx) < 12.0 or abs(fy) < 12.0:
                    continue
                sc = rng.uniform(0.9, 1.45)
                if tree_idx % 2 == 0:
                    add_pine_tree(f"Forest_Pine_{tree_idx}", (fx, fy, -0.10), mats, col, scale=sc)
                else:
                    add_tree(f"Forest_Leaf_{tree_idx}", (fx, fy, -0.10), mats, col, scale=sc)
                tree_idx += 1

            for b in range(20):
                bx = qx * rng.uniform(95.0, 300.0)
                by = qy * rng.uniform(82.0, 250.0)
                if abs(bx) < 10.0 or abs(by) < 10.0:
                    continue
                add_bush(f"Forest_Bush_{qx}_{qy}_{b}", (bx, by, -0.10), mats, col, scale=rng.uniform(0.8, 1.3))

            for r in range(12):
                rx = qx * rng.uniform(98.0, 295.0)
                ry = qy * rng.uniform(85.0, 245.0)
                if abs(rx) < 10.0 or abs(ry) < 10.0:
                    continue
                add_rock(f"Forest_Rock_{qx}_{qy}_{r}", (rx, ry, -0.10), mats, col, scale=rng.uniform(0.8, 1.8))


def build_street_furniture(mats, col):
    """Add smooth streetlamps, traffic lights, and boulevard trees along the 0.5x thinner streets."""
    lamp_coords = [
        (-45, -4.0), (-25, -4.0), (-10, -4.0), (10, -4.0), (25, -4.0), (45, -4.0),
        (-45, 4.0), (-25, 4.0), (-10, 4.0), (10, 4.0), (25, 4.0), (45, 4.0),
        (-4.0, -35), (-4.0, -16), (-4.0, 16), (-4.0, 35),
        (4.0, -35), (4.0, -16), (4.0, 16), (4.0, 35),
    ]
    for i, (lx, ly) in enumerate(lamp_coords):
        create_cylinder(f"Lamp_Pole_{i}", 0.08, 4.8, 20, (lx, ly, 2.56), mat=mats["dark_metal"], col=col, radius2=0.06, smooth=True)
        create_box(f"Lamp_Arm_{i}", (0.7, 0.10, 0.10), (lx, ly, 4.95), mat=mats["dark_metal"], col=col, bevel=0.015)
        create_box(f"Lamp_Head_{i}", (0.45, 0.25, 0.12), (lx, ly, 4.88), mat=mats["lamp_glow"], col=col, bevel=0.02)

    for i, (tx, ty) in enumerate(((-3.8, -3.8), (3.8, -3.8), (-3.8, 3.8), (3.8, 3.8))):
        create_cylinder(f"TLight_Pole_{i}", 0.09, 4.2, 16, (tx, ty, 2.26), mat=mats["dark_metal"], col=col, smooth=True)
        create_box(f"TLight_Box_{i}", (0.34, 0.34, 0.95), (tx, ty, 4.2), mat=mats["dark_metal"], col=col, bevel=0.02)
        create_box(f"TLight_Red_{i}", (0.36, 0.18, 0.20), (tx, ty, 4.48), mat=mats["siren_red"], col=col)
        create_box(f"TLight_Grn_{i}", (0.36, 0.18, 0.20), (tx, ty, 3.92), mat=mats["foliage_2"], col=col)

    for i, (tx, ty) in enumerate(((-47, 7.5), (-9, 7.5), (9, 7.5), (47, 7.5), (-47, -7.5), (47, -7.5))):
        add_tree(f"Blvd_Tree_{i}", (tx, ty, 0.16), mats, col, scale=0.9)


def place_all_vehicles(mats, col):
    """Place detailed cars of every Karosserieform along the 0.5x thinner 6.5m streets & Landstrassen."""
    vehicles = [
        ("Car_Police_WCPD", "limousine", (0.08, 0.09, 0.11), (-34.0, -1.65, 0.0), -math.pi / 2, "police"),
        ("Car_Ambulance_Hosp", "transporter", (0.95, 0.95, 0.96), (28.0, 9.5, 0.16), -math.pi / 2, "ambulance"),
        ("Car_Kombi_Green", "kombi", (0.12, 0.34, 0.20), (-14.0, -1.65, 0.0), -math.pi / 2, None),
        ("Car_Limousine_Silver", "limousine", (0.72, 0.74, 0.78), (16.0, -1.65, 0.0), -math.pi / 2, None),
        ("Car_Kleinwagen_Red", "kleinwagen", (0.78, 0.14, 0.14), (36.0, -1.65, 0.0), -math.pi / 2, None),
        ("Car_Sportwagen_Orange", "sportwagen", (0.92, 0.36, 0.06), (-22.0, 1.65, 0.0), math.pi / 2, None),
        ("Car_SUV_White", "suv", (0.90, 0.90, 0.92), (12.0, 1.65, 0.0), math.pi / 2, None),
        ("Car_Kombi_Grey", "kombi", (0.36, 0.38, 0.42), (42.0, 1.65, 0.0), math.pi / 2, None),
        ("Car_Kleinwagen_Yellow", "kleinwagen", (0.90, 0.72, 0.12), (1.65, -22.0, 0.0), 0.0, None),
        ("Car_Limousine_Navy", "limousine", (0.10, 0.18, 0.38), (1.65, 22.0, 0.0), 0.0, None),
        ("Car_Transporter_White", "transporter", (0.92, 0.92, 0.90), (-1.65, 30.0, 0.0), math.pi, None),
        ("Car_SUV_Olive", "suv", (0.28, 0.34, 0.22), (-1.65, -18.0, 0.0), math.pi, None),
        ("Car_Kleinwagen_Blue", "kleinwagen", (0.22, 0.56, 0.84), (-22.0, 49.6, 0.0), math.pi / 2, None),
        ("Car_Kombi_Burgundy", "kombi", (0.45, 0.10, 0.15), (24.0, 49.6, 0.0), math.pi / 2, None),
        ("Car_Limousine_Black", "limousine", (0.07, 0.07, 0.08), (54.4, 16.0, 0.0), math.pi, None),
        ("Car_Sportwagen_Blue", "sportwagen", (0.12, 0.36, 0.82), (54.4, -16.0, 0.0), math.pi, None),
        ("Car_Transporter_Orange", "transporter", (0.88, 0.42, 0.10), (-54.4, 18.0, 0.0), 0.0, None),
        ("Car_SUV_Charcoal", "suv", (0.18, 0.19, 0.21), (-20.0, -49.6, 0.0), -math.pi / 2, None),
        # Cars on Country Roads (Landstrassen)
        ("Car_Country_Kombi", "kombi", (0.18, 0.42, 0.30), (-145.0, -1.65, 0.0), -math.pi / 2, None),
        ("Car_Country_Sport", "sportwagen", (0.85, 0.12, 0.12), (165.0, 1.65, 0.0), math.pi / 2, None),
    ]
    for cname, style, color, loc, rz, var in vehicles:
        build_car(cname, style, color, loc, rz, mats, col, variant=var)


def setup_lighting_and_world():
    scene = bpy.context.scene
    for eng in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scene.render.engine = eng
            break
        except Exception:
            pass

    world = bpy.data.worlds.new("WillowWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.58, 0.74, 0.92, 1.0)
        bg.inputs["Strength"].default_value = 0.9

    sun_data = bpy.data.lights.new(name="WillowSun", type="SUN")
    sun_data.energy = 3.2
    sun_data.angle = math.radians(1.5)
    sun_obj = bpy.data.objects.new(name="WillowSun", object_data=sun_data)
    sun_obj.location = (40, -40, 80)
    sun_obj.rotation_euler = (math.radians(48), math.radians(18), math.radians(32))
    scene.collection.objects.link(sun_obj)


def render_view(name, cam_loc, target_loc, lens=32, res_x=1440, res_y=900):
    scene = bpy.context.scene
    cam_data = bpy.data.cameras.new(name + "_Cam")
    cam_data.lens = lens
    cam_data.clip_end = 1500.0
    cam_obj = bpy.data.objects.new(name + "_Cam", cam_data)
    cam_obj.location = cam_loc

    direction = Vector(target_loc) - Vector(cam_loc)
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj

    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.image_settings.file_format = "PNG"
    out_path = os.path.join(RENDER_DIR, f"{name}.png")
    scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    return out_path


def main():
    clear_scene()
    mats = init_common_materials()

    col_infra = get_or_create_collection("01_Infrastructure")
    col_park = get_or_create_collection("02_Willow_Park")
    col_bld = get_or_create_collection("03_Buildings")
    col_veh = get_or_create_collection("04_Vehicles")
    col_forest = get_or_create_collection("05_Forests_Countryside")

    build_road_network(mats, col_infra)
    build_street_furniture(mats, col_infra)
    build_willow_park(mats, col_park)
    build_forests(mats, col_forest)

    # Downtown Willow City buildings
    build_rathaus("Bld_Rathaus", (-28.0, 22.0, 0.16), 0.0, mats, col_bld)
    build_krankenhaus("Bld_Krankenhaus", (28.0, 22.0, 0.16), 0.0, mats, col_bld)
    build_polizeiwache("Bld_WCPD_Polizei", (-36.0, -20.0, 0.16), math.pi, mats, col_bld)
    build_feuerwache("Bld_Feuerwehr", (-16.0, -28.0, 0.16), math.pi / 2, mats, col_bld)
    build_cafe("Bld_Willow_Cafe", (41.0, -18.0, 0.16), math.pi, mats, col_bld)
    build_supermarkt("Bld_Willow_Markt", (-28.0, 65.0, 0.16), 0.0, mats, col_bld)
    build_schule("Bld_Willow_Schule", (28.0, 65.0, 0.16), 0.0, mats, col_bld)
    build_buerogebaeude("Bld_Willow_Bank", (74.0, 24.0, 0.16), -math.pi / 2, mats, col_bld)
    build_tankstelle("Bld_Tankstelle", (74.0, -24.0, 0.16), -math.pi / 2, mats, col_bld)
    build_apartment_modern("Bld_Apartment_West", (-74.0, 24.0, 0.16), math.pi / 2, mats, col_bld)
    build_stadthaus("Bld_Stadthaus_West", (-74.0, -22.0, 0.16), math.pi / 2, mats, col_bld, wall_key="plaster_ochre")
    build_stadthaus("Bld_Stadthaus_South", (-28.0, -65.0, 0.16), math.pi, mats, col_bld, wall_key="plaster_terracotta")
    build_apartment_modern("Bld_Apartment_South", (28.0, -65.0, 0.16), math.pi, mats, col_bld)

    # Country-road / Suburban houses & Gas station along Landstrassen
    build_stadthaus("Bld_Country_House_W1", (-140.0, 12.0, 0.0), 0.0, mats, col_bld, wall_key="plaster_cream")
    build_stadthaus("Bld_Country_House_E1", (155.0, -12.0, 0.0), math.pi, mats, col_bld, wall_key="plaster_sage")
    build_cafe("Bld_Country_Inn_N1", (-12.0, 145.0, 0.0), -math.pi / 2, mats, col_bld)
    build_tankstelle("Bld_Country_Tank_S1", (16.0, -145.0, 0.0), math.pi / 2, mats, col_bld)

    place_all_vehicles(mats, col_veh)
    setup_lighting_and_world()

    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    print(f"Saved 12x Willow City to: {BLEND_PATH}")

    render_view("city_aerial_overview", (-145.0, -145.0, 110.0), (0.0, 0.0, 2.0), lens=26)
    render_view("city_main_boulevard", (-28.0, -6.5, 3.6), (16.0, 6.0, 3.0), lens=32)
    render_view("city_cars_closeup", (-18.0, -4.8, 1.7), (-14.0, -1.6, 0.75), lens=45)
    render_view("city_country_forest", (-165.0, -18.0, 14.0), (-115.0, 4.0, 2.0), lens=30)


if __name__ == "__main__":
    main()
