"""Transfere animacoes do Mixamo (baixadas pelo usuario em game/dead, fora do Git) para o nosso esqueleto (2026-11-30).

O nosso esqueleto nasceu do Y Bot do Mixamo (mesma pose de repouso, quadril a 0,998 m), com nomes nossos e os ossos novos
(spine_04, torcao). Cada osso mapeado recebe a mesma rotacao no mundo, medida a partir da pose de repouso de cada esqueleto
(rotacao do Mixamo * repouso do Mixamo^-1 * nosso repouso); o quadril tambem recebe o deslocamento. Ossos sem par (spine_04,
torcao, armas) ficam parados em relacao ao pai.

Uso: blender -b Modelos/Soldado.blend --python Modelos/animacoes/mixamo_transferir.py
Saida: Modelos/Export/AS_Mortes.fbx (para o Scripts/import_mortes.py) e Modelos/animacoes/dados/Mortes.blend.
"""
import bpy, os, sys
from mathutils import Matrix, Quaternion, Vector

AQUI = os.path.dirname(os.path.abspath(__file__))
DEAD = os.path.normpath(os.path.join(AQUI, "..", "..", "dead"))
EXPORT = os.path.normpath(os.path.join(AQUI, "..", "Export"))

# arquivo -> nome nosso (laco = animacao que repete)
ANIMS = {
    "Morterapidapordirecao/StandingReact DeathForward_skin.fbx": "AS_Morte_Frente",     # golpe por tras: cai de frente
    "Morterapidapordirecao/Standing React Death Backward.fbx": "AS_Morte_Costas",       # golpe de frente: cai de costas
    "Morterapidapordirecao/Standing React Death Left.fbx": "AS_Morte_Esq",              # cai para a esquerda
    "Morterapidapordirecao/Standing React Death Right.fbx": "AS_Morte_Dir",             # cai para a direita
    "agachado/Crouch Death_withskin.fbx": "AS_Morte_Agachado",
    "agachado/Death Crouching Headshot Front.fbx": "AS_Morte_AgachadoCabeca",
    "agachado/Hit Reaction.fbx": "AS_Reacao_Agachado",
    "agachado/Rifle Kneel Hit To Back.fbx": "AS_Reacao_AjoelhadoCostas",
    "agonizando/Falling Down.fbx": "AS_Agonia_Queda",
    "agonizando/Shoulder Hit And Fall.fbx": "AS_Agonia_QuedaOmbro",
    "agonizando/Writhing In Pain.fbx": "AS_Agonia_Contorcendo",
    "agonizando/Laying Moaning.fbx": "AS_Agonia_Gemendo",
    "agonizando/Convulsing.fbx": "AS_Agonia_Convulsao",
    "agonizando/Laying Breathless.fbx": "AS_Agonia_SemFolego",
    "agonizando/Dying.fbx": "AS_Agonia_Morrendo",
}

MAPA = {"Hips": "pelvis", "Spine": "spine_01", "Spine1": "spine_02", "Spine2": "spine_03", "Neck": "neck_01", "Head": "head"}
for L, s in (("Left", "l"), ("Right", "r")):
    MAPA.update({f"{L}Shoulder": f"clavicle_{s}", f"{L}Arm": f"upperarm_{s}", f"{L}ForeArm": f"lowerarm_{s}", f"{L}Hand": f"hand_{s}",
                 f"{L}UpLeg": f"thigh_{s}", f"{L}Leg": f"calf_{s}", f"{L}Foot": f"foot_{s}", f"{L}ToeBase": f"ball_{s}"})
    for dedo, nosso in (("Thumb", "thumb"), ("Index", "index"), ("Middle", "middle"), ("Ring", "ring"), ("Pinky", "pinky")):
        for k in (1, 2, 3):
            MAPA[f"{L}Hand{dedo}{k}"] = f"{nosso}_0{k}_{s}"


# Laco que comeca onde a queda termina: o quadril do laco e deslocado (no chao) para o ponto final da queda,
# senao o corpo "pula" na troca (a queda anda ~1,5 m para tras; o laco fica parado na origem).
LACO_APOS = {"AS_Agonia_Contorcendo": "AS_Agonia_QuedaOmbro"}
FIM_POSE = {}   # nome -> {osso: posicao no mundo no ultimo quadro}


def nosso_arm():
    return bpy.data.objects["SK_Soldado"]


