# Willow City - einmalige Einrichtung im Unreal Editor.
# Unreal startet diese Datei automatisch beim Oeffnen des Projekts (Content/Python/init_unreal.py).
# Sie importiert die Willow-Texturen, baut die Materialien und legt die Map L_WillowCity an.
# Alles, was schon existiert, wird uebersprungen. Danach tut die Datei nichts mehr.

import os
import unreal

ROOT = "/Game/WillowCity"
TEX_DIR = ROOT + "/Textures"
MAT_DIR = ROOT + "/Materials"
MAP_PATH = ROOT + "/Maps/L_WillowCity"
SURFACES = {
    # Name: Kachelgroesse in cm
    "Asphalt": 320.0,
    "Concrete": 260.0,
    "Paving": 100.0,
    "Brick": 90.0,
    "Plaster": 220.0,
    "Wood": 100.0,
    "Canvas": 120.0,
    "Metal": 110.0,
}

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("Willow City: " + msg)


def src_dir():
    return os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Textures")


# ----------------------------------------------------------------- Texturen
def import_textures():
    folder = src_dir()
    if not os.path.isdir(folder):
        log("Ordner mit Texturen fehlt: " + folder)
        return
    tasks = []
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".png"):
            continue
        name = os.path.splitext(f)[0]
        if eal.does_asset_exist(TEX_DIR + "/" + name):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(folder, f))
        t.set_editor_property("destination_path", TEX_DIR)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
    if not tasks:
        return
    tools.import_asset_tasks(tasks)
    for t in tasks:
        name = t.get_editor_property("destination_name")
        tex = eal.load_asset(TEX_DIR + "/" + name)
        if tex is None:
            continue
        # Retro-Look (PS1/PS2): kleine Texturen, pixelig (ohne Glaettung). Spart RAM, Speicher und GPU.
        tex.set_editor_property("max_texture_size", 128)
        tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        if name.endswith("_N"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif name.endswith("_R"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        eal.save_loaded_asset(tex)
    log("%d Texturen importiert" % len(tasks))


def tex(name):
    return eal.load_asset(TEX_DIR + "/" + name)


# ----------------------------------------------------------------- Materialien
def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def make_triplanar(name="M_WC_Triplanar", rough_out="R"):
    """Master-Material: Textur wird nach Weltkoordinaten projiziert (keine verzerrten Kacheln).
    rough_out "G" = Rauheit aus dem Gruen-Kanal (ORM-Texturen von Megascans/Fab)."""
    path = MAT_DIR + "/" + name
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())

    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1800, 0)
    tile = expr(mat, unreal.MaterialExpressionScalarParameter, -1800, 150)
    tile.set_editor_property("parameter_name", "TileSize")
    tile.set_editor_property("default_value", 200.0)
    div = expr(mat, unreal.MaterialExpressionDivide, -1600, 0)
    mel.connect_material_expressions(wp, "", div, "A")
    mel.connect_material_expressions(tile, "", div, "B")

    # UVs je Projektionsrichtung (X-Seiten: YZ, Y-Seiten: XZ, Boden/Decke: XY)
    uv = {}
    for i, (key, mask) in enumerate({"X": (False, True, True), "Y": (True, False, True), "Z": (True, True, False)}.items()):
        m = expr(mat, unreal.MaterialExpressionComponentMask, -1400, i * 400)
        m.set_editor_property("r", mask[0])
        m.set_editor_property("g", mask[1])
        m.set_editor_property("b", mask[2])
        m.set_editor_property("a", False)
        mel.connect_material_expressions(div, "", m, "")
        uv[key] = m

    # Gewichte aus der Flaechennormale
    nrm = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1800, 1300)
    ab = expr(mat, unreal.MaterialExpressionAbs, -1600, 1300)
    mel.connect_material_expressions(nrm, "", ab, "")
    pw = expr(mat, unreal.MaterialExpressionPower, -1400, 1300)
    pw.set_editor_property("const_exponent", 6.0)
    mel.connect_material_expressions(ab, "", pw, "Base")
    sm = expr(mat, unreal.MaterialExpressionComponentMask, -1200, 1500)
    for c in ("r", "g", "b"):
        sm.set_editor_property(c, True)
    sm.set_editor_property("a", False)
    mel.connect_material_expressions(pw, "", sm, "")
    # Summe der Gewichte, damit sie zusammen 1 ergeben
    dot = expr(mat, unreal.MaterialExpressionDotProduct, -1050, 1500)
    one = expr(mat, unreal.MaterialExpressionConstant3Vector, -1200, 1650)
    one.set_editor_property("constant", unreal.LinearColor(1, 1, 1, 1))
    mel.connect_material_expressions(sm, "", dot, "A")
    mel.connect_material_expressions(one, "", dot, "B")
    wn = expr(mat, unreal.MaterialExpressionDivide, -900, 1300)
    mel.connect_material_expressions(sm, "", wn, "A")
    mel.connect_material_expressions(dot, "", wn, "B")
    weight = {}
    for i, key in enumerate(("X", "Y", "Z")):
        w = expr(mat, unreal.MaterialExpressionComponentMask, -750, 1200 + i * 120)
        w.set_editor_property("r", key == "X")
        w.set_editor_property("g", key == "Y")
        w.set_editor_property("b", key == "Z")
        w.set_editor_property("a", False)
        mel.connect_material_expressions(wn, "", w, "")
        weight[key] = w

    def tri(param, default, sampler, out, y0):
        acc = None
        for i, key in enumerate(("X", "Y", "Z")):
            s = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1100, y0 + i * 260)
            s.set_editor_property("parameter_name", param)
            s.set_editor_property("sampler_type", sampler)
            s.set_editor_property("texture", default)
            mel.connect_material_expressions(uv[key], "", s, "UVs")
            mul = expr(mat, unreal.MaterialExpressionMultiply, -600, y0 + i * 260)
            mel.connect_material_expressions(s, out, mul, "A")
            mel.connect_material_expressions(weight[key], "", mul, "B")
            if acc is None:
                acc = mul
            else:
                add = expr(mat, unreal.MaterialExpressionAdd, -400, y0 + i * 260)
                mel.connect_material_expressions(acc, "", add, "A")
                mel.connect_material_expressions(mul, "", add, "B")
                acc = add
        return acc

    base = tri("BaseColor", tex("T_Asphalt_BC"), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "RGB", -1400)
    rough = tri("Roughness", tex("T_Asphalt_R"), unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, rough_out, -500)
    normal = tri("Normal", tex("T_Asphalt_N"), unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, "RGB", 400)

    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -400, -1600)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    tint3 = expr(mat, unreal.MaterialExpressionComponentMask, -250, -1600)
    for c in ("r", "g", "b"):
        tint3.set_editor_property(c, True)
    tint3.set_editor_property("a", False)
    mel.connect_material_expressions(tint, "", tint3, "")
    bc = expr(mat, unreal.MaterialExpressionMultiply, -150, -1400)
    mel.connect_material_expressions(base, "", bc, "A")
    mel.connect_material_expressions(tint3, "", bc, "B")
    mel.connect_material_property(bc, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rs = expr(mat, unreal.MaterialExpressionScalarParameter, -400, -300)
    rs.set_editor_property("parameter_name", "RoughnessScale")
    rs.set_editor_property("default_value", 1.0)
    rm = expr(mat, unreal.MaterialExpressionMultiply, -150, -500)
    mel.connect_material_expressions(rough, "", rm, "A")
    mel.connect_material_expressions(rs, "", rm, "B")
    mel.connect_material_property(rm, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    met = expr(mat, unreal.MaterialExpressionScalarParameter, -400, 1400)
    met.set_editor_property("parameter_name", "Metallic")
    met.set_editor_property("default_value", 0.0)
    mel.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)

    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(mat)
    eal.save_asset(path)
    log(name + " erstellt")
    return mat


def make_solid():
    """Einfarbiges Material fuer Glas, Lampen, Seile, Autos usw."""
    path = MAT_DIR + "/M_WC_Solid"
    if eal.does_asset_exist(path):
        return
    mat = tools.create_asset("M_WC_Solid", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())

    def vparam(name, default, x, y):
        p = expr(mat, unreal.MaterialExpressionVectorParameter, x, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        m = expr(mat, unreal.MaterialExpressionComponentMask, x + 200, y)
        for c in ("r", "g", "b"):
            m.set_editor_property(c, True)
        m.set_editor_property("a", False)
        mel.connect_material_expressions(p, "", m, "")
        return m

    def sparam(name, default, x, y):
        p = expr(mat, unreal.MaterialExpressionScalarParameter, x, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        return p

    col = vparam("Color", unreal.LinearColor(0.5, 0.5, 0.5, 1), -600, -200)
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(sparam("Roughness", 0.5, -600, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(sparam("Metallic", 0.0, -600, 100), "", unreal.MaterialProperty.MP_METALLIC)
    em = vparam("Emissive", unreal.LinearColor(0, 0, 0, 1), -600, 250)
    es = sparam("EmissiveStrength", 0.0, -600, 400)
    mul = expr(mat, unreal.MaterialExpressionMultiply, -250, 300)
    mel.connect_material_expressions(em, "", mul, "A")
    mel.connect_material_expressions(es, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(mat)
    eal.save_asset(path)
    log("M_WC_Solid erstellt")


def make_instances(master):
    for name, tile in SURFACES.items():
        path = "%s/MI_WC_%s" % (MAT_DIR, name)
        if eal.does_asset_exist(path):
            continue
        mi = tools.create_asset("MI_WC_" + name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex("T_%s_BC" % name))
        mel.set_material_instance_texture_parameter_value(mi, "Roughness", tex("T_%s_R" % name))
        mel.set_material_instance_texture_parameter_value(mi, "Normal", tex("T_%s_N" % name))
        mel.set_material_instance_scalar_parameter_value(mi, "TileSize", tile)
        if name == "Metal":
            mel.set_material_instance_scalar_parameter_value(mi, "Metallic", 0.85)
        eal.save_asset(path)
    log("Material-Instanzen fertig")


# ----------------------------------------------------------------- Map
def make_map():
    if eal.does_asset_exist(MAP_PATH):
        return
    world_class = unreal.load_class(None, "/Script/Willow_City.WCWorld")
    if world_class is None:
        log("C++-Klasse WCWorld nicht gefunden - bitte das Projekt zuerst kompilieren.")
        return
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.new_level(MAP_PATH):
        log("Konnte die Map nicht anlegen.")
        return
    eas.spawn_actor_from_class(world_class, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-200, 950, 115), unreal.Rotator(0, 0, 15))
    les.save_current_level()
    log("Map %s angelegt. Druecke Play!" % MAP_PATH)


# ----------------------------------------------------------------- Fahrzeuge (Polizeiauto aus Fab, Retro-Texturen)
VEH_DIR = ROOT + "/Vehicles"
VEH_SLOTS = {
    # Materialslot: (Textur oder None, Farbe/Tint, Rauheit, Metall, Leuchtstaerke)
    "body": ("T_Crown_Vic_Body_Color", (1, 1, 1), 0.35, 0.3, 0.0),
    "glass": (None, (0.015, 0.018, 0.022), 0.05, 0.6, 0.0),
    "wheel": ("T_Crown_Vic_Wheel_Color", (1, 1, 1), 0.8, 0.2, 0.0),
    "brake": (None, (0.2, 0.2, 0.2), 0.5, 0.8, 0.0),
    "interior": ("T_Crown_Vic_interior_color", (0.6, 0.6, 0.6), 0.9, 0.0, 0.0),
    "roof light bar": ("T_crown_vic_roof_light_color", (1, 1, 1), 0.3, 0.2, 0.0),
    "roof lights": (None, (0.25, 0.04, 0.04), 0.2, 0.0, 0.0),
}


def make_textured():
    path = MAT_DIR + "/M_WC_Textured"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    mat = tools.create_asset("M_WC_Textured", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    t = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -200)
    t.set_editor_property("parameter_name", "BaseColor")
    t.set_editor_property("texture", eal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 50)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = expr(mat, unreal.MaterialExpressionMultiply, -400, -100)
    mel.connect_material_expressions(t, "RGB", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for name, default, prop, y in (("Roughness", 0.5, unreal.MaterialProperty.MP_ROUGHNESS, 200), ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC, 300)):
        p = expr(mat, unreal.MaterialExpressionScalarParameter, -700, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        mel.connect_material_property(p, "", prop)
    es = expr(mat, unreal.MaterialExpressionScalarParameter, -700, 420)
    es.set_editor_property("parameter_name", "EmissiveStrength")
    es.set_editor_property("default_value", 0.0)
    em = expr(mat, unreal.MaterialExpressionMultiply, -300, 380)
    mel.connect_material_expressions(mul, "", em, "A")
    mel.connect_material_expressions(es, "", em, "B")
    mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(path)
    log("M_WC_Textured erstellt")
    return mat


def import_vehicles():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Vehicles")
    fbx = os.path.join(folder, "SM_PoliceCar.fbx")
    if not os.path.isfile(fbx) or eal.does_asset_exist(VEH_DIR + "/SM_PoliceCar"):
        return
    # Texturen (schon auf 256 px verkleinert), pixelig
    tasks = []
    for f in sorted(os.listdir(folder)):
        if f.lower().endswith(".png"):
            t = unreal.AssetImportTask()
            t.set_editor_property("filename", os.path.join(folder, f))
            t.set_editor_property("destination_path", VEH_DIR)
            t.set_editor_property("automated", True)
            t.set_editor_property("replace_existing", True)
            t.set_editor_property("save", False)
            tasks.append(t)
    tools.import_asset_tasks(tasks)
    for t in tasks:
        for p in t.get_editor_property("imported_object_paths"):
            tex = eal.load_asset(p)
            if tex:
                tex.set_editor_property("max_texture_size", 256)
                tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
                eal.save_loaded_asset(tex)
    # Modell
    opts = unreal.FbxImportUI()
    opts.set_editor_property("import_mesh", True)
    opts.set_editor_property("import_materials", False)
    opts.set_editor_property("import_textures", False)
    opts.set_editor_property("import_as_skeletal", False)
    opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = opts.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", fbx)
    t.set_editor_property("destination_path", VEH_DIR)
    t.set_editor_property("destination_name", "SM_PoliceCar")
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    t.set_editor_property("options", opts)
    tools.import_asset_tasks([t])
    mesh = eal.load_asset(VEH_DIR + "/SM_PoliceCar")
    if mesh is None:
        log("Polizeiauto konnte nicht importiert werden")
        return
    master = make_textured()
    mats = mesh.get_editor_property("static_materials")
    for i, sm_ in enumerate(mats):
        slot = str(sm_.get_editor_property("material_slot_name"))
        key = next((k for k in VEH_SLOTS if k.replace(" ", "_").lower() == slot.lower() or k.lower() == slot.lower()), None)
        texname, col, rough, metal, emis = VEH_SLOTS.get(key, (None, (0.3, 0.3, 0.3), 0.5, 0.0, 0.0))
        name = "MI_Police_" + (key or slot).replace(" ", "_")
        mi = tools.create_asset(name, VEH_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        if texname:
            mel.set_material_instance_texture_parameter_value(mi, "BaseColor", eal.load_asset(VEH_DIR + "/" + texname))
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(col[0], col[1], col[2], 1))
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
        mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", emis)
        eal.save_asset(VEH_DIR + "/" + name)
        mesh.set_material(i, mi)
    eal.save_asset(VEH_DIR + "/SM_PoliceCar")
    log("Polizeiauto importiert (%d Materialslots)" % len(mats))


# ----------------------------------------------------------------- Waffen (Schrotflinte aus Fab, Retro-Textur)
WPN_DIR = ROOT + "/Weapons"


def import_weapons():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Weapons")
    if not os.path.isdir(folder) or eal.does_asset_exist(WPN_DIR + "/SM_Shotgun"):
        return
    tex_path = os.path.join(folder, "T_Shotgun_Albedo.png")
    if os.path.isfile(tex_path):
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", tex_path)
        t.set_editor_property("destination_path", WPN_DIR)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tools.import_asset_tasks([t])
        tex = eal.load_asset(WPN_DIR + "/T_Shotgun_Albedo")
        if tex:
            tex.set_editor_property("max_texture_size", 256)
            tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
            eal.save_loaded_asset(tex)
    master = make_textured()
    mi_path = WPN_DIR + "/MI_Shotgun"
    if not eal.does_asset_exist(mi_path):
        mi = tools.create_asset("MI_Shotgun", WPN_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        tex = eal.load_asset(WPN_DIR + "/T_Shotgun_Albedo")
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex)
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", 0.55)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", 0.35)
        eal.save_asset(mi_path)
    mi = eal.load_asset(mi_path)
    for name in ("SM_Shotgun", "SM_Shotgun_Pump"):
        fbx = os.path.join(folder, name + ".fbx")
        if not os.path.isfile(fbx):
            continue
        opts = unreal.FbxImportUI()
        opts.set_editor_property("import_mesh", True)
        opts.set_editor_property("import_materials", False)
        opts.set_editor_property("import_textures", False)
        opts.set_editor_property("import_as_skeletal", False)
        opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        sm = opts.get_editor_property("static_mesh_import_data")
        sm.set_editor_property("combine_meshes", True)
        sm.set_editor_property("auto_generate_collision", False)
        sm.set_editor_property("generate_lightmap_u_vs", False)
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", fbx)
        t.set_editor_property("destination_path", WPN_DIR)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        t.set_editor_property("options", opts)
        tools.import_asset_tasks([t])
        mesh = eal.load_asset(WPN_DIR + "/" + name)
        if mesh and mi:
            for i in range(len(mesh.get_editor_property("static_materials"))):
                mesh.set_material(i, mi)
            eal.save_asset(WPN_DIR + "/" + name)
    log("Schrotflinte importiert")


def import_m4():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Weapons")
    fbx = os.path.join(folder, "SM_M4.fbx")
    if not os.path.isfile(fbx) or eal.does_asset_exist(WPN_DIR + "/SM_M4"):
        return
    master = make_textured()
    mis = {}
    for slot, tname, rough, metal in (("m4", "T_m4_Base_color", 0.5, 0.5), ("scope", "T_scope_Base_color", 0.4, 0.5)):
        tp = os.path.join(folder, tname + ".png")
        if os.path.isfile(tp):
            t = unreal.AssetImportTask()
            t.set_editor_property("filename", tp)
            t.set_editor_property("destination_path", WPN_DIR)
            t.set_editor_property("automated", True)
            t.set_editor_property("replace_existing", True)
            t.set_editor_property("save", False)
            tools.import_asset_tasks([t])
            tex = eal.load_asset(WPN_DIR + "/" + tname)
            if tex:
                tex.set_editor_property("max_texture_size", 256)
                tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
                eal.save_loaded_asset(tex)
        mi = tools.create_asset("MI_M4_" + slot, WPN_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        tex = eal.load_asset(WPN_DIR + "/" + tname)
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex)
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
        eal.save_asset(WPN_DIR + "/MI_M4_" + slot)
        mis[slot] = mi
    opts = unreal.FbxImportUI()
    opts.set_editor_property("import_mesh", True)
    opts.set_editor_property("import_materials", False)
    opts.set_editor_property("import_textures", False)
    opts.set_editor_property("import_as_skeletal", False)
    opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = opts.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", fbx)
    t.set_editor_property("destination_path", WPN_DIR)
    t.set_editor_property("destination_name", "SM_M4")
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    t.set_editor_property("options", opts)
    tools.import_asset_tasks([t])
    mesh = eal.load_asset(WPN_DIR + "/SM_M4")
    if mesh:
        for i, m in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(m.get_editor_property("material_slot_name")).lower()
            mesh.set_material(i, mis.get("scope" if "scope" in slot else "m4"))
        eal.save_asset(WPN_DIR + "/SM_M4")
    log("M4 importiert")


# ----------------------------------------------------------------- weitere Waffen (Fab, per Blender in Retro-Form exportiert)
def import_extra_weapons():
    D = WPN_DIR
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Weapons")
    master = eal.load_asset(MAT_DIR + "/M_WC_Textured")
    if master is None or not os.path.isdir(folder):
        return
    for name in ("SM_Tommy", "SM_AK47", "SM_AR70", "SM_M1911", "SM_PolicePistol", "SM_MakarovPM"):
        if eal.does_asset_exist(D + "/" + name):
            continue
        tex = None
        tp = os.path.join(folder, name + "_BC.png")
        if os.path.isfile(tp):
            t = unreal.AssetImportTask()
            for k, v in (("filename", tp), ("destination_path", D), ("destination_name", "T_" + name[3:] + "_BC"), ("automated", True), ("replace_existing", True), ("save", False)):
                t.set_editor_property(k, v)
            tools.import_asset_tasks([t])
            tex = eal.load_asset(D + "/T_" + name[3:] + "_BC")
            if tex:
                tex.set_editor_property("max_texture_size", 256)
                tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
                eal.save_loaded_asset(tex)
        mi = tools.create_asset("MI_" + name[3:], D, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex)
        else:
            mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(0.06, 0.06, 0.065, 1))
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", 0.5)
        mel.set_material_instance_scalar_parameter_value(mi, "Metallic", 0.5)
        eal.save_asset(D + "/MI_" + name[3:])
        opts = unreal.FbxImportUI()
        opts.set_editor_property("import_mesh", True); opts.set_editor_property("import_materials", False); opts.set_editor_property("import_textures", False)
        opts.set_editor_property("import_as_skeletal", False); opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        sm = opts.get_editor_property("static_mesh_import_data")
        sm.set_editor_property("combine_meshes", True); sm.set_editor_property("auto_generate_collision", False); sm.set_editor_property("generate_lightmap_u_vs", False)
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(folder, name + ".fbx")), ("destination_path", D), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False), ("options", opts)):
            t.set_editor_property(k, v)
        tools.import_asset_tasks([t])
        mesh = eal.load_asset(D + "/" + name)
        if mesh:
            for i in range(len(mesh.get_editor_property("static_materials"))):
                mesh.set_material(i, mi)
            eal.save_asset(D + "/" + name)
            log("importiert: %s" % name); print("WC_IMPORTED", name, "tex" if tex else "notex")


# ----------------------------------------------------------------- Bueromoebel (Enes' buero_assets.blend)
OFF_DIR = ROOT + "/Office"


def import_office():
    import json
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Office")
    if not os.path.isdir(folder):
        return
    solid = eal.load_asset(MAT_DIR + "/M_WC_Solid")
    try:
        mats = json.load(open(os.path.join(folder, "materials.json")))
    except Exception:
        mats = {}
    mi_cache = {}

    def mi_for(slot):
        key = next((k for k in mats if k.lower() == slot.lower()), None)
        name = "MI_" + (key or slot)
        path = OFF_DIR + "/" + name
        if path in mi_cache:
            return mi_cache[path]
        if eal.does_asset_exist(path):
            mi = eal.load_asset(path)
        else:
            m = mats.get(key, dict(color=[0.3, 0.3, 0.3], rough=0.5, metal=0.0, emis=[0, 0, 0], es=0.0))
            mi = tools.create_asset(name, OFF_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, solid)
            c = m["color"]
            mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(c[0], c[1], c[2], 1))
            mel.set_material_instance_scalar_parameter_value(mi, "Roughness", m["rough"])
            mel.set_material_instance_scalar_parameter_value(mi, "Metallic", m["metal"])
            if m.get("es", 0) > 0:
                e = m["emis"]
                mel.set_material_instance_vector_parameter_value(mi, "Emissive", unreal.LinearColor(e[0], e[1], e[2], 1))
                mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", m["es"] * 2.0)
            eal.save_asset(path)
        mi_cache[path] = mi
        return mi

    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".fbx") or f.startswith("._"):
            continue
        name = f[:-4]
        if eal.does_asset_exist(OFF_DIR + "/" + name):
            continue
        opts = unreal.FbxImportUI()
        opts.set_editor_property("import_mesh", True); opts.set_editor_property("import_materials", False); opts.set_editor_property("import_textures", False)
        opts.set_editor_property("import_as_skeletal", False); opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        sm = opts.get_editor_property("static_mesh_import_data")
        sm.set_editor_property("combine_meshes", True); sm.set_editor_property("auto_generate_collision", False); sm.set_editor_property("generate_lightmap_u_vs", False)
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(folder, f)), ("destination_path", OFF_DIR), ("destination_name", name), ("automated", True), ("replace_existing", True), ("save", False), ("options", opts)):
            t.set_editor_property(k, v)
        tools.import_asset_tasks([t])
        mesh = eal.load_asset(OFF_DIR + "/" + name)
        if mesh is None:
            log("Buero: %s nicht importiert" % name)
            continue
        for i, sm_ in enumerate(mesh.get_editor_property("static_materials")):
            mesh.set_material(i, mi_for(str(sm_.get_editor_property("material_slot_name"))))
        eal.save_asset(OFF_DIR + "/" + name)
        bb = mesh.get_bounding_box()
        log("Buero importiert: %s  min %s  max %s" % (name, bb.min, bb.max))


