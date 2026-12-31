"""
Builds all industrial PBR/emissive materials and the lit /Game/FactoryTwin/Maps/L_FactoryBay level.
Runs cleanly inside UE 5.9 Editor Python (via UnrealEditor-Cmd.exe or unreal-mcp).
"""

import unreal

MAT_DIR = "/Game/FactoryTwin/Materials"
MAP_PATH = "/Game/FactoryTwin/Maps/L_FactoryBay"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
mat_lib = unreal.MaterialEditingLibrary
editor_asset_lib = unreal.EditorAssetLibrary
level_lib = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def ensure_dir(path):
    if not editor_asset_lib.does_directory_exist(path):
        editor_asset_lib.make_directory(path)


def create_or_load_material(name):
    full_path = f"{MAT_DIR}/{name}"
    if editor_asset_lib.does_asset_exist(full_path):
        mat = editor_asset_lib.load_asset(full_path)
        mat_lib.delete_all_material_expressions(mat)
        return mat
    factory = unreal.MaterialFactoryNew()
    return asset_tools.create_asset(name, MAT_DIR, unreal.Material, factory)


def make_pbr_mat(name, color, roughness=0.45, metallic=0.1, parameterized=False):
    mat = create_or_load_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    if parameterized:
        c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -300, -100)
        c.set_editor_property("parameter_name", "Color")
        c.set_editor_property("default_value", unreal.LinearColor(*color, 1.0))
        r = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -300, 120)
        r.set_editor_property("parameter_name", "Roughness")
        r.set_editor_property("default_value", roughness)
        m = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -300, 220)
        m.set_editor_property("parameter_name", "Metallic")
        m.set_editor_property("default_value", metallic)
    else:
        c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -300, -100)
        c.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
        r = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 120)
        r.set_editor_property("r", roughness)
        m = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 220)
        m.set_editor_property("r", metallic)

    mat_lib.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mat_lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat_lib.connect_material_property(m, "", unreal.MaterialProperty.MP_METALLIC)
    mat_lib.recompile_material(mat)
    editor_asset_lib.save_loaded_asset(mat)
    return mat


def make_emissive_mat(name, default_color=(0.1, 0.9, 0.45), default_intensity=5.0):
    mat = create_or_load_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -400, -80)
    c.set_editor_property("parameter_name", "Color")
    c.set_editor_property("default_value", unreal.LinearColor(*default_color, 1.0))

    i = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 120)
    i.set_editor_property("parameter_name", "Intensity")
    i.set_editor_property("default_value", default_intensity)

    mul = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, 0)
    mat_lib.connect_material_expressions(c, "", mul, "A")
    mat_lib.connect_material_expressions(i, "", mul, "B")
    mat_lib.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_loaded_asset(mat)
    return mat


def make_heatmap_mat(name):
    mat = create_or_load_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)

    tex = mat_lib.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, -60)
    tex.set_editor_property("parameter_name", "HeatmapTex")

    op = mat_lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, 180)
    op.set_editor_property("parameter_name", "Opacity")
    op.set_editor_property("default_value", 0.62)

    mul_a = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 140)
    mat_lib.connect_material_expressions(tex, "A", mul_a, "A")
    mat_lib.connect_material_expressions(op, "", mul_a, "B")

    # Slight emissive boost so the heatmap reads crisply on the dark slate floor
    boost = mat_lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, -180)
    boost.set_editor_property("r", 1.35)
    mul_c = mat_lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -80)
    mat_lib.connect_material_expressions(tex, "RGB", mul_c, "A")
    mat_lib.connect_material_expressions(boost, "", mul_c, "B")

    mat_lib.connect_material_property(mul_c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat_lib.connect_material_property(mul_a, "", unreal.MaterialProperty.MP_OPACITY)

    mat_lib.recompile_material(mat)
    editor_asset_lib.save_loaded_asset(mat)
    return mat


def spawn_box(label, loc, scale, mat, folder="BayShell"):
    cube = editor_asset_lib.load_asset("/Engine/BasicShapes/Cube.Cube")
    actor = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), unreal.Rotator(0, 0, 0))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    smc = actor.static_mesh_component
    smc.set_static_mesh(cube)
    smc.set_material(0, mat)
    smc.set_world_scale3d(unreal.Vector(*scale))
    return actor


def spawn_pallet_rack(name, cx, cy, mats):
    f = "Props/Racks"
    # 4 uprights (height 380 cm)
    for sx in (-145, 145):
        for sy in (-46, 46):
            spawn_box(f"{name}_Post", (cx + sx, cy + sy, 190), (0.10, 0.10, 3.80), mats["rack_blue"], f)
    # 3 orange beam levels + crates
    for level_idx, z in enumerate((26, 146, 266)):
        for sy in (-46, 46):
            spawn_box(f"{name}_Beam_{level_idx}", (cx, cy + sy, z), (2.98, 0.08, 0.12), mats["orange"], f)
        spawn_box(f"{name}_CrateA_{level_idx}", (cx - 72, cy, z + 42), (0.98, 0.78, 0.72), mats["cardboard"], f)
        cmat = mats["teal"] if (level_idx % 2 == 1) else mats["cardboard"]
        spawn_box(f"{name}_CrateB_{level_idx}", (cx + 68, cy, z + 38), (1.02, 0.78, 0.62), cmat, f)


