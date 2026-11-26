"""Tira a coronha da coxa na guarda da baioneta ANDANDO/AGACHADO (2026-11-26).
No jogo as pernas vem do trote/agachado e o tronco (com o mosquete preso ao peito) da AS_Mosquete_GuardaBaioneta;
a coxa que vai a frente batia na coronha (2-4,6 cm na farda). Aqui:
 1) monta, como o teste_colisao.py, a guarda em camadas com TODOS os quadros de AS_Trote_* e AS_Agachado_* (quadros 1 e
    45 da guarda, por causa da respiracao) e acha o menor giro da arma (em volta de um ponto a PIVO_S m do punho, perto
    da ponta: a silhueta quase nao muda) que deixa a coronha fora da coxa com o raio da roupa (maior entre FR e GB) +
    MARGEM;
 2) aplica esse giro (mundo) na fonte SRC_AS_Mosquete_GuardaBaioneta inteira e nos golpes que comecam e terminam nela,
    com peso 1 onde a arma esta na guarda e caindo a 0 quando ela se afasta 15 cm ou passam 5 quadros da ponta (vale
    o maior; o meio dos golpes nao muda); as maos que
    seguram a arma vao junto; assa de novo (sem passe de mola: nenhuma tinha);
 3) devolve a pose parada e as restricoes e salva.
Uso (Blender em segundo plano):
  blender -b Modelos/Soldado.blend --python Modelos/fardas/corrigir_guarda_baioneta.py -- analisar Modelos/fardas/raios_roupa_max.json
  blender -b Modelos/Soldado.blend --python Modelos/fardas/corrigir_guarda_baioneta.py -- corrigir Modelos/fardas/raios_roupa_max.json
As _FP nao mudam (a 1a pessoa esconde as coxas). O golpe especial nao comeca na guarda e nao e mexido.
O texto eaw_baioneta (G2) recebe o mesmo giro (G2_AJUSTE) para que build_bay() refaca a mesma guarda.
"""
import bpy, sys, json, math
import numpy as np
from mathutils import Vector, Matrix, Quaternion

ARGS = sys.argv[sys.argv.index("--") + 1:]
MODO, RAIOS_JSON = ARGS[0], ARGS[1]
MARGEM = 0.008      # cobre a respiracao da guarda e a diferenca de amostragem do teste
PIVO_S = 1.1        # ponto da arma (m a frente do punho) em volta do qual ela gira
D_CHEIO, D_ZERO = 0.02, 0.15   # peso do ajuste nos golpes: 1 ate 2 cm da guarda, 0 a partir de 15 cm...
K_PONTA = 5.0                  # ...ou, no tempo, caindo de 1 a 0 nos 5 primeiros/ultimos quadros (vale o maior)
GUARDA = "AS_Mosquete_GuardaBaioneta"
GOLPES = ["AS_Mosquete_AparoAlto", "AS_Mosquete_AparoDir", "AS_Mosquete_AparoEsq", "AS_Mosquete_Estocada",
          "AS_Mosquete_EstocadaLonga", "AS_Mosquete_Coronhada", "AS_Mosquete_Bloqueado", "AS_Mosquete_Finta",
          "AS_Mosquete_Chute"]

_pb0 = bpy.data.objects["SK_Soldado"].pose.bones
POSE0 = {p.name: (p.location.copy(), p.rotation_quaternion.copy(), p.rotation_euler.copy(), p.scale.copy()) for p in _pb0}
MUTE0 = {p.name: [c.mute for c in p.constraints] for p in _pb0}
g = {"bpy": bpy}
exec(bpy.data.texts["eaw_rifle_anims"].as_string(), g)
arm, pb, mw = g["arm"], g["pb"], g["mw"]
W, setW, upd = g["W"], g["setW"], g["upd"]
sc = bpy.context.scene
ACAO0 = arm.animation_data.action
QUADRO0 = sc.frame_current
RAIO = json.load(open(RAIOS_JSON))
NB = 12
SEGS = [o + l for l in "lr" for o in ("thigh_", "calf_")]
RIF_REST = g["RIF_REST"]
mosq = bpy.data.objects["SKM_Mosquete"]
_gi = {vg.index: vg.name for vg in mosq.vertex_groups}
PTS = np.array([list(RIF_REST.inverted() @ (mosq.matrix_world @ v.co)) + [1.0] for v in mosq.data.vertices
                if {_gi[e.group]: e.weight for e in v.groups}.get("arma", 0) > 0.99])
RAIOS = np.array([RAIO[n] for n in SEGS])
M4 = lambda M: np.array(M)