def transferir(caminho, nome):
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=caminho)
    novos = [o for o in bpy.data.objects if o not in antes]
    mix = next(o for o in novos if o.type == 'ARMATURE')
    acao = mix.animation_data.action
    f0, f1 = [int(round(x)) for x in acao.frame_range]
    arm = nosso_arm()
    for pbn in arm.pose.bones:
        for c in pbn.constraints:
            c.mute = True
    pref = "mixamorig:"
    MW, AW = mix.matrix_world, arm.matrix_world
    rest_mix = {k: (MW @ mix.data.bones[pref + k].matrix_local) for k in MAPA if pref + k in mix.data.bones}
    rest_nos = {b.name: (AW @ b.matrix_local) for b in arm.data.bones}
    # ordem: pais antes dos filhos
    ordem = []
    def vis(b):
        ordem.append(b)
        for c in b.children: vis(c)
    for b in arm.data.bones:
        if b.parent is None: vis(b)
    inv = {v: k for k, v in MAPA.items()}
    nova = bpy.data.actions.new(nome)
    nova.use_fake_user = True   # senao o .blend so guarda a acao ativa
    arm.animation_data_create(); arm.animation_data.action = nova
    sc = bpy.context.scene
    quadros = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        P = {}   # pose no espaco do nosso esqueleto (armature space)
        for b in ordem:
            if b.name in inv and inv[b.name] in rest_mix:
                k = inv[b.name]
                Wm = MW @ mix.pose.bones[pref + k].matrix
                rot = (Wm.to_quaternion() @ rest_mix[k].to_quaternion().inverted() @ rest_nos[b.name].to_quaternion()).normalized()
                if b.parent is None or b.name == "pelvis":
                    pos = rest_nos[b.name].translation + (Wm.translation - rest_mix[k].translation)
                else:
                    pai = P[b.parent.name]
                    rel = b.parent.matrix_local.inverted() @ b.matrix_local
                    pos = AW @ (pai @ rel).translation
                Wt = Matrix.Translation(pos) @ rot.to_matrix().to_4x4()
                P[b.name] = AW.inverted() @ Wt
            else:
                P[b.name] = (P[b.parent.name] @ (b.parent.matrix_local.inverted() @ b.matrix_local)) if b.parent else b.matrix_local.copy()
        quadros.append((f, P))
    # Algumas animacoes deitadas do Mixamo vem sem a altura do quadril (corpo flutuando): encosta no chao.
    # Junta mais baixa do clipe inteiro fica a ~9 cm (altura do osso dentro do corpo deitado, como nas outras quedas).
    zmin = min((AW @ P[n].translation).z for _, P in quadros for n in P if n in inv)
    dz = (zmin - 0.09) if zmin > 0.3 else 0.0
    if dz:
        print("MIXAMO", nome, "encostado no chao: desce %.2f m" % dz, flush=True)
        desce = AW.inverted().to_3x3() @ Vector((0, 0, -dz))
        for _, P in quadros:
            for n in P: P[n].translation += desce
    if nome in LACO_APOS and LACO_APOS[nome] in FIM_POSE:
        fim = FIM_POSE[LACO_APOS[nome]]
        ini = AW @ quadros[0][1]["pelvis"].translation
        off = Vector((fim["pelvis"].x - ini.x, fim["pelvis"].y - ini.y, 0.0))
        loc = AW.inverted().to_3x3() @ off
        for _, P in quadros:
            for n in P: P[n].translation += loc
        dif = max(((AW @ quadros[0][1][n].translation) - fim[n]).length for n in fim)
        print("MIXAMO", nome, "comeca no fim de", LACO_APOS[nome], "desloc %.2f %.2f m; maior diferenca de junta %.3f m" % (off.x, off.y, dif), flush=True)
    FIM_POSE[nome] = {n: (AW @ quadros[-1][1][n].translation) for n in inv}
    for f, P in quadros:
        for b in ordem:
            pbn = arm.pose.bones[b.name]
            if b.parent:
                basis = (b.parent.matrix_local.inverted() @ b.matrix_local).inverted() @ (P[b.parent.name].inverted() @ P[b.name])
            else:
                basis = b.matrix_local.inverted() @ P[b.name]
            loc, q, _ = basis.decompose()
            pbn.rotation_mode = 'QUATERNION'
            pbn.location = loc; pbn.rotation_quaternion = q
            pbn.keyframe_insert("location", frame=f - f0 + 1); pbn.keyframe_insert("rotation_quaternion", frame=f - f0 + 1)
    for fc in (nova.fcurves if hasattr(nova, "fcurves") else []):
        for kp in fc.keyframe_points: kp.interpolation = "LINEAR"
    # limpa o que veio do FBX
    for o in novos:
        bpy.data.objects.remove(o, do_unlink=True)
    for a in list(bpy.data.actions):
        if a.users == 0 and a is not nova and ("mixamo" in a.name.lower() or "Armature" in a.name):
            bpy.data.actions.remove(a)
    print("MIXAMO", nome, "quadros", f1 - f0 + 1, flush=True)
    return nova


def main():
    feitas = []
    for rel, nome in ANIMS.items():
        cam = os.path.join(DEAD, rel)
        if not os.path.exists(cam):
            print("MIXAMO falta", cam); continue
        feitas.append(transferir(cam, nome))
    arm = nosso_arm()
    keep = {a.name for a in feitas}
    for a in list(bpy.data.actions):
        if a.name not in keep:
            bpy.data.actions.remove(a)
    for o in bpy.context.view_layer.objects: o.select_set(False)
    arm.select_set(True); bpy.context.view_layer.objects.active = arm
    arm.animation_data.action = feitas[0]
    nome0 = arm.name; arm.name = "Armature"
    try:
        out = os.path.join(EXPORT, "AS_Mortes.fbx")
        bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={'ARMATURE'},
                                 apply_scale_options='FBX_SCALE_ALL', global_scale=1.0, apply_unit_scale=True,
                                 use_armature_deform_only=True, add_leaf_bones=False, bake_anim=True,
                                 bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False, bake_anim_step=1.0,
                                 bake_anim_simplify_factor=0.0, bake_anim_force_startend_keying=True)
        print("EXPORTADO", out, len(feitas))
    finally:
        arm.name = nome0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AQUI, "dados", "Mortes.blend"), copy=True)


main()