# ----------------------------------------------------------------- Gebaeude aus "Willow City Gemini" (Palette + Glas + Leuchten)
def _ism(path):
    """Material auch fuer gebuendelte Modelle (Instanzen) freigeben, sonst zeigt Unreal sie grau."""
    m = eal.load_asset(path)
    if not m.get_editor_property("used_with_instanced_static_meshes"):
        m.set_editor_property("used_with_instanced_static_meshes", True); mel.recompile_material(m); eal.save_asset(path, only_if_is_dirty=False); unreal.log_warning("WC_ISM frei: " + path)
    return m


def make_flat():
    """Enes' Farben genau wie in Blender: Farbe, Rauheit, Metall und Leuchten je Material aus zwei kleinen Paletten."""
    path = MAT_DIR + "/M_WC_Flat"
    if eal.does_asset_exist(path): return _ism(path)
    m = tools.create_asset("M_WC_Flat", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()); C = mel.connect_material_expressions; white = eal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    c = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, -200); c.set_editor_property("parameter_name", "BaseColor"); c.set_editor_property("texture", white)
    o = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 200); o.set_editor_property("parameter_name", "ORM"); o.set_editor_property("texture", eal.load_asset(ROOT + "/City/T_City_ORM")); o.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_property(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR); mel.connect_material_property(o, "R", unreal.MaterialProperty.MP_ROUGHNESS); mel.connect_material_property(o, "G", unreal.MaterialProperty.MP_METALLIC)
    k = expr(m, unreal.MaterialExpressionMultiply, -400, 300); k.set_editor_property("const_b", 8.0); C(o, "B", k, "A"); e = expr(m, unreal.MaterialExpressionMultiply, -200, 300); C(c, "RGB", e, "A"); C(k, "", e, "B"); mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m); eal.save_asset(path); return m


