# -*- coding: utf-8 -*-
"""
NEON VELOCITY — one-time content generation (run INSIDE Unreal Editor).

What it does:
  1. Imports Content/SourceTextures/*.png   -> /Game/Textures
  2. Imports Content/SourceAudio/*.wav      -> /Game/Audio
  3. Builds materials in /Game/Materials (Solid tintable + textured sets
     with emissive window masks for the building facades)
  4. Creates /Game/Maps/NeonCity containing the NeonCityDirector, a
     PlayerStart, sun + SkyAtmosphere + SkyLight + fog + post-process.
     The city itself is generated procedurally at runtime by C++, so this
     map stays tiny and safe to commit to git.
  5. Points DefaultEngine.ini GameDefaultMap/EditorStartupMap at the map.

Run it any of these ways:
  * Double-click Scripts\\GenerateProject.bat   (Windows)
  * .\GenerateProject.sh                         (Linux/Mac)
  * In the editor: Window > Developer Tools > Output Log, then in the
    Python console:  exec(open(r"<project>/Scripts/GenerateNeonCity.py").read())
  * Window > Developer Tools > Python Editor > Run Python Script... (pick this file)

After it finishes: press Play in the editor. The main menu attract camera
shows the city; hit START ENGINE.
"""

import os

import unreal


def log(msg):
    unreal.log("[NeonGen] " + str(msg))
    print("[NeonGen] " + str(msg))


def warn(msg):
    unreal.log_warning("[NeonGen] " + str(msg))
    print("[NeonGen] " + str(msg))


def set_prop(obj, names, value):
    """Try several Python property spellings until one sticks."""
    for name in names:
        try:
            obj.set_editor_property(name, value)
            return True
        except Exception:
            continue
    return False


def project_root():
    candidates = []
    try:
        candidates.append(unreal.KismetSystemLibrary.get_project_directory())
    except Exception:
        pass
    try:
        candidates.append(os.path.dirname(unreal.Paths.project_dir()))
    except Exception:
        pass
    candidates.append(os.getcwd())
    try:
        candidates.append(os.path.dirname(os.path.abspath(__file__)))
    except Exception:
        pass
    for cand in candidates:
        if cand and os.path.isfile(os.path.join(cand, "NeonVelocity.uproject")):
            return os.path.abspath(cand)
        if cand:
            parent = os.path.abspath(os.path.join(cand, ".."))
            if os.path.isfile(os.path.join(parent, "NeonVelocity.uproject")):
                return parent
    return os.getcwd()


def import_folder(src_dir, dest_path):
    """Import every .png/.wav in src_dir into dest_path. Returns {asset_name: path}."""
    imported = {}
    if not os.path.isdir(src_dir):
        warn("folder missing: " + src_dir)
        return imported
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    for fname in sorted(os.listdir(src_dir)):
        if not fname.lower().endswith((".png", ".wav")):
            continue
        asset_name = os.path.splitext(fname)[0]
        fpath = os.path.join(src_dir, fname)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", fpath)
        task.set_editor_property("destination_path", dest_path)
        task.set_editor_property("destination_name", asset_name)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("replace_existing", True)
        try:
            asset_tools.import_asset_tasks([task])
        except Exception as exc:
            warn("import failed %s: %s" % (fname, exc))
            continue
        imported[asset_name] = dest_path + "/" + asset_name
        log("imported %s -> %s" % (fname, imported[asset_name]))
    return imported


def delete_if_exists(path):
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
    except Exception:
        pass


