"""Ossos novos do esqueleto do soldado (2026-11-30): spine_04 e os ossos de torcao do braco e do antebraco.

Medidas da referencia (so os dados; nomes nossos):
  - a coluna dela tem 4 segmentos; o de cima segura o pescoco e as claviculas;
  - o osso de torcao do braco fica a 33% do umero (do ombro para o cotovelo) e o do antebraco a 33% do antebraco;
  - nas animacoes dela os ossos de torcao ficam parados: o giro e calculado no jogo. Aqui e igual: o jogo
    (EAWAnimInstance, fim do Evaluate) calcula a torcao em cima da pose final; as animacoes nao mudam.

Os ossos novos entram SEM mudar a pose de repouso de nenhum osso antigo:
  - spine_04 nasce na metade de cima do spine_03, na mesma direcao e rolagem; neck_01 e as claviculas passam a ser filhos
    dele. Sem chave nas animacoes ele fica parado (identidade) e o corpo deforma igual a antes;
  - upperarm_twist_l/r e lowerarm_twist_l/r sao filhos (folhas) do braco e do antebraco, com a mesma orientacao do pai.
  (Mover as juntas antigas para as fracoes da referencia fica para depois: muda alcance, camera de 1a pessoa e o mosquete.)

Uso (Blender 5.3, em segundo plano):
  blender -b Modelos/Soldado.blend --python Modelos/animacoes/ossos_novos.py -- aplicar      (ossos + pesos; salva)
  blender -b Modelos/Soldado.blend --python Modelos/animacoes/ossos_novos.py -- exportar     (SK_Soldado, armas, pecas)
  blender -b Modelos/animacoes/dados/Combate.blend --python Modelos/animacoes/ossos_novos.py -- ossos   (so os ossos; salva)
  blender -b <arquivo> --python Modelos/animacoes/ossos_novos.py -- previa <acao> <quadro> [<acao> <quadro>...]
"""
import bpy, os, sys, math
from mathutils import Vector, Quaternion, Matrix

AQUI = os.path.dirname(os.path.abspath(__file__))
EXPORT = os.path.normpath(os.path.join(AQUI, "..", "Export"))

SPINE_CORTE = 0.5          # spine_04 nasce na metade do spine_03
TORCAO_POS = 0.33          # posicao dos ossos de torcao ao longo do osso (referencia)
# Fracao do giro que cada osso de torcao recebe (a mesma do jogo, EAWAnimInstance.cpp):
#  antebraco: +70% do giro da mao em volta do eixo do antebraco;  braco: -50% do giro do proprio braco (segura o ombro).
FRAC_ANTEBRACO = 0.70
FRAC_BRACO = -0.50

NOVOS = ["spine_04", "upperarm_twist_l", "upperarm_twist_r", "lowerarm_twist_l", "lowerarm_twist_r"]


def armadura():
    for nome in ("SK_Soldado", "Armature"):
        ob = bpy.data.objects.get(nome)
        if ob and ob.type == 'ARMATURE':
            return ob
    return next(o for o in bpy.data.objects if o.type == 'ARMATURE' and "spine_03" in o.data.bones)


def adicionar_ossos(arm):
    """Cria os 5 ossos (se ainda nao existem). Nao muda a pose de repouso dos ossos antigos."""
    if all(n in arm.data.bones for n in NOVOS):
        return False
    antes = {b.name: b.matrix_local.copy() for b in arm.data.bones}
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    vis = arm.hide_get(), arm.hide_viewport
    arm.hide_set(False); arm.hide_viewport = False
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.data.edit_bones
    if "spine_04" not in eb:
        s3 = eb["spine_03"]
        meio = s3.head.lerp(s3.tail, SPINE_CORTE)
        s4 = eb.new("spine_04")
        s4.head = meio.copy(); s4.tail = s3.tail.copy(); s4.roll = s3.roll
        s4.parent = s3; s4.use_connect = False; s4.use_deform = True
        s3.tail = meio.copy()        # mesma direcao e rolagem: a orientacao do spine_03 nao muda
        for filho in ("neck_01", "clavicle_l", "clavicle_r"):
            eb[filho].use_connect = False
            eb[filho].parent = s4
    for lado in "lr":
        for pai, nome in (("upperarm_" + lado, "upperarm_twist_" + lado), ("lowerarm_" + lado, "lowerarm_twist_" + lado)):
            if nome in eb:
                continue
            p = eb[pai]
            h = p.head.lerp(p.tail, TORCAO_POS)
            b = eb.new(nome)
            b.head = h; b.tail = h + (p.tail - p.head) * 0.25; b.roll = p.roll
            b.parent = p; b.use_connect = False; b.use_deform = True
    bpy.ops.object.mode_set(mode='OBJECT')
    arm.hide_set(vis[0]); arm.hide_viewport = vis[1]
    # Conferencia: nenhum osso antigo pode ter mudado de lugar ou de orientacao na pose de repouso.
    pior = 0.0
    for nome, m in antes.items():
        n = arm.data.bones[nome].matrix_local
        pior = max(pior, (n.translation - m.translation).length * 100.0,
                   math.degrees(n.to_quaternion().rotation_difference(m.to_quaternion()).angle))
    print("OSSOS_NOVOS: criados; maior diferenca nos ossos antigos = %.4f (cm ou graus)" % pior)
    assert pior < 0.01, "a pose de repouso mudou"
    for nome in NOVOS:   # as acoes antigas nao tem chave nos ossos novos: ficam na identidade
        pb = arm.pose.bones[nome]
        pb.rotation_mode = 'QUATERNION'
        pb.location = (0, 0, 0); pb.rotation_quaternion = (1, 0, 0, 0); pb.scale = (1, 1, 1)
    return True