def make_pbr():
    path = MAT_DIR + "/M_WC_PBR"
    if eal.does_asset_exist(path): return _ism(path)
    m = tools.create_asset("M_WC_PBR", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()); d = ROOT + "/Ammo/"
    for n, f, pr, out, st in (("BaseColor", "T_Ammo_Shell", unreal.MaterialProperty.MP_BASE_COLOR, "RGB", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR), ("Normal", "T_Ammo_Shell_N", unreal.MaterialProperty.MP_NORMAL, "RGB", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL), ("Roughness", "T_Ammo_Shell_R", unreal.MaterialProperty.MP_ROUGHNESS, "R", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ("Metallic", "T_Ammo_Shell_M", unreal.MaterialProperty.MP_METALLIC, "R", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)):
        e = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0); e.set_editor_property("parameter_name", n); e.set_editor_property("texture", eal.load_asset(d + f)); e.set_editor_property("sampler_type", st); mel.connect_material_property(e, out, pr)
    mel.recompile_material(m); eal.save_asset(path); return m


def _fbx(folder, f, d, n):
    o = unreal.FbxImportUI()
    for a, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)): o.set_editor_property(a, v)
    sm = o.get_editor_property("static_mesh_import_data")
    for a, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)): sm.set_editor_property(a, v)
    return _imp(folder, f, d, n, o)


