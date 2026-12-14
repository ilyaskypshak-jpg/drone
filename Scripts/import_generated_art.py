import os
import unreal

project_dir = unreal.Paths.project_dir()
source_dir = os.path.join(project_dir, "Content", "Generated", "SourceTextures")
texture_path = "/Game/Generated/Textures"
material_path = "/Game/Generated/Materials"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_texture(name):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(source_dir, name + ".png")
    task.destination_path = texture_path
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    return unreal.load_asset(texture_path + "/" + name)


def make_material(name, texture, roughness=0.78, emissive=False):
    package = material_path + "/" + name
    existing = unreal.load_asset(package)
    material = existing or asset_tools.create_asset(
        name, material_path, unreal.Material, unreal.MaterialFactoryNew()
    )
    unreal.MaterialEditingLibrary.delete_all_material_expressions(material)
    sample = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionTextureSample, -420, -20
    )
    sample.texture = texture
    unreal.MaterialEditingLibrary.connect_material_property(
        sample, "RGB", unreal.MaterialProperty.MP_BASE_COLOR
    )
    scalar = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, -220, 190
    )
    scalar.r = roughness
    unreal.MaterialEditingLibrary.connect_material_property(
        scalar, "", unreal.MaterialProperty.MP_ROUGHNESS
    )
    if emissive:
        unreal.MaterialEditingLibrary.connect_material_property(
            sample, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR
        )
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)


ground = import_texture("T_Ground")
building = import_texture("T_Building")
hazard = import_texture("T_Hazard")
helicopter = import_texture("T_Helicopter")
make_material("M_Ground", ground, 0.9)
make_material("M_Building", building, 0.7)
make_material("M_Hazard", hazard, 0.6, True)
make_material("M_Helicopter", helicopter, 0.52)
unreal.EditorAssetLibrary.save_directory("/Game/Generated")
unreal.log("RESCUE DRONE GENERATED ART IMPORT COMPLETE")