# ---------- 1) quadros em camadas (como no jogo e no teste_colisao.py) ----------
TRONCO = set()


def _sub(b):
    TRONCO.add(b.name)
    for c in b.children:
        _sub(c)


_sub(arm.data.bones["spine_01"])
ARMA = {b.name for b in arm.data.bones if b.name.startswith("arma") or b.name == "vareta"}


def pose_de(acao, q):
    arm.animation_data.action = bpy.data.actions[acao]
    sc.frame_set(q)
    upd()
    return ({b.name: b.matrix_basis.copy() for b in pb}, {b.name: b.matrix.copy() for b in pb})


def pernas_np():
    return [(np.array(mw @ pb[n].head), np.array(mw @ pb[n].tail - mw @ pb[n].head)) for n in SEGS]


def quadros_camadas():
    """Lista de (S3l @ S3g^-1 em mundo, arma da guarda em mundo, pernas, nome)."""
    g["rig_mode"]("fk")
    linhas = []
    baixos = sorted(a.name for a in bpy.data.actions if a.name.startswith(("AS_Trote_", "AS_Agachado_")))
    for qg in (1, 45):
        bc, mc = pose_de(GUARDA, qg)
        Ag, S3g = mw @ mc["arma"], mw @ mc["spine_03"]
        for baixo in baixos:
            a = bpy.data.actions[baixo]
            for q in range(int(a.frame_range[0]), int(a.frame_range[1]) + 1):
                bb, _ = pose_de(baixo, q)
                arm.animation_data.action = None
                for b in pb:
                    b.matrix_basis = bc[b.name] if (b.name in TRONCO or b.name in ARMA) else bb[b.name]
                upd()
                L = mw @ pb["spine_03"].matrix @ S3g.inverted()
                linhas.append((M4(L), M4(Ag), pernas_np(), "%s:%d:g%d" % (baixo, q, qg)))
        pose_de(GUARDA, qg)      # pernas da propria guarda (parado)
        linhas.append((np.eye(4), M4(Ag), pernas_np(), "parada:%d" % qg))
    return linhas


def pen_linha(D, linha, margem=0.0):
    L, Ag, legs, _ = linha
    p = (PTS @ (L @ D @ Ag).T)[:, :3]
    best = (0.0, -1, -1)
    for s, (h, ax) in enumerate(legs):
        u = (p - h) @ ax / (ax @ ax)
        ok = (u >= (0.15 if s in (0, 2) else 0.0)) & (u <= 1)
        if not ok.any():
            continue
        r = RAIOS[s][np.minimum(NB - 1, (np.clip(u, 0, 1) * NB).astype(int))] + margem
        pe = np.where(ok, r - np.linalg.norm(p - (h + np.outer(u, ax)), axis=1), -1.0)
        k = int(pe.argmax())
        if pe[k] > best[0]:
            best = (float(pe[k]), s, k)
    return best


def pior(D, linhas, margem=0.0):
    r = [(pen_linha(D, l, margem), i) for i, l in enumerate(linhas)]
    return max(r, key=lambda x: x[0][0])


def rodrigues(v):
    a = float(np.linalg.norm(v))
    if a < 1e-12:
        return np.eye(3)
    k = v / a
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + math.sin(a) * K + (1 - math.cos(a)) * K @ K


def rotvec(Rm):
    a = math.acos(max(-1.0, min(1.0, (np.trace(Rm) - 1) / 2)))
    if a < 1e-12:
        return np.zeros(3)
    return a / (2 * math.sin(a)) * np.array([Rm[2, 1] - Rm[1, 2], Rm[0, 2] - Rm[2, 0], Rm[1, 0] - Rm[0, 1]])


def D_de(v, C):
    M = np.eye(4)
    M[:3, :3] = rodrigues(v)
    T1, T2 = np.eye(4), np.eye(4)
    T1[:3, 3], T2[:3, 3] = C, -C
    return T1 @ M @ T2


def resolver(linhas, C):
    v = np.zeros(3)
    for _ in range(80):
        D = D_de(v, C)
        (pe, s, k), i = pior(D, linhas, MARGEM)
        if pe <= 1e-5:
            break
        L, Ag, legs, _ = linhas[i]
        p = (PTS[k] @ (L @ D @ Ag).T)[:3]
        h, ax = legs[s]
        n = p - (h + ax * ((p - h) @ ax / (ax @ ax)))
        n /= np.linalg.norm(n)
        # o giro e feito no espaco da guarda: leva a normal de volta (L e quase so translacao + giro do quadril)
        nl = np.linalg.inv(L[:3, :3]) @ n
        pl = np.linalg.inv(L) @ np.r_[p, 1.0]
        rr = pl[:3] - C
        k_ = np.cross(rr, nl)
        ang = (pe + 0.001) / np.linalg.norm(rr)
        v = rotvec(rodrigues(k_ / np.linalg.norm(k_) * ang) @ rodrigues(v))
    return v