def _imp(folder, f, d, n, opts=None):
    t = unreal.AssetImportTask()
    for k, v in (("filename", os.path.join(folder, f)), ("destination_path", d), ("destination_name", n), ("automated", True), ("replace_existing", True), ("save", False)): t.set_editor_property(k, v)
    if opts: t.set_editor_property("options", opts)
    tools.import_asset_tasks([t]); return eal.load_asset(d + "/" + n)


def _mi(d, n, parent, tex=None, **sc):
    mi = eal.load_asset(d + "/" + n) if eal.does_asset_exist(d + "/" + n) else tools.create_asset(n, d, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    for k, v in (tex or {}).items(): mel.set_material_instance_texture_parameter_value(mi, k, v)
    for k, v in sc.items(): mel.set_material_instance_scalar_parameter_value(mi, k, v)
    eal.save_loaded_asset(mi); return mi


def import_ammo():
    """Enes' Munition original (Geometrie und Texturen unveraendert)."""
    d = ROOT + "/Ammo"; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Ammo")
    if not os.path.isdir(folder) or (eal.does_asset_exist(d + "/SM_Ammo_OldBox") and "Ammo" not in os.environ.get("WC_REIMPORT", "").split(",")): return
    tx = {}
    for n in ("OldBox", "BulletBox", "Shell", "Shell_N", "Shell_R", "Shell_M", "Luger"):
        t = _imp(folder, "T_Ammo_%s.png" % n, d, "T_Ammo_" + n); t.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST if n == "Luger" else unreal.TextureFilter.TF_DEFAULT); t.set_editor_property("max_texture_size", 0)
        if n.endswith("_N"): t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property("srgb", False)
        elif n.endswith(("_R", "_M")): t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON); t.set_editor_property("srgb", False)
        eal.save_loaded_asset(t); tx[n] = t
    mats = {"oldbox": _mi(d, "MI_Ammo_OldBox", make_textured(), {"BaseColor": tx["OldBox"]}, Roughness=.6), "bulletbox": _mi(d, "MI_Ammo_BulletBox", make_textured(), {"BaseColor": tx["BulletBox"]}, Roughness=.5), "luger": _mi(d, "MI_Ammo_Luger", make_textured(), {"BaseColor": tx["Luger"]}, Roughness=.35, Metallic=.8), "shell": _mi(d, "MI_Ammo_ShellPBR", make_pbr())}
    for k in ("OldBox", "BulletBox", "Shell", "Luger"):
        m = _fbx(folder, "SM_Ammo_%s.fbx" % k, d, "SM_Ammo_" + k); m.set_material(0, mats[k.lower()]); eal.save_asset(d + "/SM_Ammo_" + k, only_if_is_dirty=False); unreal.log_warning("WC_AMMO %s Dreiecke=%d" % (k, m.get_num_triangles(0)))


def make_flat_glass():
    """Durchsichtige Teile in Enes' Farbe und Durchsichtigkeit (Alpha der Farbpalette)."""
    path = MAT_DIR + "/M_WC_FlatGlass"
    if eal.does_asset_exist(path): return _ism(path)
    m = tools.create_asset("M_WC_FlatGlass", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property("two_sided", True)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    c = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, -200); c.set_editor_property("parameter_name", "BaseColor"); c.set_editor_property("texture", eal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    mel.connect_material_property(c, "RGB", unreal.MaterialProperty.MP_BASE_COLOR); mel.connect_material_property(c, "A", unreal.MaterialProperty.MP_OPACITY)
    r = expr(m, unreal.MaterialExpressionConstant, -400, 100); r.set_editor_property("r", .25); mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS); mel.recompile_material(m); eal.save_asset(path); return m