def create_material(name, diffuse_path=None, emissive_path=None, normal_path=None,
                    tint=(1, 1, 1, 1), roughness=0.6, metallic=0.0,
                    emissive_intensity=0.0):
    mel = unreal.MaterialEditingLibrary
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    path = "/Game/Materials/" + name
    delete_if_exists(path)
    mat = asset_tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        warn("could not create material " + name)
        return None

    def vec_param(param_name, default, x, y):
        expr = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
        expr.set_editor_property("parameter_name", param_name)
        expr.set_editor_property("default_value", unreal.LinearColor(*default))
        return expr

    def scalar_param(param_name, default, x, y):
        expr = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
        expr.set_editor_property("parameter_name", param_name)
        expr.set_editor_property("default_value", float(default))
        return expr

    def tex_sample(texture_path, x, y):
        expr = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
        tex = unreal.EditorAssetLibrary.load_asset(texture_path) if texture_path else None
        if tex:
            expr.set_editor_property("texture", tex)
            try:
                expr.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
            except Exception:
                pass
        return expr

    tint_expr = vec_param("Tint", tint, -700, -260)

    if diffuse_path:
        diff_expr = tex_sample(diffuse_path, -700, -60)
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, -60)
        mel.connect_material_expressions(diff_expr, "RGB", mul, "A")
        mel.connect_material_expressions(tint_expr, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        mel.connect_material_property(tint_expr, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough_expr = scalar_param("Roughness", roughness, -700, 140)
    mel.connect_material_property(rough_expr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal_expr = scalar_param("Metallic", metallic, -700, 220)
    mel.connect_material_property(metal_expr, "", unreal.MaterialProperty.MP_METALLIC)

    if normal_path:
        ntex = tex_sample(normal_path, -700, 620)
        try:
            ntex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        except Exception:
            try:
                ntex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMALMAP)
            except Exception:
                pass
        if not mel.connect_material_property(ntex, "RGB", unreal.MaterialProperty.MP_NORMAL):
            mel.connect_material_property(ntex, "", unreal.MaterialProperty.MP_NORMAL)

    intensity_expr = scalar_param("EmissiveIntensity", emissive_intensity, -700, 320)
    if emissive_path:
        emis_expr = tex_sample(emissive_path, -700, 480)
        emul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, 460)
        mel.connect_material_expressions(emis_expr, "RGB", emul, "A")
        mel.connect_material_expressions(intensity_expr, "", emul, "B")
        mel.connect_material_property(emul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    elif emissive_intensity != 0.0 or name == "M_Solid":
        # emissive = Tint * EmissiveIntensity (used for paint, lamps, signs)
        emul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, 340)
        mel.connect_material_expressions(tint_expr, "", emul, "A")
        mel.connect_material_expressions(intensity_expr, "", emul, "B")
        mel.connect_material_property(emul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        warn("recompile failed for %s: %s" % (name, exc))
    try:
        unreal.EditorAssetLibrary.save_loaded_asset(mat)
    except Exception:
        pass
    log("material created: " + path)
    return mat


def configure_normal_maps(textures):
    """Imported *_N textures: switch to normal-map compression (linear, no sRGB)."""
    for asset_name, path in textures.items():
        if not asset_name.endswith("_N"):
            continue
        tex = unreal.EditorAssetLibrary.load_asset(path)
        if not tex:
            continue
        try:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            unreal.EditorAssetLibrary.save_asset(path)
            log("normal map configured: " + asset_name)
        except Exception as exc:
            warn("normal map configure failed %s: %s" % (asset_name, exc))


def spawn_actor(cls_path, label, location, rotation):
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    cls = unreal.load_class(None, cls_path)
    if not cls:
        warn("class not found: " + cls_path)
        return None
    actor = actor_sub.spawn_actor_from_class(cls, location, rotation)
    if actor:
        try:
            actor.set_actor_label(label)
        except Exception:
            pass
    return actor


def build_level():
    # --- create / switch to the map ---------------------------------------
    level_path = "/Game/Maps/NeonCity"
    made = False
    try:
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        les.new_level(level_path)
        made = True
        log("new level via LevelEditorSubsystem")
    except Exception as exc:
        warn("LevelEditorSubsystem.new_level failed (%s), trying EditorLevelLibrary" % exc)
    if not made:
        try:
            unreal.EditorLevelLibrary.new_level(level_path)
            made = True
            log("new level via EditorLevelLibrary")
        except Exception as exc:
            warn("could not create level: %s" % exc)
            # fall through: actors get placed in whatever level is current

    v0 = unreal.Vector(0, 0, 0)
    r0 = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)

    spawn_actor("/Script/NeonVelocity.NeonCityDirector", "NeonCityDirector", v0, r0)

    # PlayerStart at the central intersection corner (matches the C++ city):
    # intersection (2,2) center = (-5200,-5200); offset (+670,+670)
    spawn_actor("/Script/Engine.PlayerStart", "PlayerStart",
                unreal.Vector(-4530, -4530, 30), unreal.Rotator(roll=0.0, pitch=0.0, yaw=20.0))

    sun = spawn_actor("/Script/Engine.DirectionalLight", "NeonSun",
                      unreal.Vector(0, 0, 9000), unreal.Rotator(roll=0.0, pitch=-50.0, yaw=35.0))
    if sun:
        comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if comp:
            set_prop(comp, ["mobility"], unreal.ComponentMobility.MOVABLE)
            set_prop(comp, ["atmosphere_sun_light", "b_atmosphere_sun_light"], True)
            set_prop(comp, ["intensity"], 3.0)
            set_prop(comp, ["cast_shadows"], True)
            set_prop(comp, ["atmosphere_sun_light_index", "b_atmosphere_sun_light_index"], 0)

    spawn_actor("/Script/Engine.SkyAtmosphere", "NeonSky", v0, r0)

    sky = spawn_actor("/Script/Engine.SkyLight", "NeonSkyLight", unreal.Vector(0, 0, 5000), r0)
    if sky:
        comp = sky.get_component_by_class(unreal.SkyLightComponent)
        if comp:
            set_prop(comp, ["mobility"], unreal.ComponentMobility.MOVABLE)
            try:
                set_prop(comp, ["source_type"], unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
            except Exception:
                pass
            set_prop(comp, ["real_time_capture", "b_real_time_capture"], True)

    fog = spawn_actor("/Script/Engine.ExponentialHeightFog", "NeonFog", v0, r0)
    if fog:
        comp = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        if comp:
            set_prop(comp, ["fog_density"], 0.004)

    ppv = spawn_actor("/Script/Engine.PostProcessVolume", "NeonPostProcess", v0, r0)
    if ppv:
        set_prop(ppv, ["unbound", "b_unbound"], True)
        try:
            settings = ppv.get_editor_property("settings")
            settings.set_editor_property("override_auto_exposure_bias", True)
            settings.set_editor_property("auto_exposure_bias", 0.35)
            settings.set_editor_property("override_bloom_intensity", True)
            settings.set_editor_property("bloom_intensity", 0.45)
            ppv.set_editor_property("settings", settings)
        except Exception as exc:
            warn("post process settings skipped: %s" % exc)

    # --- save ----------------------------------------------------------------
    saved = False
    try:
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        les.save_current_level()
        saved = True
    except Exception:
        pass
    if not saved:
        try:
            unreal.EditorLevelLibrary.save_current_level()
            saved = True
        except Exception as exc:
            warn("save_current_level failed: %s (use File > Save All)" % exc)
    log("level built at " + level_path)


def patch_default_engine(root):
    ini = os.path.join(root, "Config", "DefaultEngine.ini")
    if not os.path.isfile(ini):
        warn("DefaultEngine.ini not found at " + ini)
        return
    with open(ini, "r") as f:
        text = f.read()
    text = text.replace("GameDefaultMap=/Engine/Maps/Templates/Template_Default",
                        "GameDefaultMap=/Game/Maps/NeonCity")
    text = text.replace("EditorStartupMap=/Engine/Maps/Templates/Template_Default",
                        "EditorStartupMap=/Game/Maps/NeonCity")
    with open(ini, "w") as f:
        f.write(text)
    log("DefaultEngine.ini now defaults to /Game/Maps/NeonCity")


def main():
    log("=== NEON VELOCITY content generation starting ===")
    root = project_root()
    log("project root: " + root)

    tex_dir = os.path.join(root, "Content", "SourceTextures")
    aud_dir = os.path.join(root, "Content", "SourceAudio")

    textures = import_folder(tex_dir, "/Game/Textures")
    configure_normal_maps(textures)
    import_folder(aud_dir, "/Game/Audio")

    def tex(name):
        return textures.get(name, "/Game/Textures/" + name)

    create_material("M_Solid", roughness=0.55, metallic=0.0, emissive_intensity=0.0)
    create_material("M_Road", diffuse_path=tex("T_Road"), normal_path=tex("T_Road_N"), roughness=0.85)
    create_material("M_Asphalt", diffuse_path=tex("T_Asphalt"), normal_path=tex("T_Asphalt_N"), roughness=0.88)
    create_material("M_Concrete", diffuse_path=tex("T_Concrete"), normal_path=tex("T_Concrete_N"), roughness=0.9)
    create_material("M_Grass", diffuse_path=tex("T_Grass"), normal_path=tex("T_Grass_N"), roughness=0.95)
    create_material("M_Roof", diffuse_path=tex("T_Roof"), normal_path=tex("T_Roof_N"), roughness=0.95)
    for suffix in "ABCD":
        create_material(
            "M_Facade" + suffix,
            diffuse_path=tex("T_Facade%s_D" % suffix),
            emissive_path=tex("T_Facade%s_E" % suffix),
            roughness=0.75,
            emissive_intensity=0.18,
        )

    build_level()
    patch_default_engine(root)

    log("=== DONE. Press Play in the editor, then START ENGINE. ===")
    warn("If Play spawns you in an empty template room, you are in the wrong map - "
         "open /Game/Maps/NeonCity and press Play there.")


try:
    main()
except Exception as exc:
    import traceback
    unreal.log_error("[NeonGen] FAILED: %s" % exc)
    traceback.print_exc()