def _suave(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3.0 - 2.0 * t)


def dividir_pesos(ob, arm):
    """Divide os pesos antigos entre o osso antigo e o osso novo, pela posicao do vertice na pose de repouso:
    antebraco -> lowerarm_twist cresce do cotovelo (0) ao pulso (1); braco -> upperarm_twist forte perto do ombro;
    spine_03 -> spine_04 na metade de cima do peito."""
    grupos = ob.vertex_groups
    for nome in NOVOS:
        if nome not in grupos:
            grupos.new(name=nome)
    gi = {g.name: g.index for g in grupos}
    B = {b.name: (arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local) for b in arm.data.bones}
    mw = ob.matrix_world
    regras = []
    for lado in "lr":
        regras.append(("lowerarm_" + lado, "lowerarm_twist_" + lado, B["lowerarm_" + lado][0], B["hand_" + lado][0],
                       lambda t: _suave(0.10, 0.92, t)))
        regras.append(("upperarm_" + lado, "upperarm_twist_" + lado, B["upperarm_" + lado][0], B["lowerarm_" + lado][0],
                       lambda t: 1.0 - _suave(0.20, 0.70, t)))
    regras.append(("spine_03", "spine_04", B["spine_03"][0], B["neck_01"][0], lambda t: _suave(0.35, 0.75, t)))
    mudou = {r[1]: 0 for r in regras}
    for v in ob.data.vertices:
        pesos = {g.group: g.weight for g in v.groups}
        p = mw @ v.co
        for velho, novo, a, b, fn in regras:
            iv = gi.get(velho)
            if iv is None or pesos.get(iv, 0.0) <= 0.0:
                continue
            eixo = b - a
            t = (p - a).dot(eixo) / eixo.length_squared
            parte = pesos[iv] * fn(t)
            if parte < 1e-4:
                continue
            grupos[velho].add([v.index], pesos[iv] - parte, 'REPLACE')
            grupos[novo].add([v.index], pesos.get(gi[novo], 0.0) + parte, 'REPLACE')
            mudou[novo] += 1
    print("OSSOS_NOVOS: pesos divididos em %s: %s" % (ob.name, mudou))


# ------------------------------------------------------------------ torcao (mesma conta do jogo; so para a previa)
def _giro_em(q, eixo):
    """Angulo (graus) da parte de giro de q em volta do eixo (decomposicao giro-balanco), em (-180, 180]."""
    proj = Vector((q.x, q.y, q.z)).dot(eixo)
    a = 2.0 * math.atan2(proj, q.w)
    return math.degrees((a + math.pi) % (2 * math.pi) - math.pi)


def aplicar_torcao(arm):
    """Poe os ossos de torcao na pose atual (Blender: eixo do osso = Y local). Devolve os angulos usados."""
    pb = arm.pose.bones
    res = {}
    for lado in "lr":
        la, h = pb["lowerarm_" + lado], pb["hand_" + lado]
        Mp = (la.matrix.inverted() @ h.matrix).to_quaternion()
        Mr = (la.bone.matrix_local.inverted() @ h.bone.matrix_local)
        D = Mp @ Mr.to_quaternion().inverted()
        A = Mr.translation.normalized()
        th = _giro_em(D, A)
        tw = pb["lowerarm_twist_" + lado]
        tw.rotation_mode = 'QUATERNION'
        tw.rotation_quaternion = Quaternion(A, math.radians(FRAC_ANTEBRACO * th))
        ua = pb["upperarm_" + lado]
        Dl = ua.matrix_basis.to_quaternion()
        a = (ua.bone.matrix_local.inverted() @ pb["lowerarm_" + lado].bone.matrix_local).translation.normalized()
        thu = _giro_em(Dl, a)
        tu = pb["upperarm_twist_" + lado]
        tu.rotation_mode = 'QUATERNION'
        tu.rotation_quaternion = Quaternion(a, math.radians(FRAC_BRACO * thu))
        res[lado] = (round(th), round(thu))
    bpy.context.view_layer.update()
    return res