def make_flat_retro():
    """Wie M_WC_Flat (Enes' Farben), dazu das pixelige Muster aus dem Spiel-Atlas, aufgelegt ueber die Weltposition: keine Aenderung an Form oder UVs."""
    path = MAT_DIR + "/M_WC_FlatRetro"
    if eal.does_asset_exist(path) and not os.environ.get("WC_REMAKE_RETRO"): return _ism(path)
    if eal.does_asset_exist(path): m = eal.load_asset(path); mel.delete_all_material_expressions(m)
    else: m = tools.create_asset("M_WC_FlatRetro", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    P = unreal.MaterialProperty; C = mel.connect_material_expressions; at = eal.load_asset(TEX_DIR + "/T_House_Atlas"); white = eal.load_asset("/Engine/EngineResources/WhiteSquareTexture"); LC = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    E = lambda c, x, y, **kw: (lambda e: ([e.set_editor_property(k, v) for k, v in kw.items()], e)[1])(expr(m, getattr(unreal, "MaterialExpression" + c), x, y))
    def op(c, a, b, x, y, **kw):
        e = E(c, x, y, **kw); C(a, "", e, "A")
        if b is not None: C(b, "", e, "B")
        return e
    def mask(src, x, y, pin="", **ch):
        e = E("ComponentMask", x, y, r=ch.get("r", False), g=ch.get("g", False), b=ch.get("b", False), a=False); C(src, pin, e, ""); return e
    pal = E("TextureSampleParameter2D", -1400, -500, parameter_name="BaseColor", texture=white); orm = E("TextureSampleParameter2D", -1400, -250, parameter_name="ORM", texture=eal.load_asset(ROOT + "/City/T_City_ORM"), sampler_type=LC)
    til = E("TextureSampleParameter2D", -2600, 300, parameter_name="Tile", texture=eal.load_asset(ROOT + "/CityHouses/T_CityHouses_Tile"), sampler_type=LC)
    wp = op("Multiply", E("WorldPosition", -3000, 0), None, -2850, 0, const_b=0.01); n = E("Abs", -2850, 150); C(E("VertexNormalWS", -3000, 150), "", n, "")
    nx, ny, nz = mask(n, -2700, 120, r=True), mask(n, -2700, 170, g=True), mask(n, -2700, 220, b=True)
    xy = mask(wp, -2700, -120, r=True, g=True); xo, yo, zo = mask(wp, -2700, -60, r=True), mask(wp, -2700, 0, g=True), mask(wp, -2700, 60, b=True); zm = op("Multiply", zo, None, -2560, 60, const_b=-1.0)
    xz = E("AppendVector", -2420, -20); C(xo, "", xz, "A"); C(zm, "", xz, "B"); yz = E("AppendVector", -2420, 60); C(yo, "", yz, "A"); C(zm, "", yz, "B")
    side = E("If", -2260, 60); C(nx, "", side, "A"); C(ny, "", side, "B"); C(yz, "", side, "A > B"); C(xz, "", side, "A == B"); C(xz, "", side, "A < B")
    uv = E("If", -2100, 0, const_b=0.6); C(nz, "", uv, "A"); C(xy, "", uv, "A > B"); C(xy, "", uv, "A == B"); C(side, "", uv, "A < B")
    fq = op("Multiply", mask(til, -2400, 420, "RGB", b=True), None, -2260, 420, const_b=2.0); tuv = op("Multiply", uv, fq, -1950, 100)
    cu = E("Round", -2260, 520); C(op("Multiply", mask(til, -2400, 520, "RGB", r=True), None, -2330, 520, const_b=3.1875), "", cu, ""); cv = E("Round", -2260, 600); C(op("Multiply", mask(til, -2400, 600, "RGB", g=True), None, -2330, 600, const_b=1.275), "", cv, "")
    cell = E("AppendVector", -2100, 560); C(op("Multiply", cu, None, -2190, 520, const_b=0.25), "", cell, "A"); C(op("Multiply", cv, None, -2190, 600, const_b=0.5), "", cell, "B")
    size = E("Constant2Vector", -1950, 250, r=0.2495, g=0.499)
    def sample(coord, c, y):
        fr = E("Frac", -1800, y); C(coord, "", fr, ""); ad = op("Add", op("Multiply", fr, size, -1650, y), c, -1500, y); t = E("TextureSample", -1350, y, texture=at, sampler_type=LC); C(ad, "", t, "UVs"); r = E("Multiply", -1150, y, const_b=2.0); C(t, "R", r, "A"); return r
    d1 = sample(tuv, cell, 100); d2 = sample(op("Multiply", uv, None, -1950, 420, const_b=0.085), E("Constant2Vector", -1650, 520, r=0.25, g=0.0), 400)
    gr = E("LinearInterpolate", -950, 400, const_a=1.0); C(d2, "", gr, "B"); C(E("ScalarParameter", -1150, 560, parameter_name="Grime", default_value=0.45), "", gr, "Alpha"); det = op("Multiply", d1, gr, -800, 200)
    # in der Ferne ausblenden (kein Flimmern), Leuchten und Bildschirme ohne Muster
    sat = E("Saturate", -1000, 800); pd = E("PixelDepth", -1500, 800)
    sub = E("Subtract", -1300, 950, const_a=7000.0); C(pd, "", sub, "B"); dv = E("Divide", -1150, 950, const_b=4500.0); C(sub, "", dv, "A"); C(dv, "", sat, "")
    al = E("Multiply", -850, 800); C(sat, "", al, "A"); C(til, "A", al, "B"); mix = E("LinearInterpolate", -600, 200, const_a=1.0); C(det, "", mix, "B"); C(al, "", mix, "Alpha")
    out = E("Multiply", -400, -300); C(pal, "RGB", out, "A"); C(mix, "", out, "B"); mel.connect_material_property(out, "", P.MP_BASE_COLOR)
    rg = E("Max", -500, 0, const_b=0.55); C(orm, "R", rg, "A"); mel.connect_material_property(rg, "", P.MP_ROUGHNESS); mel.connect_material_property(orm, "G", P.MP_METALLIC); mel.connect_material_property(E("Constant", -400, 120, r=0.3), "", P.MP_SPECULAR)
    k = E("Multiply", -800, -50, const_b=8.0); C(orm, "B", k, "A"); e = E("Multiply", -650, -50); C(pal, "RGB", e, "A"); C(k, "", e, "B"); gl = op("Multiply", e, E("ScalarParameter", -650, 60, parameter_name="Glow", default_value=1.0), -500, -80); mel.connect_material_property(gl, "", P.MP_EMISSIVE_COLOR)
    m.set_editor_property("used_with_instanced_static_meshes", True); mel.recompile_material(m); eal.save_asset(path, only_if_is_dirty=False); unreal.log_warning("WC_RETRO Material gebaut"); return m


def retro_city():
    """Retro-Look auf die ganze Stadt: nur das Material wechselt, alle Teile bleiben wie sie sind."""
    d = ROOT + "/CityHouses"; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "CityHouses")
    if not eal.does_asset_exist(d + "/MI_CityHouses_Flat") or not os.path.isfile(os.path.join(folder, "T_City_Tile.png")): return
    if not eal.does_asset_exist(d + "/T_CityHouses_Tile") or "Retro" in os.environ.get("WC_REIMPORT", "").split(","):
        t = _imp(folder, "T_City_Tile.png", d, "T_CityHouses_Tile")
        for k, v in (("filter", unreal.TextureFilter.TF_NEAREST), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON), ("srgb", False)): t.set_editor_property(k, v)
        eal.save_loaded_asset(t); m = make_flat_retro(); tx = {"Tile": t}
        _mi(d, "MI_CityHouses_Flat", m, {"BaseColor": eal.load_asset(d + "/T_CityHouses_Color"), "ORM": eal.load_asset(d + "/T_CityHouses_ORM"), "Tile": t})
        if eal.does_asset_exist(ROOT + "/City/MI_City_Flat"): _mi(ROOT + "/City", "MI_City_Flat", m, {"BaseColor": eal.load_asset(ROOT + "/City/T_City_Color"), "ORM": eal.load_asset(ROOT + "/City/T_City_ORM"), "Tile": t})
        unreal.log_warning("WC_RETRO Stadt")


def import_flat(key, probe, force=False):
    """Teile aus einer von Enes' Blender-Dateien unveraendert: Farben, Rauheit, Metall, Leuchten und Glas wie dort."""
    d = ROOT + "/" + key; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", key)
    if not os.path.isdir(folder) or (not force and eal.does_asset_exist(d + "/" + probe) and key not in os.environ.get("WC_REIMPORT", "").split(",")): return
    tx = {}
    for n in ("Color", "ORM"):
        t = _imp(folder, "T_City_%s.png" % n, d, "T_%s_%s" % (key, n))
        for k, v in (("filter", unreal.TextureFilter.TF_NEAREST), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)): t.set_editor_property(k, v)
        t.set_editor_property("srgb", n == "Color"); eal.save_loaded_asset(t); tx[n] = t
    flat = _mi(d, "MI_%s_Flat" % key, make_flat(), {"BaseColor": tx["Color"], "ORM": tx["ORM"]}); glass = _mi(d, "MI_%s_Glass" % key, make_flat_glass(), {"BaseColor": tx["Color"]}); cnt = 0
    for f in sorted(os.listdir(folder)):
        if not f.endswith(".fbx") or f.startswith("._"): continue
        m = _fbx(folder, f, d, f[:-4])
        for i, x in enumerate(m.get_editor_property("static_materials")): m.set_material(i, glass if str(x.get_editor_property("material_slot_name")).lower() == "glass" else flat)
        bs = m.get_editor_property("body_setup")
        if bs and key in ("CityHouses", "Land") and not f.startswith("SM_Infra_Marks") and not f.startswith("SM_Land_W_") and f not in ("SM_Land_K_Mais.fbx", "SM_Land_K_Busch.fbx", "SM_Land_K_BuschG.fbx"): bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_asset(d + "/" + f[:-4], only_if_is_dirty=False); cnt += 1
    unreal.log_warning("WC_FLAT %s: %d Teile" % (key, cnt))


