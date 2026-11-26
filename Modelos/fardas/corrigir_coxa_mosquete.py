"""Tira o mosquete de dentro das coxas editando as fontes SRC_AS_* (IK) e assando de novo as AS_* (2026-11-26).
Uso (Blender em segundo plano; SALVA o .blend aberto):
  blender -b Modelos/Soldado.blend --python Modelos/fardas/corrigir_coxa_mosquete.py -- corrigir Modelos/fardas/raios_roupa_max.json <acoes...>
  blender -b Modelos/Soldado.blend --python ... -- analisar Modelos/fardas/raios_roupa_max.json <acoes...>   (so mede, nao salva)
Como funciona: em cada quadro mede a coronha (todos os vertices do SKM_Mosquete presos ao osso "arma") contra as capsulas
das pernas com o raio da roupa (maior entre FR e GB, tirado do teste_colisao.py) + 0,4 cm de margem (zero no 1o/ultimo
quadro, para a guarda nao mudar). Tira a arma da perna girando em volta de um pivo ao longo da arma (ou deslocando a arma
e as maos), suaviza no tempo e grava arma/vareta/ctrl_hand_l/r; depois assa (bake) a AS_ (sem passe de mola: nenhuma
dessas tinha). Testa varios pivos e fica com o que menos mexe a arma sem afastar as maos.
Variaveis de ambiente usadas na correcao de 2026-11-26 (5 acoes de 3a pessoa):
  EAW_ESCOLHA_AS_Mosquete_AparoDir=gira:None   (pivo na mao esquerda)
  EAW_ESCOLHA_AS_Mosquete_AparoEsq=desloca:None
  EAW_ESCOLHA_AS_Mosquete_Chute=desloca:None   + EAW_REBASE_AS_Mosquete_Chute=-0.04,0,0.10 (chute estava na guarda antiga)
  EAW_ESCOLHA_AS_Mosquete_Coronhada=gira:1.1   EAW_ESCOLHA_AS_Mosquete_Recarga=gira:1.1   EAW_MAOS_FIXAS=AS_Mosquete_Recarga
As _FP nao foram mexidas: a malha de 1a pessoa esconde as coxas (EAWCharacter.cpp, HideBoneByName thigh_l/r).
Antes de salvar, devolve a pose parada dos ossos e as restricoes como estavam (a pose parada vai para o FBX nas
acoes que nao animam o osso "arma"; se mudar, todas essas acoes mudam no Unreal).
"""
import bpy, sys, json, math, os
from mathutils import Vector, Matrix, Quaternion

ARGS = sys.argv[sys.argv.index("--") + 1:]
MODO, RAIOS_JSON, ACOES = ARGS[0], ARGS[1], ARGS[2:]
MARGEM = 0.004
# pose parada (vai para o FBX nas acoes que nao animam o osso "arma") e restricoes: guardadas ANTES da eaw_lib (que zera
# a pose) e devolvidas antes de salvar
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
SEGS = [(o + l) for l in "lr" for o in ("thigh_", "calf_")]
RIF_REST = g["RIF_REST"]
mosq = bpy.data.objects["SKM_Mosquete"]
_gi = {vg.index: vg.name for vg in mosq.vertex_groups}
PTS = []   # pontos do mosquete no espaco da arma em repouso (so os presos ao osso "arma")
for v in mosq.data.vertices:
    ws = {_gi[e.group]: e.weight for e in v.groups}
    if ws.get("arma", 0) > 0.99:
        PTS.append(mosq.matrix_world @ v.co)
# (todos os pontos: a quina da coronha decide)
print("PONTOS", len(PTS), mosq.parent and mosq.parent.name, mosq.parent_type, [m.type for m in mosq.modifiers])


def pontos():
    A = W("arma") @ RIF_REST.inverted()
    return [A @ p for p in PTS]


def pernas():
    out = []
    for n in SEGS:
        b = pb[n]
        h, t = mw @ b.head, mw @ b.tail
        out.append((n, h, t - h))
    return out


def prof(p, legs, margem=0.0):
    melhor = (0.0, None, None)
    for n, h, ax in legs:
        u = (p - h).dot(ax) / ax.length_squared
        if u < (0.15 if n.startswith("thigh") else 0.0) or u > 1:
            continue
        r = RAIO[n][min(NB - 1, int(u * NB))] + margem
        q = h + ax * u
        d = r - (p - q).length
        if d > melhor[0]:
            melhor = (d, q, ax)
    return melhor


def pior(legs, margem=0.0):
    best = (0.0, None, None, None)
    for p in pontos():
        d, q, ax = prof(p, legs, margem)
        if d > best[0]:
            best = (d, p, q, ax)
    return best