# ------------------------------------------------------------------ exportacao das fontes do Unreal
def _exportar(objs, caminho, anim):
    arm = armadura()
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    nome = arm.name
    arm.name = "Armature"
    arm.select_set(True)
    for o in objs:
        o.hide_set(False); o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    try:
        bpy.ops.export_scene.fbx(filepath=caminho, use_selection=True, object_types={'ARMATURE', 'MESH'},
                                 apply_scale_options='FBX_SCALE_ALL', global_scale=1.0, apply_unit_scale=True,
                                 use_armature_deform_only=True, add_leaf_bones=False, bake_anim=anim,
                                 bake_anim_use_all_actions=anim, bake_anim_use_nla_strips=False, bake_anim_step=1.0,
                                 bake_anim_simplify_factor=0.0, bake_anim_force_startend_keying=True,
                                 mesh_smooth_type='FACE', use_mesh_modifiers=False, use_tspace=False)
    finally:
        arm.name = nome
    print("OSSOS_NOVOS: exportado", caminho)


def _peca(ob, osso, nome):
    import bmesh
    arm = armadura()
    sub = set()

    def junta(b):
        sub.add(b.name)
        for c in b.children:
            junta(c)
    junta(arm.data.bones[osso])
    gi = {g.index: g.name for g in ob.vertex_groups}
    dentro = [sum(g.weight for g in v.groups if gi[g.group] in sub) > 0.5 for v in ob.data.vertices]
    bm = bmesh.new(); bm.from_mesh(ob.data); bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if not all(dentro[v.index] for v in f.verts)], context='FACES')
    me = bpy.data.meshes.new(nome); bm.to_mesh(me); bm.free()
    po = bpy.data.objects.new(nome, me)
    bpy.context.scene.collection.objects.link(po)
    for g in ob.vertex_groups:
        po.vertex_groups.new(name=g.name)
    po.parent = arm
    po.matrix_world = ob.matrix_world.copy()   # o corpo antigo tem escala 0,01 no objeto (malha em cm)
    po.modifiers.new("Armature", 'ARMATURE').object = arm
    # so os ossos do membro (os outros ficam parados na peca e esticavam a malha)
    gi2 = {g.index: g.name for g in po.vertex_groups}
    for v in po.data.vertices:
        dentro = [(g.group, g.weight) for g in v.groups if gi2[g.group] in sub]
        tot = sum(w for _, w in dentro)
        for g in [g.group for g in v.groups if gi2[g.group] not in sub]:
            po.vertex_groups[g].remove([v.index])
        if tot > 1e-6:
            for gidx, w in dentro:
                po.vertex_groups[gidx].add([v.index], w / tot, 'REPLACE')
    return po


def modo_fk(arm):
    """Toca as animacoes assadas: restricoes de IK desligadas (como o rig_mode("fk") da eaw_lib)."""
    for p in arm.pose.bones:
        for c in p.constraints:
            c.mute = True
    bpy.context.view_layer.update()


def exportar_pecas_antigas():
    arm = armadura()
    arm.animation_data.action = None
    base = bpy.data.objects["Alpha_Surface"]
    for nome, osso in (("Cabeca", "neck_01"), ("BracoE", "upperarm_l"), ("BracoD", "upperarm_r"), ("PernaE", "calf_l"), ("PernaD", "calf_r")):
        po = _peca(base, osso, "SK_Peca_" + nome)
        _exportar([po], os.path.join(EXPORT, "SK_Peca_%s.fbx" % nome), False)


def exportar_base():
    arm = armadura()
    arm.data.pose_position = 'POSE'
    modo_fk(arm)
    corpo = [bpy.data.objects[n] for n in ("Alpha_Surface", "Alpha_Joints", "SKM_Sabre_Mao")]
    _exportar(corpo, os.path.join(EXPORT, "SK_Soldado.fbx"), True)
    arm.animation_data.action = None
    for nome, malha in (("SK_Arma_Sabre", "SKM_Sabre_Mao"), ("SK_Arma_Mosquete", "SKM_Mosquete"), ("SK_Arma_Faca", "SKM_Faca"),
                        ("SK_Arma_Machado", "SKM_Machado"), ("SK_Arma_Pistola", "SKM_Pistola")):
        _exportar([bpy.data.objects[malha]], os.path.join(EXPORT, nome + ".fbx"), False)
    # pecas do corpo antigo (reserva do jogo quando nao ha farda): mesma regra das pecas das fardas
    exportar_pecas_antigas()