def make_day():
    """Tag-Nacht: Himmelskuppel (Verlauf, Sonne) und ein Schalter fuers Leuchten der Lampen, Scheinwerfer und Fenster. Farben und Formen bleiben wie sie sind."""
    P = unreal.MaterialProperty; C = mel.connect_material_expressions
    m = eal.load_asset(MAT_DIR + "/M_WC_Flat")
    if "Glow" not in [str(x) for x in mel.get_scalar_parameter_names(m)]:
        n = mel.get_material_property_input_node(m, P.MP_EMISSIVE_COLOR); g = expr(m, unreal.MaterialExpressionScalarParameter, -200, 450); g.set_editor_property("parameter_name", "Glow"); g.set_editor_property("default_value", 1.0)
        k = expr(m, unreal.MaterialExpressionMultiply, -50, 300); C(n, "", k, "A"); C(g, "", k, "B"); mel.connect_material_property(k, "", P.MP_EMISSIVE_COLOR); mel.recompile_material(m); eal.save_asset(MAT_DIR + "/M_WC_Flat", only_if_is_dirty=False); unreal.log_warning("WC_TAG Flat: Glow")
    m = eal.load_asset(MAT_DIR + "/M_WC_FlatGlass")
    if "Glow" not in [str(x) for x in mel.get_scalar_parameter_names(m)]:
        g = expr(m, unreal.MaterialExpressionScalarParameter, -400, 450); g.set_editor_property("parameter_name", "Glow"); g.set_editor_property("default_value", 0.0)
        c = expr(m, unreal.MaterialExpressionConstant3Vector, -400, 300); c.set_editor_property("constant", unreal.LinearColor(1.0, 0.66, 0.34, 1))
        k = expr(m, unreal.MaterialExpressionMultiply, -150, 300); C(c, "", k, "A"); C(g, "", k, "B"); mel.connect_material_property(k, "", P.MP_EMISSIVE_COLOR); mel.recompile_material(m); eal.save_asset(MAT_DIR + "/M_WC_FlatGlass", only_if_is_dirty=False); unreal.log_warning("WC_TAG Glas: Glow")
    p = MAT_DIR + "/M_WC_OldCam"
    if not eal.does_asset_exist(p) or os.environ.get("WC_REMAKE_CAM"):
        m = eal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset("M_WC_OldCam", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m)
        m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS); m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
        st = expr(m, unreal.MaterialExpressionSceneTexture, -700, 0); st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
        sc = expr(m, unreal.MaterialExpressionScalarParameter, -700, 250); sc.set_editor_property("parameter_name", "Strength"); sc.set_editor_property("default_value", 0.7); tm = expr(m, unreal.MaterialExpressionTime, -700, 400)
        hp = expr(m, unreal.MaterialExpressionScalarParameter, -700, 550); hp.set_editor_property("parameter_name", "Hell"); hp.set_editor_property("default_value", 0.0)
        cu = expr(m, unreal.MaterialExpressionCustom, -300, 0); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3); ins = []
        for nm in ("Col", "Inv", "S", "T", "H"): i = unreal.CustomInput(); i.set_editor_property("input_name", nm); ins.append(i)
        cu.set_editor_property("inputs", ins); cu.set_editor_property("code", """
float2 uv = GetDefaultSceneTextureUV(Parameters, 14); float2 vp = GetViewportUV(Parameters) - 0.5; float d = dot(vp, vp);
#if SHADING_PATH_MOBILE
#define LK(o) MobileSceneTextureLookup(Parameters, 14, uv + (o)).rgb
#else
#define LK(o) SceneTextureLookup(uv + (o), 14, false).rgb
#endif
float2 o = Inv * (0.75 + 2.2 * d) * S * 1.3;
float3 c0 = Col * 0.28;
c0 += (LK(float2(o.x, 0)) + LK(float2(-o.x, 0)) + LK(float2(0, o.y)) + LK(float2(0, -o.y))) * 0.115;
c0 += (LK(o * 0.8) + LK(-o * 0.8) + LK(float2(o.x, -o.y) * 0.8) + LK(float2(-o.x, o.y) * 0.8)) * 0.065;
float2 ca = vp * d * 0.013 * S; c0.r = lerp(c0.r, LK(ca).r, 0.6); c0.b = lerp(c0.b, LK(-ca).b, 0.6);
float2 w = Inv * 6.0; float3 g = max(LK(w) - 0.55, 0) + max(LK(-w) - 0.55, 0) + max(LK(float2(w.x, -w.y)) - 0.55, 0) + max(LK(float2(-w.x, w.y)) - 0.55, 0);
c0 += g * float3(0.26, 0.15, 0.09) * S;
float l = dot(c0, float3(0.3, 0.59, 0.11));
c0 = lerp(c0, lerp(l.xxx, c0, 0.82) * float3(0.965, 0.94, 0.89) + float3(0.016, 0.017, 0.024), S * 0.85);
float n = frac(sin(dot(floor(uv / Inv / 1.4) + floor(T * 16.0) * float2(17.3, 5.1), float2(12.9898, 78.233))) * 43758.5453) - 0.5;
c0 += n * 0.06 * S * (1.0 - 0.55 * l);
c0 *= 1.0 - S * d * 0.85;
c0 *= 1.0 + (frac(sin(floor(T * 11.0) * 91.7) * 437.5) - 0.5) * 0.02 * S;
c0 = pow(max(c0, 0), 1.0 / (1.0 + H * 0.9)) * (1.0 + H * 0.3);
return max(c0, 0);""")
        C(st, "Color", cu, "Col"); C(st, "InvSize", cu, "Inv"); C(sc, "", cu, "S"); C(tm, "", cu, "T"); C(hp, "", cu, "H")
        mel.connect_material_property(cu, "", P.MP_EMISSIVE_COLOR); mel.recompile_material(m); eal.save_asset(p, only_if_is_dirty=False); unreal.log_warning("WC_KAMERA Material")
    p = MAT_DIR + "/M_WC_Sky"
    if not eal.does_asset_exist(p):
        m = tools.create_asset("M_WC_Sky", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
        def v(n, y):
            e = expr(m, unreal.MaterialExpressionVectorParameter, -1100, y); e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 1)); return e
        def op(cls, y, x=-700, **kw):
            e = expr(m, cls, x, y)
            for k, w in kw.items(): e.set_editor_property(k, w)
            return e
        cam = op(unreal.MaterialExpressionCameraVectorWS, 0, -1300); neg = op(unreal.MaterialExpressionMultiply, 0, -1150, const_b=-1.0); C(cam, "", neg, "A")
        z = op(unreal.MaterialExpressionComponentMask, 0, -1000, r=False, g=False, b=True, a=False); C(neg, "", z, "")
        sz = op(unreal.MaterialExpressionSaturate, 0, -900); C(z, "", sz, ""); om = op(unreal.MaterialExpressionOneMinus, 0, -800); C(sz, "", om, "")
        pw = op(unreal.MaterialExpressionPower, 0, -700, const_exponent=3.5); C(om, "", pw, "Base")
        lp = op(unreal.MaterialExpressionLinearInterpolate, 0, -500); C(v("Top", 150), "", lp, "A"); C(v("Horizon", 300), "", lp, "B"); C(pw, "", lp, "Alpha")
        dt = op(unreal.MaterialExpressionDotProduct, 500, -900); C(neg, "", dt, "A"); sd = v("SunDir", 500); C(sd, "", dt, "B"); st = op(unreal.MaterialExpressionSaturate, 500, -800); C(dt, "", st, "")
        glow = op(unreal.MaterialExpressionPower, 450, -650, const_exponent=24.0); C(st, "", glow, "Base"); disc = op(unreal.MaterialExpressionPower, 600, -650, const_exponent=2500.0); C(st, "", disc, "Base")
        g2 = op(unreal.MaterialExpressionMultiply, 450, -500, const_b=0.35); C(glow, "", g2, "A"); d2 = op(unreal.MaterialExpressionMultiply, 600, -500, const_b=14.0); C(disc, "", d2, "A")
        ad = op(unreal.MaterialExpressionAdd, 500, -380); C(g2, "", ad, "A"); C(d2, "", ad, "B"); sm = op(unreal.MaterialExpressionMultiply, 500, -260); C(ad, "", sm, "A"); C(v("SunCol", 700), "", sm, "B")
        al = op(unreal.MaterialExpressionAdd, 200, -120); C(lp, "", al, "A"); C(sm, "", al, "B"); mel.connect_material_property(al, "", P.MP_EMISSIVE_COLOR); mel.recompile_material(m); eal.save_asset(p); unreal.log_warning("WC_TAG Himmel")


