"""Importa as mortes e a agonia (Mixamo transferido para o nosso esqueleto) para /Game/Personagem/Mortes.
Pasta propria: o import_combate.py apaga /Game/Personagem/Combate inteira, entao as mortes ficam fora dela.
Gerar antes no Blender: Modelos/animacoes/mixamo_transferir.py -> Modelos/Export/AS_Mortes.fbx
Rodar (editor FECHADO): UE4Editor-Cmd.exe <uproject> -run=pythonscript -script="<este arquivo>"
"""
import unreal

FBX = r"C:\Users\allys\Desktop\Projeto\game\Modelos\Export\AS_Mortes.fbx"
DEST = "/Game/Personagem/Mortes"
lib = unreal.EditorAssetLibrary
skel = lib.load_asset("/Game/Personagem/SK_Soldado_Skeleton")

ui = unreal.FbxImportUI()
ui.import_mesh = False
ui.import_as_skeletal = True
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION
ui.import_animations = True
ui.import_materials = False
ui.import_textures = False
ui.create_physics_asset = False
ui.skeleton = skel
ui.anim_sequence_import_data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
ui.anim_sequence_import_data.set_editor_property("import_bone_tracks", True)
ui.anim_sequence_import_data.set_editor_property("import_uniform_scale", 100.0)

task = unreal.AssetImportTask()
task.filename = FBX
task.destination_path = DEST
task.automated = True
task.replace_existing = True
task.save = True
task.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

# "AS_Mortes_Armature_AS_Morte_Frente" -> "AS_Morte_Frente"
for path in lib.list_assets(DEST, recursive=False):
    name = path.split(".")[-1]
    if "Armature_AS_" in name:
        new = DEST + "/" + name[name.index("Armature_AS_") + len("Armature_"):]
        if lib.does_asset_exist(new):
            lib.delete_asset(new)
        lib.rename_asset(path, new)
n = 0
for path in lib.list_assets(DEST, recursive=False):
    a = lib.load_asset(path)
    if isinstance(a, unreal.AnimSequence):
        n += 1
        unreal.log("MORTES: %s | %.2f s" % (path, a.sequence_length))
unreal.log("MORTES: %d animacoes em %s" % (n, DEST))
lib.save_directory(DEST)
