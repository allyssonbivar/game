"""Teste: importa o corpo humano novo (SK_CorpoTeste.fbx) usando o MESMO esqueleto do soldado atual,
para as animacoes do sabre tocarem nele. Nao mexe em /Game/Personagem.
Rodar: UE4Editor-Cmd.exe <uproject> -run=pythonscript -script="<este arquivo>"
"""
import unreal

FBX = r"C:\Users\allys\Desktop\Projeto\game\Modelos\corpo\dados\SK_CorpoTeste.fbx"
DEST = "/Game/PersonagemTeste"
SKEL = "/Game/Personagem/SK_Soldado_Skeleton"

lib = unreal.EditorAssetLibrary
skeleton = lib.load_asset(SKEL)
if skeleton is None:
    raise RuntimeError("esqueleto nao encontrado: " + SKEL)

ui = unreal.FbxImportUI()
ui.import_mesh = True
ui.import_as_skeletal = True
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
ui.import_animations = False
ui.import_materials = False
ui.import_textures = False
ui.create_physics_asset = False
ui.skeleton = skeleton
ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
ui.skeletal_mesh_import_data.set_editor_property("update_skeleton_reference_pose", False)
ui.skeletal_mesh_import_data.set_editor_property("import_uniform_scale", 100.0)

task = unreal.AssetImportTask()
task.filename = FBX
task.destination_path = DEST
task.destination_name = "SK_CorpoTeste"
task.automated = True
task.replace_existing = True
task.save = True
task.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
for path in task.imported_object_paths:
    unreal.log("IMPORTADO: " + path)