def import_ui():
    """Anzeige: Waffenzeichnungen (aus Enes' Modellen gerechnet), Cartoon-Karte und Symbole."""
    d = ROOT + "/UI"; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "UI")
    if not os.path.isdir(folder): return
    force = "UI" in os.environ.get("WC_REIMPORT", "").split(","); n = 0
    for f in sorted(os.listdir(folder)):
        if not f.endswith(".png") or f.startswith("._") or (eal.does_asset_exist(d + "/" + f[:-4]) and not force): continue
        t = _imp(folder, f, d, f[:-4])
        for k, v in (("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE), ("filter", unreal.TextureFilter.TF_TRILINEAR), ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP), ("never_stream", True), ("srgb", True), ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)): t.set_editor_property(k, v)
        eal.save_loaded_asset(t); n += 1
    if n: unreal.log_warning("WC_UI %d Bilder" % n)


def import_autos():
    """Enes' Autos: je Wagen Karosserie und vier Raeder, ein Pixel-Atlas, LODs."""
    d = ROOT + "/Autos"; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Autos")
    if not os.path.isdir(folder) or (eal.does_asset_exist(d + "/SM_Auto_M6") and "Autos" not in os.environ.get("WC_REIMPORT", "").split(",")): return
    keys = sorted(set(f[7:-10] for f in os.listdir(folder) if f.startswith("T_Auto_") and f.endswith("_Color.png"))); cnt = 0
    for k in keys:
        tx = {}
        for n in ("Color", "ORM"):
            t = _imp(folder, "T_Auto_%s_%s.png" % (k, n), d, "T_Auto_%s_%s" % (k, n))
            for a, v in (("filter", unreal.TextureFilter.TF_NEAREST), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("max_texture_size", 1024)): t.set_editor_property(a, v)
            t.set_editor_property("srgb", n == "Color"); eal.save_loaded_asset(t); tx[n] = t
        flat = _mi(d, "MI_Auto_%s_Flat" % k, make_flat(), {"BaseColor": tx["Color"], "ORM": tx["ORM"]}); glass = _mi(d, "MI_Auto_%s_Glass" % k, make_flat_glass(), {"BaseColor": tx["Color"]})
        for suf in ("", "_W0", "_W1", "_W2", "_W3"):
            f = "SM_Auto_%s%s.fbx" % (k, suf)
            if not os.path.isfile(os.path.join(folder, f)): continue
            m = _fbx(folder, f, d, f[:-4])
            for i, x in enumerate(m.get_editor_property("static_materials")): m.set_material(i, glass if str(x.get_editor_property("material_slot_name")).lower() == "glass" else flat)
            try:
                o = unreal.EditorScriptingMeshReductionOptions(); o.set_editor_property("auto_compute_lod_screen_size", False)
                o.set_editor_property("reduction_settings", [unreal.EditorScriptingMeshReductionSettings(p, s) for p, s in (((1., 1.), (.35, .22), (.10, .07)) if not suf else ((1., 1.), (.30, .05), (.08, .02)))]); unreal.EditorStaticMeshLibrary.set_lods(m, o)
            except Exception as e: unreal.log_warning("WC_AUTO LOD %s: %s" % (f, e))
            eal.save_asset(d + "/" + f[:-4], only_if_is_dirty=False); cnt += 1
    unreal.log_warning("WC_AUTO %d Wagen, %d Teile" % (len(keys), cnt))


def import_land():
    """grosse Map: Gelaende, Strassen, Orte, Pflanzen; Retro-Muster wie in der Stadt, LODs fuer Kacheln und Pflanzen"""
    d = ROOT + "/Land"; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Land")
    if not os.path.isdir(folder) or (eal.does_asset_exist(d + "/SM_Land_T_0_0") and "Land" not in os.environ.get("WC_REIMPORT", "").split(",")): return
    import_flat("Land", "SM_Land_T_0_0", True); t = _imp(folder, "T_City_Tile.png", d, "T_Land_Tile")
    for k, v in (("filter", unreal.TextureFilter.TF_NEAREST), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON), ("srgb", False)): t.set_editor_property(k, v)
    eal.save_loaded_asset(t); _mi(d, "MI_Land_Flat", make_flat_retro(), {"BaseColor": eal.load_asset(d + "/T_Land_Color"), "ORM": eal.load_asset(d + "/T_Land_ORM"), "Tile": t}); n = 0
    for f in sorted(os.listdir(folder)):
        if not (f.startswith("SM_Land_T_") or f.startswith("SM_Land_K_")) or not f.endswith(".fbx"): continue
        m = eal.load_asset(d + "/" + f[:-4])
        try:
            o = unreal.EditorScriptingMeshReductionOptions(); o.set_editor_property("auto_compute_lod_screen_size", False); o.set_editor_property("reduction_settings", [unreal.EditorScriptingMeshReductionSettings(p, s) for p, s in ((1., 1.), (.3, .3), (.1, .12))]); unreal.EditorStaticMeshLibrary.set_lods(m, o); eal.save_asset(d + "/" + f[:-4], only_if_is_dirty=False); n += 1
        except Exception as e: unreal.log_warning("WC_LAND LOD %s: %s" % (f, e))
    unreal.log_warning("WC_LAND importiert, %d mit LODs" % n)


def import_civil():
    """Zivilwagen (Enes' Crown Victoria ohne Blaulichtbalken) in mehreren Farben, dazu LODs fuer Zivil- und Streifenwagen."""
    d = VEH_DIR; folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Civil")
    if not os.path.isfile(os.path.join(folder, "SM_CivilCar.fbx")) or (eal.does_asset_exist(d + "/SM_PoliceLow") and "Civil" not in os.environ.get("WC_REIMPORT", "").split(",")): return
    def imp(f, n, opts=None):
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(folder, f)), ("destination_path", d), ("destination_name", n), ("automated", True), ("replace_existing", True), ("save", False)): t.set_editor_property(k, v)
        if opts: t.set_editor_property("options", opts)
        tools.import_asset_tasks([t]); return eal.load_asset(d + "/" + n)
    tex = imp("T_CivilCar_Color.png", "T_CivilCar_Color"); tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST); eal.save_loaded_asset(tex)
    o = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)): o.set_editor_property(k, v)
    sm = o.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)): sm.set_editor_property(k, v)
    m = imp("SM_CivilCar.fbx", "SM_CivilCar", o); body = -1
    for i, x in enumerate(m.get_editor_property("static_materials")):
        sl = str(x.get_editor_property("material_slot_name")).lower()
        if sl == "body": body = i
        mi = eal.load_asset(d + "/MI_Police_" + sl.replace(" ", "_"))
        if mi: m.set_material(i, mi)
    for n, c in (("Grau", (.30, .31, .33)), ("Blau", (.06, .10, .24)), ("Rot", (.28, .03, .03)), ("Weiss", (.62, .62, .60)), ("Gruen", (.05, .13, .08)), ("Taxi", (.75, .48, .04))):
        mi = eal.load_asset(d + "/MI_Civil_" + n) if eal.does_asset_exist(d + "/MI_Civil_" + n) else tools.create_asset("MI_Civil_" + n, d, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); mel.set_material_instance_parent(mi, make_textured())
        mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex); mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(c[0], c[1], c[2], 1))
        mel.set_material_instance_scalar_parameter_value(mi, "Roughness", .4); mel.set_material_instance_scalar_parameter_value(mi, "Metallic", .2); eal.save_loaded_asset(mi)
        if n == "Grau" and body >= 0: m.set_material(body, mi)
    eal.save_asset(d + "/SM_CivilCar", only_if_is_dirty=False)
    o2 = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)): o2.set_editor_property(k, v)
    sm2 = o2.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)): sm2.set_editor_property(k, v)
    pl = imp("SM_PoliceLow.fbx", "SM_PoliceLow", o2)
    for i, x in enumerate(pl.get_editor_property("static_materials")):
        mi = eal.load_asset(d + "/MI_Police_" + str(x.get_editor_property("material_slot_name")).lower().replace(" ", "_"))
        if mi: pl.set_material(i, mi)
    eal.save_asset(d + "/SM_PoliceLow", only_if_is_dirty=False); unreal.log_warning("WC_CIVIL fertig: %d / %d Dreiecke" % (m.get_num_triangles(0), pl.get_num_triangles(0)))