def no_eixo(pt):
    """Distancia do ponto ao eixo da arma (s de -0,45 a 1,25 m)."""
    o = g["rp"](0.0)
    f = g["rfwd"]()
    s = max(-0.45, min(1.25, (pt - o).dot(f)))
    return (pt - (o + f * s)).length


def peso_mao(s):
    d = no_eixo(W("weapon_" + s).translation)
    return 1.0 if d < 0.07 else (0.0 if d > 0.14 else 1.0 - (d - 0.07) / 0.07)


PIVO_S = None
FAIXA = (1, 1)
K_PONTA = 4


def s_mao_esq():
    if peso_mao("l") > 0.5:
        return (W("weapon_l").translation - g["rp"](0.0)).dot(g["rfwd"]())
    return 0.45


def pivo():
    """Pivo ao longo da arma: nas pontas da acao, a mao esquerda (igual a guarda); no meio, PIVO_S."""
    sl = s_mao_esq()
    if PIVO_S is None:
        return g["rp"](sl)
    f = sc.frame_current
    t = min(1.0, min(f - FAIXA[0], FAIXA[1] - f) / float(K_PONTA))
    b = t * t * (3 - 2 * t)
    return g["rp"](sl + (PIVO_S - sl) * b)


def margem():
    """Margem cheia no meio; zero no 1o e no ultimo quadro (a guarda nao muda se ja nao atravessava)."""
    f = sc.frame_current
    t = min(1.0, min(f - FAIXA[0], FAIXA[1] - f) / 2.0)
    return MARGEM * t


MOVE = ["arma", "vareta", "ctrl_hand_r", "ctrl_hand_l"]


def avaliar(acao, f):
    arm.animation_data.action = acao
    sc.frame_set(f)
    upd()


TRANSLADA = set()
MAOS_FIXAS = False
FIXAS = set(os.environ.get("EAW_MAOS_FIXAS", "").split(","))


def q_de(v):
    return Quaternion(v.normalized(), v.length) if v.length > 1e-9 else Quaternion()


def resolver_quadro(legs, trans):
    """Tira a coronha da perna: gira a arma em volta da mao esquerda (ou, com trans, desloca a arma e as duas maos).
    Devolve o vetor da correcao (rotacao eixo*angulo, ou deslocamento), o pivo e o peso de cada mao."""
    C = pivo()
    base = {n: W(n).copy() for n in MOVE}
    wl, wr = (1.0, 1.0) if (trans or MAOS_FIXAS) else (peso_mao("l"), peso_mao("r"))
    tot = Vector() if trans else Quaternion()
    for _ in range(14):
        d, P, Q, ax = pior(legs, margem())
        if d <= 1e-4:
            break
        axn = ax.normalized()
        n = (P - Q) - axn * (P - Q).dot(axn)
        if n.length < 1e-6:
            n = Vector((-1, 0, 0))
        n.normalize()
        if trans:
            tot = tot + n * (d + 0.002)
            v = tot
        else:
            r = P - C
            rh = r.normalized()
            nperp = n - rh * n.dot(rh)
            if nperp.length < 0.2:
                nperp = (nperp + Vector((0, -0.3, 0))).normalized() * 0.2   # quase alinhado: empurra para a frente
            k = r.cross(nperp).normalized()
            ang = min(math.radians(6), (d + 0.002) / (r.length * nperp.length))
            tot = Quaternion(k, ang) @ tot
            ax_, an_ = tot.to_axis_angle()
            v = Vector(ax_) * an_
        aplicar(base, C, v, wl, wr, trans)
    return v if 'v' in dir() else Vector(), C, wl, wr


def aplicar(base, C, v, wl, wr, trans):
    def M(w):
        if trans:
            return Matrix.Translation(v * w)
        return Matrix.Translation(C) @ q_de(v * w).to_matrix().to_4x4() @ Matrix.Translation(-C)
    setW("arma", M(1.0) @ base["arma"])
    setW("vareta", M(1.0) @ base["vareta"])
    for s_, w in (("l", wl), ("r", wr)):
        setW("ctrl_hand_" + s_, M(w) @ base["ctrl_hand_" + s_] if w > 0 else base["ctrl_hand_" + s_])


def basis_de(n, Mw):
    b = arm.data.bones[n]
    P = mw.inverted() @ Mw
    if b.parent:
        par = pb[b.parent.name].matrix
        return (b.parent.matrix_local.inverted() @ b.matrix_local).inverted() @ par.inverted() @ P
    return b.matrix_local.inverted() @ P


def _rot(a, bone, f):
    cs = {c.array_index: c for c in g["fcurves"](a) if c.data_path == 'pose.bones["%s"].rotation_quaternion' % bone}
    if len(cs) < 4:
        return None
    return Quaternion([cs[i].evaluate(f) for i in range(4)]).normalized()