def ponto_arma(A, s):
    return A @ RIF_REST.inverted() @ Vector((0, -s, 0))


# ---------- 2) aplicar nas fontes ----------
MOVE = ["arma", "vareta", "ctrl_hand_r", "ctrl_hand_l"]


def avaliar(acao, f):
    arm.animation_data.action = acao
    sc.frame_set(f)
    upd()


def no_eixo(pt):
    o = g["rp"](0.0)
    f = g["rfwd"]()
    s = max(-0.45, min(1.25, (pt - o).dot(f)))
    return (pt - (o + f * s)).length


def peso_mao(s):
    d = no_eixo(W("weapon_" + s).translation)
    return 1.0 if d < 0.07 else (0.0 if d > 0.14 else 1.0 - (d - 0.07) / 0.07)


def basis_de(n, Mw):
    b = arm.data.bones[n]
    P = mw.inverted() @ Mw
    if b.parent:
        par = pb[b.parent.name].matrix
        return (b.parent.matrix_local.inverted() @ b.matrix_local).inverted() @ par.inverted() @ P
    return b.matrix_local.inverted() @ P


def escrever(src, f0, f1, novos):
    for n in MOVE:
        p = pb[n]
        prev = None
        for f in range(f0, f1 + 1):
            loc, qq, _ = novos[f][n].decompose()
            if prev is not None and prev.dot(qq) < 0:
                qq = -qq
            prev = qq
            p.location = loc
            p.rotation_quaternion = qq
            p.keyframe_insert("location", frame=f)
            p.keyframe_insert("rotation_quaternion", frame=f)
    for c in g["fcurves"](src):
        if any(c.data_path == 'pose.bones["%s"].%s' % (n, k) for n in MOVE for k in ("location", "rotation_quaternion")):
            for kp in c.keyframe_points:
                kp.interpolation = 'LINEAR'
            c.update()


def Mw_de(v, C, w):
    Rm = Matrix(rodrigues(v * w).tolist()).to_4x4()
    Cv = Vector(C.tolist())
    return Matrix.Translation(Cv) @ Rm @ Matrix.Translation(-Cv)


def aplicar_src(nome, v, C, G_ref, guarda):
    src = bpy.data.actions["SRC_" + nome]
    g["rig_mode"]("ik")
    g["reset"]()
    f0, f1 = [int(round(x)) for x in src.frame_range]
    novos, info = {}, []
    for f in range(f0, f1 + 1):
        avaliar(src, f)
        A = W("arma").copy()
        dist = max((ponto_arma(A, s) - ponto_arma(G_ref, s)).length for s in (-0.38, 0.42, 1.55))
        if guarda:
            w = 1.0
        else:
            t = max(0.0, min(1.0, (D_ZERO - dist) / (D_ZERO - D_CHEIO)))
            # tambem sai/entra aos poucos no tempo (K quadros nas pontas): nada de pulo quando a arma sai rapido da guarda
            K = max(2.0, min(K_PONTA, (f1 - f0) / 4.0))
            tt = max(0.0, 1.0 - min(f - f0, f1 - f) / K)
            w = max(t * t * (3 - 2 * t), tt * tt * (3 - 2 * tt))
        wl, wr = peso_mao("l"), peso_mao("r")
        e0 = g["ik_err"]()
        base = {n: W(n).copy() for n in MOVE}
        setW("arma", Mw_de(v, C, w) @ base["arma"])
        setW("vareta", Mw_de(v, C, w) @ base["vareta"])
        setW("ctrl_hand_l", Mw_de(v, C, w * wl) @ base["ctrl_hand_l"])
        setW("ctrl_hand_r", Mw_de(v, C, w * wr) @ base["ctrl_hand_r"])
        novos[f] = {n: basis_de(n, W(n)) for n in MOVE}
        info.append((f, round(w, 2), round(dist * 100, 1), round(wl, 2), round(wr, 2), e0, g["ik_err"]()))
    escrever(src, f0, f1, novos)
    return info


