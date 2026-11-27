"""Cria o mapa de teste /Game/Mapas/Teste_Terreno: Landscape de ~1 km com morros, material de grama/terra e grama 3D.
Rodar com o editor FECHADO:
  UE4Editor-Cmd.exe <uproject> -run=pythonscript -script="<este arquivo>" -AllowCommandletRendering
Tudo feito do zero (tufo de grama gerado aqui); texturas do Starter Content da Epic (/Game/StarterContent/Textures).
Medir o peso: ver o cabecalho de EAWBench.h (-EAWBench=0,0.25,0.5,1).
"""
import math
import os
import random
import unreal

PASTA = "/Game/Mapas/Terreno"
MAPA = "/Game/Mapas/Teste_Terreno"
DENSIDADE = 1000.0      # tufos por 100 m2 (= 10 por m2) na densidade 1.0
CORTE = (4000, 6000)    # grama comeca a sumir a 40 m e some a 60 m
lib = unreal.EditorAssetLibrary


def gerar_tufo_obj(caminho, laminas=22, seed=7):
    """Tufo com ~22 folhas curvas (4 segmentos cada, ponta fina). U = altura (0 base, 1 ponta)."""
    rnd = random.Random(seed)
    v, vt, vn, f = [], [], [], []
    for _ in range(laminas):
        ang = rnd.uniform(0, 2 * math.pi)
        r0 = rnd.uniform(0, 12.0)
        bx, by = math.cos(ang) * r0, math.sin(ang) * r0
        altura = rnd.uniform(16, 40)
        largura = rnd.uniform(2.2, 3.6)
        dobra = rnd.uniform(4, 13)                    # quanto a ponta tomba para fora
        face = ang + math.pi / 2 + rnd.uniform(-0.6, 0.6)
        sx, sy = math.cos(face), math.sin(face)       # direcao da largura
        ox, oy = math.cos(ang), math.sin(ang)         # direcao em que tomba
        segs = 4
        base = len(v)
        for i in range(segs + 1):
            t = i / segs
            w = largura * (1 - t) ** 0.8 * 0.5 + 0.03
            cx = bx + ox * dobra * t * t
            cy = by + oy * dobra * t * t
            cz = altura * (t - 0.12 * t * t)
            for lado in (-1, 1):
                v.append((cx + sx * w * lado, cy + sy * w * lado, cz))
                vt.append((t, 0.5 + 0.5 * lado))
                # normal ~ para cima (luz suave como grama de verdade), um pouco para o lado em que tomba
                nx, ny, nz = ox * 0.25, oy * 0.25, 1.0
                l = math.sqrt(nx * nx + ny * ny + nz * nz)
                vn.append((nx / l, ny / l, nz / l))
        for i in range(segs):
            a, b, c, d = base + 2 * i, base + 2 * i + 1, base + 2 * i + 3, base + 2 * i + 2
            f.append((a, b, c))
            f.append((a, c, d))
    with open(caminho, "w") as o:
        for x, y, z in v:
            o.write("v %.3f %.3f %.3f\n" % (x, -y, z))   # OBJ do UE: Y invertido
        for a, b in vt:
            o.write("vt %.4f %.4f\n" % (a, b))
        for x, y, z in vn:
            o.write("vn %.4f %.4f %.4f\n" % (x, -y, z))
        for a, b, c in f:
            a, b, c = a + 1, b + 1, c + 1
            o.write("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % (a, a, a, c, c, c, b, b, b))
    return len(f)


def apagar(caminho):
    if lib.does_asset_exist(caminho):
        lib.delete_asset(caminho)


# --- mapa novo ---------------------------------------------------------------------------------------------
for a in ("/SM_Tufo_Grama", "/M_Grama", "/LGT_Grama", "/M_Terreno"):
    apagar(PASTA + a)
# mapa: o .umap antigo precisa ser apagado ANTES de abrir o commandlet (o registro de assets le o disco na partida;
# se o mapa ja existir o new_level falha e os atores iriam para um mundo sem nome).
umap = os.path.join(unreal.Paths.project_content_dir(), "Mapas", "Teste_Terreno.umap")
if os.path.exists(umap):
    os.remove(umap)
if not unreal.EditorLevelLibrary.new_level(MAPA):
    raise RuntimeError("new_level falhou")

# --- tufo de grama -----------------------------------------------------------------------------------------
obj = os.path.join(unreal.Paths.project_saved_dir(), "SM_Tufo_Grama.obj")
tris = gerar_tufo_obj(obj)
ui = unreal.FbxImportUI()
ui.import_mesh = True
ui.import_materials = False
ui.import_textures = False
ui.import_as_skeletal = False
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
ui.static_mesh_import_data.combine_meshes = True
ui.static_mesh_import_data.auto_generate_collision = False
ui.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
task = unreal.AssetImportTask()
task.filename = obj
task.destination_path = PASTA
task.destination_name = "SM_Tufo_Grama"
task.automated = True
task.replace_existing = True
task.save = False
task.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
malha = lib.load_asset(PASTA + "/SM_Tufo_Grama")

mat_grama = unreal.EAWEditorTools.criar_material_grama(PASTA + "/M_Grama")
sm = malha.get_editor_property("static_materials")
sm[0].set_editor_property("material_interface", mat_grama)
malha.set_editor_property("static_materials", sm)
# LODs: 100% / 45% (tela 0.25) / 15% (tela 0.08)
opc = unreal.EditorScriptingMeshReductionOptions()
opc.auto_compute_lod_screen_size = False
opc.reduction_settings = [
    unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
    unreal.EditorScriptingMeshReductionSettings(0.45, 0.25),
    unreal.EditorScriptingMeshReductionSettings(0.15, 0.08),
]
lods = unreal.EditorStaticMeshLibrary.set_lods(malha, opc)
unreal.log("TERRENO: tufo %d triangulos, %d LODs" % (tris, lods))

tipo = unreal.EAWEditorTools.criar_tipo_grama(PASTA + "/LGT_Grama", malha, mat_grama, DENSIDADE, CORTE[0], CORTE[1])
mat_terreno = unreal.EAWEditorTools.criar_material_terreno(PASTA + "/M_Terreno", tipo)

# --- terreno: 8 x 8 componentes de 126 m = 1008 m ----------------------------------------------------------
unreal.log("TERRENO: " + unreal.EAWEditorTools.criar_terreno(mat_terreno, 8, 900.0))

# --- luz, ceu, neblina, ponto de nascimento ----------------------------------------------------------------
ell = unreal.EditorLevelLibrary
sol = ell.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -35, 40))
sc = sol.get_component_by_class(unreal.DirectionalLightComponent)
sc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
sc.set_editor_property("intensity", 8.0)
sc.set_editor_property("used_as_atmosphere_sun_light", True)
sc.set_editor_property("dynamic_shadow_distance_movable_light", 8000.0)
ell.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
ceu = ell.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500))
cc = ceu.get_component_by_class(unreal.SkyLightComponent)
cc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
cc.set_editor_property("real_time_capture", True)
nev = ell.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
nev.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.008)
ell.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 120), unreal.Rotator(0, 0, 0))

# mapas de grama (precisa de -AllowCommandletRendering; sem eles a grama nao nasce no jogo)
unreal.log("TERRENO: mapas de grama desatualizados depois de construir: %d" % unreal.EAWEditorTools.construir_mapas_grama())
if not unreal.EditorLoadingAndSavingUtils.save_map(ell.get_editor_world(), MAPA):
    raise RuntimeError("save_map falhou")
lib.save_directory(PASTA, only_if_is_dirty=False, recursive=True)
unreal.log("TERRENO: mapa salvo em " + MAPA)
