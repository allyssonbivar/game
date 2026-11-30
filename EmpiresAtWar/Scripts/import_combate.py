"""Importa as animacoes de combate (ataques, defesas, reacoes, esquivas e pontes de combo de todas as armas brancas
e do desarmado) para /Game/Personagem/Combate, no esqueleto do soldado que ja existe. Nao mexe em mais nada.
Gerar antes no Blender: Modelos/animacoes/combate_completo.py (etapas gerar e exportar) -> Modelos/Export/AS_Combate.fbx
Rodar (editor FECHADO): UE4Editor-Cmd.exe <uproject> -run=pythonscript -script="<este arquivo>"
"""
import unreal

FBX = r"C:\Users\allys\Desktop\Projeto\game\Modelos\Export\AS_Combate.fbx"
DEST = "/Game/Personagem/Combate"
lib = unreal.EditorAssetLibrary

if lib.does_directory_exist(DEST):
    lib.delete_directory(DEST)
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
# mesma receita do import_soldado.py: FBX em metros (FBX_SCALE_ALL) -> x100 = centimetros
ui.anim_sequence_import_data.set_editor_property("import_uniform_scale", 100.0)

task = unreal.AssetImportTask()
task.filename = FBX
task.destination_path = DEST
task.automated = True
task.replace_existing = True
task.save = True
task.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

# nomes curtos: o FBX chega como "AS_Combate_Armature_AS_Faca_Corte_Esq" -> "AS_Faca_Corte_Esq"
n = 0
for path in lib.list_assets(DEST, recursive=False):
    name = path.split(".")[-1]
    if "Armature_AS_" in name:
        new = DEST + "/" + name[name.index("Armature_AS_") + len("Armature_"):]
        if lib.does_asset_exist(new):
            lib.delete_asset(new)
        lib.rename_asset(path, new)
for path in lib.list_assets(DEST, recursive=False):
    a = lib.load_asset(path)
    if isinstance(a, unreal.AnimSequence):
        n += 1
        if n <= 5 or n % 100 == 0:
            unreal.log("COMBATE: %s | %.2f s" % (path, a.sequence_length))
unreal.log("COMBATE: %d animacoes em %s" % (n, DEST))
lib.save_directory(DEST)