def ajustar_texto(v, C_s):
    """G2 no eaw_baioneta passa a aplicar o mesmo giro (so 3a pessoa), para build_bay() refazer a mesma guarda."""
    t = bpy.data.texts["eaw_baioneta"]
    s = t.as_string()
    marca = "# G2_AJUSTE"
    assert marca not in s, "eaw_baioneta ja tem G2_AJUSTE"
    novo = ('%s (2026-11-26, Modelos/fardas/corrigir_guarda_baioneta.py): coronha fora da coxa andando/agachado.\n'
            '# Gira a arma (e as maos) em volta do ponto a %.2f m do punho; giro em mundo (graus = vetor de rotacao). So 3a pessoa.\n'
            'G2_AJUSTE = (%r, %.2f)\n'
            'def _g2_ajuste(fn0):\n'
            '    def fn():\n'
            '        fn0()\n'
            '        if globals().get("FP"): return\n'
            '        v = Vector(G2_AJUSTE[0]); C = rp(G2_AJUSTE[1])\n'
            '        if v.length < 1e-9: return\n'
            '        R = Matrix.Rotation(radians(v.length), 4, v.normalized())\n'
            '        setW("arma", Matrix.Translation(C) @ R @ Matrix.Translation(-C) @ W("arma"))\n'
            '        hands_on_rifle(0.42, right=True, left=True); rod(); cock(0)\n'
            '    fn.lift = fn0.lift; fn.fp_shift = fn0.fp_shift\n'
            '    return fn\n'
            '# fim G2_AJUSTE\n') % (marca, C_s, tuple(round(math.degrees(x), 4) for x in v), C_s)
    antigo = ("def G2(breath=0.0):\n    return b_pose((-0.15, -0.19, 1.16 + breath), PORT_F, up=(-0.75, -0.25, 0.55), sl=0.42, yaw=-8, lean=(3,2,1),\n"
              "                  pr=(-0.45, 0.15, 0.95), pl=(0.45, -0.05, 0.95), lift=0.35, fp_shift=(0.0, 0.0, -0.10))\n")
    assert s.count(antigo) == 1, "G2 nao encontrado"
    s = s.replace(antigo, novo + antigo.replace("return b_pose(", "return _g2_ajuste(b_pose(").replace(
        "fp_shift=(0.0, 0.0, -0.10))\n", "fp_shift=(0.0, 0.0, -0.10)))\n"), 1)
    t.from_string(s)       # radians, Vector e Matrix ja vem da eaw_lib


linhas = quadros_camadas()
g["rig_mode"]("fk")
_, mc = pose_de(GUARDA, 1)
G_REF = mw @ mc["arma"]
C = np.array(ponto_arma(G_REF, PIVO_S))
I = np.eye(4)
antes = {}
for l in linhas:
    a = l[3].split(":")[0]
    antes[a] = max(antes.get(a, 0.0), round(pen_linha(I, l)[0] * 100, 2))
print("ANTES", json.dumps(antes), flush=True)
v = resolver(linhas, C)
D = D_de(v, C)
depois = {}
for l in linhas:
    a = l[3].split(":")[0]
    depois[a] = max(depois.get(a, 0.0), round(pen_linha(D, l)[0] * 100, 2))
mv = {s: round(float(np.linalg.norm((D @ np.r_[np.array(ponto_arma(G_REF, s)), 1])[:3] - np.array(ponto_arma(G_REF, s)))) * 100, 1)
      for s in (-0.38, 0.0, 0.42, 1.55)}
print("GIRO_graus", [round(math.degrees(x), 3) for x in v], "total", round(math.degrees(np.linalg.norm(v)), 2),
      "pivo", [round(x, 3) for x in C], "desloc_cm(coronha,mao_d,mao_e,ponta)", mv, flush=True)
print("DEPOIS", json.dumps(depois), flush=True)

if MODO == "corrigir":
    for nome in [GUARDA] + GOLPES:
        info = aplicar_src(nome, v, C, G_REF, nome == GUARDA)
        piora = max(i[6] - i[5] for i in info)
        print("SRC", nome, "ik_piora_cm", round(piora, 2), "pesos", [i[1] for i in info], "maos_fora", [(i[0], i[3], i[4]) for i in info if min(i[3], i[4]) < 1 and i[1] > 0], flush=True)
        g["reset"]()
        g["bake"](bpy.data.actions["SRC_" + nome], nome)
        g["rig_mode"]("ik")
    ajustar_texto(v, PIVO_S)
    arm.animation_data.action = ACAO0
    sc.frame_set(QUADRO0)
    for n, (l_, q_, e_, s_) in POSE0.items():
        pb[n].location, pb[n].rotation_quaternion, pb[n].rotation_euler, pb[n].scale = l_, q_, e_, s_
    for n, ms in MUTE0.items():
        for c, m in zip(pb[n].constraints, ms):
            c.mute = m
    upd()
    bpy.ops.wm.save_mainfile()
    print("SALVO")