def spawn_workstation(name, cx, cy, mats):
    f = "Props/Workstations"
    spawn_box(f"{name}_Top", (cx, cy, 80), (1.85, 0.88, 0.08), mats["light_body"], f)
    for sx in (-84, 84):
        spawn_box(f"{name}_Leg", (cx + sx, cy, 38), (0.10, 0.78, 0.76), mats["dark_metal"], f)
    spawn_box(f"{name}_BackPanel", (cx, cy - 40, 128), (1.80, 0.06, 0.90), mats["wall"], f)
    # Dual glowing monitors
    for mx in (-36, 36):
        spawn_box(f"{name}_Mon", (cx + mx, cy - 18, 122), (0.56, 0.06, 0.34), mats["dark_metal"], f)
        spawn_box(f"{name}_Scr", (cx + mx, cy - 14, 122), (0.50, 0.02, 0.28), mats["screen"], f)


def spawn_charging_dock(name, cx, cy, mats):
    f = "Props/Docks"
    spawn_box(f"{name}_Body", (cx, cy, 58), (0.56, 0.92, 1.16), mats["light_body"], f)
    spawn_box(f"{name}_Base", (cx + 22, cy, 6), (0.96, 1.06, 0.12), mats["dark_metal"], f)
    spawn_box(f"{name}_Pad", (cx + 42, cy, 13), (0.42, 0.68, 0.04), mats["yellow"], f)
    spawn_box(f"{name}_Status", (cx + 29, cy, 108), (0.04, 0.76, 0.08), mats["dock_glow"], f)