def _dif(a, b, bones, f0, f1):
    m = 0.0
    for n in bones:
        for f in range(f0, f1 + 1):
            qa, qb = _rot(a, n, f), _rot(b, n, f)
            if qa is None or qb is None:
                continue
            m = max(m, math.degrees(2 * math.acos(min(1.0, abs(qa.dot(qb))))))
    return round(m, 3)


def tem_mola(nome):
    """Assa a SRC_ de novo e compara com a AS_ atual: sem mola e com mola (angulo maximo, graus)."""
    src = bpy.data.actions["SRC_" + nome]
    f0, f1 = [int(round(x)) for x in src.frame_range]
    g["rig_mode"]("ik")
    g["reset"]()
    tmp = g["bake"](src, "TMP_" + nome)
    g["rig_mode"]("fk")
    a = bpy.data.actions[nome]
    mol = list(g["SPRINGS"].keys())
    outros = [n for n in g["DEFORM"] if n not in mol]
    r = {"sem_mola_outros": _dif(a, tmp, outros, f0, f1), "sem_mola_mola": _dif(a, tmp, mol, f0, f1)}
    g["spring_pass"](tmp)
    r["com_mola_mola"] = _dif(a, tmp, mol, f0, f1)
    bpy.data.actions.remove(tmp)
    arm.animation_data.action = a
    return r


def perfil(a_orig, a_novo):
    """Por quadro: giro da arma (graus) e quanto andam a coronha e a ponta da baioneta (cm)."""
    g["rig_mode"]("ik")
    f0, f1 = [int(round(x)) for x in a_orig.frame_range]
    out = []
    for f in range(f0, f1 + 1):
        r = []
        for a_ in (a_orig, a_novo):
            g["reset"](); avaliar(a_, f)
            r.append((W("arma").copy(), g["rp"](-0.38), g["rp"](1.55)))
        (A, c0, p0), (B, c1, p1) = r
        ang = math.degrees(A.to_quaternion().rotation_difference(B.to_quaternion()).angle)
        out.append((f, round(ang, 1), round((c1 - c0).length * 100, 1), round((p1 - p0).length * 100, 1)))
    return out


def medir_src(src):
    """Pior penetracao (sem margem) e erro de IK por quadro, na fonte (IK)."""
    g["rig_mode"]("ik")
    g["reset"]()
    f0, f1 = [int(round(x)) for x in src.frame_range]
    res = []
    for f in range(f0, f1 + 1):
        avaliar(src, f)
        d = pior(pernas())[0]
        res.append((f, round(d * 100, 1), g["ik_err"]()))
    return res


def suavizar(vs, sig=1.2):
    n = len(vs)
    out = []
    for i in range(n):
        acc, ws = Vector(), 0.0
        for k in range(-4, 5):
            j = min(n - 1, max(0, i + k))
            w = math.exp(-0.5 * (k / sig) ** 2)
            acc += vs[j] * w
            ws += w
        out.append(acc / ws)
    # nunca menos que o necessario no proprio quadro (o suavizado so pode crescer)
    return [o if o.length >= v.length or v.length == 0 else o.normalized() * v.length if o.length > 1e-9 else v
            for o, v in zip(out, vs)]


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


def rebase(src, vec):
    """Desloca arma, vareta e as duas maos de 'vec' em todos os quadros (a acao foi feita com a guarda antiga)."""
    g["rig_mode"]("ik"); g["reset"]()
    f0, f1 = [int(round(x)) for x in src.frame_range]
    T = Matrix.Translation(vec)
    novos = {}
    for f in range(f0, f1 + 1):
        avaliar(src, f)
        base = {n: W(n).copy() for n in MOVE}
        for n in MOVE:
            setW(n, T @ base[n])
        novos[f] = {n: basis_de(n, W(n)) for n in MOVE}
    escrever(src, f0, f1, novos)


def corrigir(nome, passadas=3, src=None, trans=False):
    global FAIXA
    pontas = []
    src = src or bpy.data.actions["SRC_" + nome]
    g["rig_mode"]("ik")
    g["reset"]()
    f0, f1 = [int(round(x)) for x in src.frame_range]
    FAIXA = (f0, f1)
    rel = []
    for passada in range(passadas):
        # 1) amostra a pose original de cada quadro e resolve
        base, sol = {}, {}
        for f in range(f0, f1 + 1):
            avaliar(src, f)
            base[f] = {n: W(n).copy() for n in MOVE}
            legs = pernas()
            if pior(legs, margem())[0] <= 1e-4:
                fx = trans or MAOS_FIXAS
                sol[f] = (Vector(), pivo(), 1.0 if fx else peso_mao("l"), 1.0 if fx else peso_mao("r"))
                continue
            sol[f] = resolver_quadro(legs, trans)
        vs = [sol[f][0] for f in range(f0, f1 + 1)]
        if max(v.length for v in vs) < 1e-5:
            break
        cru = list(vs)
        vs = suavizar(vs)
        vs[0], vs[-1] = cru[0], cru[-1]      # pontas exatas (emenda com a guarda)
        mx = max(v.length for v in vs)
        rel.append(round(mx * 100, 1) if trans else round(math.degrees(mx), 2))
        pontas.append((round(cru[0].length * (100 if trans else 57.2958), 2), round(cru[-1].length * (100 if trans else 57.2958), 2)))
        # 2) escreve as chaves novas de arma/vareta/maos em todos os quadros
        novos = {}
        for i, f in enumerate(range(f0, f1 + 1)):
            v = vs[i]
            _, C, wl, wr = sol[f]
            avaliar(src, f)
            aplicar(base[f], C, v, wl, wr, trans)
            novos[f] = {n: basis_de(n, W(n)) for n in MOVE}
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
    return rel, pontas