def make_house_material():
    """Enes' Gebaeude im Retro-Look: seine Farben (Palette) x pixeliges Muster aus den Spieltexturen. Ein Material, ein Zeichenaufruf je Teil."""
    path = MAT_DIR + "/M_WC_House"
    if eal.does_asset_exist(path) and not os.environ.get("WC_REMAKE_HOUSE"):
        return eal.load_asset(path)
    if eal.does_asset_exist(path): eal.delete_asset(path)
    f = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", "Atlas", "T_House_Atlas.png")
    t = unreal.AssetImportTask()
    for k, v in (("filename", f), ("destination_path", TEX_DIR), ("destination_name", "T_House_Atlas"), ("automated", True), ("replace_existing", True), ("save", False)): t.set_editor_property(k, v)
    tools.import_asset_tasks([t]); at = eal.load_asset(TEX_DIR + "/T_House_Atlas")
    for k, v in (("srgb", False), ("filter", unreal.TextureFilter.TF_NEAREST), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)): at.set_editor_property(k, v)
    eal.save_loaded_asset(at)
    m = tools.create_asset("M_WC_House", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    E = lambda c, x, y, **kw: (lambda e: ([e.set_editor_property(k, v) for k, v in kw.items()], e)[1])(expr(m, getattr(unreal, "MaterialExpression" + c), x, y))
    C = mel.connect_material_expressions
    pal = E("TextureSampleParameter2D", -1400, -300, parameter_name="BaseColor", texture=eal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    uv1, uv2 = E("TextureCoordinate", -2000, 0, coordinate_index=1), E("TextureCoordinate", -2000, 300, coordinate_index=2)
    size = E("Constant2Vector", -1800, 150, r=0.2495, g=0.499)
    def sample(coord, cell, y):
        fr = E("Frac", -1800, y); C(coord, "", fr, ""); mu = E("Multiply", -1650, y); C(fr, "", mu, "A"); C(size, "", mu, "B")
        ad = E("Add", -1500, y); C(mu, "", ad, "A"); C(cell, "", ad, "B")
        sm = E("TextureSample", -1350, y, texture=at, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR); C(ad, "", sm, "UVs"); return sm
    s1 = sample(uv1, uv2, 0)
    big = E("Multiply", -2000, 500, const_b=0.17); C(uv1, "", big, "A")
    s2 = sample(big, E("Constant2Vector", -1650, 620, r=0.25, g=0.0), 500)               # grober Schmutz (Beton-Kachel, gross)
    d1 = E("Multiply", -1100, 0, const_b=2.0); C(s1, "R", d1, "A")
    d2 = E("Multiply", -1100, 500, const_b=2.0); C(s2, "R", d2, "A")
    gr = E("LinearInterpolate", -900, 400, const_a=1.0); C(d2, "", gr, "B"); ga = E("ScalarParameter", -1100, 650, parameter_name="Grime", default_value=0.45); C(ga, "", gr, "Alpha")
    det = E("Multiply", -750, 200); C(d1, "", det, "A"); C(gr, "", det, "B")
    # Muster mit der Entfernung ausblenden (kein Flimmern); glatte Flaechen (Zelle 9): kein Muster
    pd = E("PixelDepth", -1500, 900); su = E("Subtract", -1300, 900, const_a=6000.0); C(pd, "", su, "B"); dv = E("Divide", -1150, 900, const_b=4000.0); C(su, "", dv, "A"); sat = E("Saturate", -1000, 900); C(dv, "", sat, "")
    cx = E("ComponentMask", -1500, 1050, r=True, g=False, b=False, a=False); C(uv2, "", cx, ""); fl = E("Subtract", -1300, 1050, const_a=2.0); C(cx, "", fl, "B"); fs = E("Saturate", -1150, 1050); C(fl, "", fs, "")
    al = E("Multiply", -850, 950); C(sat, "", al, "A"); C(fs, "", al, "B")
    mix = E("LinearInterpolate", -600, 200, const_a=1.0); C(det, "", mix, "B"); C(al, "", mix, "Alpha")
    out = E("Multiply", -400, -100); C(pal, "RGB", out, "A"); C(mix, "", out, "B"); mel.connect_material_property(out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = E("ScalarParameter", -400, 200, parameter_name="Roughness", default_value=0.85); mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    sp = E("Constant", -400, 300, r=0.2); mel.connect_material_property(sp, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(m); eal.save_asset(path); unreal.log_warning("WC_HOUSEMAT gebaut"); return m


def import_building(name):
    d = ROOT + "/" + name
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "WillowCity_Import", name)
    if not os.path.isdir(folder) or (eal.does_asset_exist(d + "/SM_%s_Shell" % name) and name not in os.environ.get("WC_REIMPORT", "").split(",")):
        return
    def imp(f, n, opts=None):
        t = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(folder, f)), ("destination_path", d), ("destination_name", n), ("automated", True), ("replace_existing", True), ("save", False)):
            t.set_editor_property(k, v)
        if opts: t.set_editor_property("options", opts)
        tools.import_asset_tasks([t]); return eal.load_asset(d + "/" + n)
    tex = imp("T_%s_Palette.png" % name, "T_%s_Palette" % name)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT if name == "Markt" else unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    eal.save_loaded_asset(tex)
    gp = MAT_DIR + "/M_WC_GlassClear"
    if not eal.does_asset_exist(gp):
        g = tools.create_asset("M_WC_GlassClear", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
        g.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT); g.set_editor_property("two_sided", True)
        c = expr(g, unreal.MaterialExpressionConstant3Vector, -300, 0); c.set_editor_property("constant", unreal.LinearColor(0.10, 0.13, 0.15, 1))
        o = expr(g, unreal.MaterialExpressionConstant, -300, 200); o.set_editor_property("r", 0.24)
        mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR); mel.connect_material_property(o, "", unreal.MaterialProperty.MP_OPACITY)
        mel.recompile_material(g); eal.save_asset(gp)
    def mi(n, parent):
        if eal.does_asset_exist(d + "/" + n): return eal.load_asset(d + "/" + n)
        m = tools.create_asset(n, d, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); mel.set_material_instance_parent(m, eal.load_asset(MAT_DIR + "/" + parent)); return m
    make_house_material(); pal = mi("MI_%s_Palette" % name, "M_WC_House"); mel.set_material_instance_parent(pal, eal.load_asset(MAT_DIR + "/M_WC_House")); mel.set_material_instance_texture_parameter_value(pal, "BaseColor", tex); mel.set_material_instance_scalar_parameter_value(pal, "Roughness", 0.85); eal.save_loaded_asset(pal)
    bulb = mi("MI_%s_Bulb" % name, "M_WC_Solid")
    for k, v in (("Color", (1, .85, .58)), ("Emissive", (1, .85, .58))): mel.set_material_instance_vector_parameter_value(bulb, k, unreal.LinearColor(v[0], v[1], v[2], 1))
    mel.set_material_instance_scalar_parameter_value(bulb, "EmissiveStrength", 2.0); eal.save_loaded_asset(bulb)
    bymat = {"palette": pal, "glass": eal.load_asset(gp), "bulb": bulb}
    for f in sorted(os.listdir(folder)):
        if not f.endswith(".fbx") or f.startswith("._"): continue
        o = unreal.FbxImportUI()
        for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)): o.set_editor_property(k, v)
        sm = o.get_editor_property("static_mesh_import_data")
        for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)): sm.set_editor_property(k, v)
        m = imp(f, f[:-4], o)
        if m is None: unreal.log_error("WC_BUILDING fehlt " + f); continue
        slots = [str(x.get_editor_property("material_slot_name")) for x in m.get_editor_property("static_materials")]
        for i, sl in enumerate(slots): m.set_material(i, bymat.get(sl.lower(), pal))
        bs = m.get_editor_property("body_setup")
        if bs: bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_asset(d + "/" + f[:-4], only_if_is_dirty=False); b = m.get_bounding_box()
        unreal.log_warning("WC_BUILDING %s slots=%s body=%s min=(%.0f %.0f %.0f) max=(%.0f %.0f %.0f)" % (f, slots, bool(bs), b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z))


# ----------------------------------------------------------------- Ablauf
_state = {"ticks": 0, "handle": None}


def _run():
    try:
        with unreal.ScopedSlowTask(4, "Willow City wird eingerichtet ...") as task:
            task.make_dialog(False)
            task.enter_progress_frame(1, "Texturen importieren")
            import_textures()
            task.enter_progress_frame(1, "Materialien bauen")
            master = make_triplanar()
            make_triplanar("M_WC_TriplanarORM", "G")
            make_solid()
            task.enter_progress_frame(1, "Material-Instanzen")
            make_instances(master)
            task.enter_progress_frame(1, "Map anlegen")
            make_map()
            import_vehicles()
            import_weapons()
            import_m4()
            import_extra_weapons()
            import_office()
            import_ammo()
            import_flat("City", "SM_Car_Police_WCPD")
            import_flat("Groceries", "SM_Groc_Cola_15L")
            import_flat("CityHouses", "SM_Bld_Rathaus"); make_day(); import_ui(); import_autos(); retro_city(); import_land()
            import_building("Cafe")
            import_building("Wcpd")
            import_building("Markt")
    except Exception as e:  # nie den Editor-Start blockieren
        unreal.log_error("Willow City Einrichtung: %s" % e)


def _tick(delta):
    _state["ticks"] += 1
    # Warten, bis der Editor fertig geladen hat
    if _state["ticks"] < 60:
        return
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_state["handle"])
    _run()


def _needed():
    names = ["%s/MI_WC_%s" % (MAT_DIR, n) for n in SURFACES] + [MAT_DIR + "/M_WC_Solid", MAT_DIR + "/M_WC_TriplanarORM", MAP_PATH, VEH_DIR + "/SM_PoliceCar", WPN_DIR + "/SM_Shotgun", WPN_DIR + "/SM_M4", WPN_DIR + "/SM_MakarovPM", ROOT + "/Office/SM_Office_Desk", ROOT + "/City/SM_Car_Police_WCPD", ROOT + "/Ammo/SM_Ammo_OldBox", ROOT + "/Cafe/SM_Cafe_Shell", ROOT + "/Wcpd/SM_Wcpd_Shell", ROOT + "/Markt/SM_Markt_Shell"]
    return any(not eal.does_asset_exist(n) for n in names)


def _is_full_editor():
    # Im Spiel-Modus (-game, -server) und in Commandlets gibt es keine Editor-Subsysteme -> nichts tun
    try:
        cl = unreal.SystemLibrary.get_command_line().lower()
    except Exception:
        return False
    return not any(f in cl for f in (" -game", " -server", "-run="))


if _is_full_editor():
    try:
        if _needed():
            _state["handle"] = unreal.register_slate_post_tick_callback(_tick)
    except Exception as e:
        unreal.log_error("Willow City Einrichtung: %s" % e)