def previa(pares):
    """Renderiza a malha (com a torcao do jogo) nas acoes/quadros pedidos: frente e perto do braco."""
    arm = armadura()
    modo_fk(arm)
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.show_cavity = True
    sc.render.resolution_x, sc.render.resolution_y = 700, 700
    pasta = os.path.join(AQUI, "dados", "torcao"); os.makedirs(pasta, exist_ok=True)
    cam = bpy.data.objects.get("CAM_PREVIA")
    if cam is None:
        cam = bpy.data.objects.new("CAM_PREVIA", bpy.data.cameras.new("CAM_PREVIA"))
        sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.lens = 50
    for i in range(0, len(pares), 2):
        acao, quadro = pares[i], float(pares[i + 1])
        arm.animation_data.action = bpy.data.actions[acao]
        for modo in ("sem", "com"):
            sc.frame_set(int(quadro))
            if modo == "com":
                ang = aplicar_torcao(arm)
            else:
                for n in NOVOS:
                    arm.pose.bones[n].rotation_quaternion = (1, 0, 0, 0)
                bpy.context.view_layer.update(); ang = {}
            h = arm.matrix_world @ arm.pose.bones["lowerarm_r"].head
            alvo = h
            cam.location = alvo + Vector((-0.25, -0.85, 0.25))
            cam.rotation_euler = (alvo - cam.location).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = os.path.join(pasta, "%s_%d_%s.png" % (acao, int(quadro), modo))
            bpy.ops.render.render(write_still=True)
            print("PREVIA", acao, quadro, modo, ang)


def medir(filtro=""):
    """Por animacao: maior giro da mao em volta do antebraco, quanto fica no pulso (o resto vai para a pele do antebraco)
    e o maior giro do braco em volta do proprio eixo."""
    import json
    arm = armadura(); modo_fk(arm)
    sc = bpy.context.scene
    out = {}
    for a in bpy.data.actions:
        if not a.name.startswith("AS_") or (filtro and filtro not in a.name):
            continue
        arm.animation_data.action = a
        f0, f1 = [int(round(x)) for x in a.frame_range]
        mx = [0.0, 0.0]
        for f in range(f0, f1 + 1):
            sc.frame_set(f)
            for lado, (th, thu) in aplicar_torcao(arm).items():
                mx[0] = max(mx[0], abs(th)); mx[1] = max(mx[1], abs(thu))
        out[a.name] = {"mao_antebraco": round(mx[0]), "fica_no_pulso": round(mx[0] * (1 - FRAC_ANTEBRACO)),
                       "braco": round(mx[1]), "ombro_pele": round(mx[1] * (1 + FRAC_BRACO))}
    caminho = os.path.join(AQUI, "dados", "torcao_medida.json")
    json.dump(out, open(caminho, "w", encoding="utf-8"), indent=1)
    pior = sorted(out.items(), key=lambda kv: -kv[1]["mao_antebraco"])[:12]
    for n, m in pior:
        print("MEDIDA", n, m)
    print("MEDIDA total", len(out), "acoes ->", caminho)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    etapa = args[0] if args else ""
    if etapa in ("aplicar", "ossos"):
        arm = armadura()
        adicionar_ossos(arm)
        if etapa == "aplicar":
            for ob in bpy.data.objects:
                if ob.type == 'MESH' and any(m.type == 'ARMATURE' and m.object == arm for m in ob.modifiers) \
                        and any(g.name.startswith(("upperarm", "lowerarm", "spine_03")) for g in ob.vertex_groups):
                    dividir_pesos(ob, arm)
        bpy.ops.wm.save_mainfile()
        print("OSSOS_NOVOS: salvo", bpy.data.filepath)
    elif etapa == "exportar":
        exportar_base()
    elif etapa == "pecas":
        exportar_pecas_antigas()
    elif etapa in ("previa", "medir"):
        arm = armadura()
        if adicionar_ossos(arm):        # arquivo sem os ossos (ex.: Combate.blend antigo): so na memoria, nao salva
            for nome in ("Alpha_Surface", "Alpha_Joints"):
                if nome in bpy.data.objects:
                    dividir_pesos(bpy.data.objects[nome], arm)
        if etapa == "previa":
            previa(args[1:])
        else:
            medir(args[1] if len(args) > 1 else "")