def build_all():
    ensure_dir("/Game/FactoryTwin")
    ensure_dir(MAT_DIR)
    ensure_dir("/Game/FactoryTwin/Maps")

    # 1. Create Materials
    mats = {
        "floor": make_pbr_mat("M_FloorConcrete", (0.065, 0.078, 0.098), 0.50, 0.08),
        "apron": make_pbr_mat("M_OuterApron", (0.032, 0.038, 0.048), 0.80, 0.02),
        "wall": make_pbr_mat("M_WallPanel", (0.14, 0.17, 0.22), 0.62, 0.18),
        "dark_metal": make_pbr_mat("M_DarkMetal", (0.055, 0.065, 0.082), 0.36, 0.85),
        "light_body": make_pbr_mat("M_LightBody", (0.42, 0.46, 0.52), 0.40, 0.30),
        "machine_body": make_pbr_mat("M_MachineBody", (0.24, 0.28, 0.34), 0.36, 0.45, parameterized=True),
        "yellow": make_pbr_mat("M_LaneYellow", (0.90, 0.64, 0.05), 0.45, 0.04),
        "orange": make_pbr_mat("M_SafetyOrange", (0.86, 0.28, 0.05), 0.38, 0.15),
        "rack_blue": make_pbr_mat("M_RackBlue", (0.06, 0.20, 0.44), 0.40, 0.35),
        "teal": make_pbr_mat("M_AccentTeal", (0.05, 0.46, 0.56), 0.38, 0.20),
        "cardboard": make_pbr_mat("M_Cardboard", (0.46, 0.35, 0.22), 0.82, 0.0),
        "emissive": make_emissive_mat("M_EmissiveBeacon", (0.10, 0.90, 0.45), 5.0),
        "screen": make_emissive_mat("M_ScreenGlow", (0.08, 0.68, 0.96), 3.6),
        "dock_glow": make_emissive_mat("M_DockGlow", (0.18, 0.62, 1.0), 4.5),
        "light_bar": make_emissive_mat("M_LightBar", (0.92, 0.96, 1.0), 6.0),
        "heatmap": make_heatmap_mat("M_HeatmapOverlay"),
    }

    # 2. Create fresh map
    level_lib.new_level(MAP_PATH)
    world = editor_asset_lib.load_asset(MAP_PATH)

    # Set WorldSettings DefaultGameMode = AFactoryTwinGameMode
    world_obj = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ws = world_obj.get_world_settings()
    gm_class = unreal.load_class(None, "/Script/FactoryTwin.FactoryTwinGameMode")
    if gm_class:
        ws.set_editor_property("default_game_mode", gm_class)

    # 3. Floor & surrounding dark studio apron
    spawn_box("OuterApron", (0, 0, -26), (120.0, 90.0, 0.40), mats["apron"], "BayShell")
    spawn_box("BayFloor", (0, 0, -10), (36.0, 22.0, 0.20), mats["floor"], "BayShell")

    # Safety-yellow AGV lane rectangle (matches telemetry waypoint loop)
    for y_lane in (220, -240):
        spawn_box("LaneH", (0, y_lane, 0.6), (26.4, 0.14, 0.01), mats["yellow"], "BayShell/Markings")
    for x_lane in (-1320, -400, 400, 1320):
        spawn_box("LaneV", (x_lane, -10, 0.6), (0.14, 4.74, 0.01), mats["yellow"], "BayShell/Markings")
    spawn_box("LaneMid", (0, -20, 0.6), (19.0, 0.10, 0.01), mats["yellow"], "BayShell/Markings")

    # Machine bay perimeter markings
    for mx in (-1200, -400, 400, 1200):
        spawn_box("MchPad", (mx, 650, 0.4), (3.80, 3.00, 0.01), mats["dark_metal"], "BayShell/Markings")
        spawn_box("MchStrip", (mx, 496, 0.7), (3.80, 0.12, 0.01), mats["yellow"], "BayShell/Markings")

    # Cutaway North & West architectural walls (South/East stay open for clean camera view)
    spawn_box("NorthWall", (0, 1100, 260), (36.4, 0.30, 5.20), mats["wall"], "BayShell")
    spawn_box("NorthCurb", (0, 1082, 24), (36.2, 0.18, 0.48), mats["yellow"], "BayShell")
    spawn_box("WestWall", (-1800, 0, 220), (0.30, 22.0, 4.40), mats["wall"], "BayShell")
    spawn_box("WestCurb", (-1782, 0, 24), (0.18, 21.8, 0.48), mats["yellow"], "BayShell")

    # Structural steel bay columns along North & West edges
    for cx in (-1760, -900, 0, 900, 1760):
        spawn_box("BayColN", (cx, 1068, 285), (0.42, 0.42, 5.70), mats["dark_metal"], "BayShell/Columns")
        spawn_box("BayColBase", (cx, 1068, 26), (0.58, 0.58, 0.52), mats["yellow"], "BayShell/Columns")

    # Subtle overhead high-bay LED fixture bars (float cleanly above machines)
    for lx in (-1200, -400, 400, 1200):
        spawn_box("HighBayHousing", (lx, 620, 620), (2.40, 0.36, 0.10), mats["dark_metal"], "Lighting")
        spawn_box("HighBayDiffuser", (lx, 620, 613), (2.25, 0.24, 0.04), mats["light_bar"], "Lighting")

    # 4. South-row props (clean racks, QA workstations, inductive AGV docks)
    spawn_pallet_rack("RACK-01", -1150, -740, mats)
    spawn_pallet_rack("RACK-02", -350, -740, mats)
    spawn_pallet_rack("RACK-03", 450, -740, mats)
    spawn_workstation("WS-01", 1080, -740, mats)
    spawn_workstation("WS-02", 1380, -740, mats)
    spawn_charging_dock("DOCK-01", -1590, -140, mats)
    spawn_charging_dock("DOCK-02", -1590, 160, mats)

    # 5. Balanced industrial lighting (crisp readable shadows + bright beacons)
    dir_light = actor_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, -1200, 1800), unreal.Rotator(-42, 118, 0))
    dir_light.set_actor_label("KeyDirectionalLight")
    dir_light.set_folder_path("Lighting")
    dir_comp = dir_light.light_component
    dir_comp.set_editor_property("intensity", 1.8)
    dir_comp.set_editor_property("light_color", unreal.Color(232, 242, 255, 255))

    sky = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 800), unreal.Rotator(0, 0, 0))
    sky.set_actor_label("AmbientSkyLight")
    sky.set_folder_path("Lighting")
    sky.light_component.set_editor_property("intensity", 0.55)
    sky.light_component.set_editor_property("light_color", unreal.Color(125, 160, 205, 255))
    sky.light_component.set_editor_property("real_time_capture", False)

    for lx in (-900, 0, 900):
        rl = actor_sub.spawn_actor_from_class(unreal.RectLight, unreal.Vector(lx, 260, 610), unreal.Rotator(-90, 0, 0))
        rl.set_actor_label(f"BayFillLight_{lx}")
        rl.set_folder_path("Lighting")
        rc = rl.light_component
        rc.set_editor_property("intensity", 85.0)
        rc.set_editor_property("source_width", 320.0)
        rc.set_editor_property("source_height", 120.0)
        rc.set_editor_property("attenuation_radius", 1600.0)
        rc.set_editor_property("light_color", unreal.Color(220, 236, 255, 255))
        rc.set_editor_property("cast_shadows", False)

    ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 200), unreal.Rotator(0, 0, 0))
    ppv.set_actor_label("FactoryPostProcess")
    ppv.set_folder_path("Lighting")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", 9.6)
    settings.set_editor_property("override_bloom_intensity", True)
    settings.set_editor_property("bloom_intensity", 0.28)
    ppv.set_editor_property("settings", settings)

    # 6. Place Digital Twin runtime manager (auto-wires machines, AGVs, heatmap on BeginPlay)
    mgr_class = unreal.load_class(None, "/Script/FactoryTwin.FactoryTwinManager")
    if mgr_class:
        mgr = actor_sub.spawn_actor_from_class(mgr_class, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
        mgr.set_actor_label("FactoryTwinManager")
        mgr.set_folder_path("DigitalTwin")

    # 7. Save level
    level_lib.save_current_level()
    unreal.log("[FactoryTwin] Successfully built and saved /Game/FactoryTwin/Maps/L_FactoryBay!")


if __name__ == "__main__":
    build_all()