if MODO == "analisar":
    out = {}
    for nome in ACOES:
        src = bpy.data.actions["SRC_" + nome]
        nk = {}
        for c in g["fcurves"](src):
            nk[c.data_path.split('"')[1] if '"' in c.data_path else c.data_path] = len(c.keyframe_points)
        out[nome] = {"mola": tem_mola(nome), "chaves_arma": nk.get("arma"), "chaves_pe": nk.get("ctrl_foot_r"),
                     "quadros": tuple(src.frame_range), "src": [x for x in medir_src(src) if x[1] > 0][:60]}
        print("ANALISE", nome, json.dumps(out[nome]), flush=True)
elif MODO == "corrigir":
    import os
    mola = set(os.environ.get("EAW_MOLA", "").split(","))
    for nome in ACOES:
        orig = bpy.data.actions["SRC_" + nome]
        antes = medir_src(orig)
        _rb = os.environ.get("EAW_REBASE_" + nome)
        if _rb:
            rebase(orig, Vector([float(x) for x in _rb.split(",")]))
            print("REBASE", nome, _rb, "pen depois do rebase", max(x[1] for x in medir_src(orig)), flush=True)
        MAOS_FIXAS = nome in FIXAS
        cands = [(True, None)] + [(False, c) for c in (None, 0.8, 1.1, 1.4)]
        _esc = os.environ.get("EAW_ESCOLHA_" + nome)
        if _esc:
            cands = [(t_, c_) for t_, c_ in cands if ("desloca" if t_ else "gira") + ":" + str(c_) == _esc]
        melhor = None
        for tr, c in cands:
            PIVO_S = c
            cp = orig.copy()
            cp.name = "CAND_" + nome
            rel, pontas = corrigir(nome, src=cp, trans=tr)
            depois = medir_src(cp)
            piora = max(d[2] - a_[2] for d, a_ in zip(depois, antes))
            pen = max(x[1] for x in depois)
            pf = perfil(orig, cp)
            mx = max(pf, key=lambda x: x[1])
            mp = max(max(x[2], x[3]) for x in pf)
            print("CAND", nome, "desloca" if tr else "gira", c, "ik+", round(piora, 2), "pen", pen, "giro_max", mx, "ponta_max_cm", mp, flush=True)
            if os.environ.get("EAW_PERFIL") == nome + ":" + ("desloca" if tr else "gira") + ":" + str(c):
                print("PERFIL", nome, [x for x in pf if x[1] > 0.05])
            esc = os.environ.get("EAW_ESCOLHA_" + nome)
            chave = ("desloca" if tr else "gira") + ":" + str(c)
            if esc:
                ok = (esc == chave)
            else:
                ok = melhor is None or (pen, round(max(0, piora - 0.3), 1), mp) < (melhor[0], round(max(0, melhor[1] - 0.3), 1), melhor[7])
            if ok and (melhor is None or esc != (melhor[2][0] + ":" + str(melhor[2][1]))):
                if melhor:
                    bpy.data.actions.remove(melhor[3])
                melhor = (pen, piora, ("desloca" if tr else "gira", c), cp, rel, pontas, depois, mp)
            else:
                bpy.data.actions.remove(cp)
        pen, piora, c, cp, rel, pontas, depois, mp = melhor
        bpy.data.actions.remove(orig)
        cp.name = "SRC_" + nome
        cp.use_fake_user = True
        g["reset"]()
        out = g["bake"](cp, nome)
        g["rig_mode"]("ik")
        print("CORRIGIDO", nome, json.dumps({"pivo": c, "correcao_max(graus|cm)": rel, "pontas": pontas,
              "antes_cm": max(x[1] for x in antes), "depois_cm": pen, "ik_piora_cm": round(piora, 2),
              "ik_q": [(d[0], a_[2], d[2]) for d, a_ in zip(depois, antes) if d[2] - a_[2] > 0.3][:12]}), flush=True)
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
