"""Empires at War - TODAS as animacoes de ataque e defesa das armas brancas e do desarmado (2026-11-28).

Estudo: cofre Obsidian -> Referencias/"Animacoes de combate - catalogo" (so a LISTA de movimentos, as fases e a faixa
de tempos; poses, curvas e nomes sao nossos, feitos aqui do zero). Sem escudo, arco, besta ou arremesso.

Familias: Sabre (so o que faltava), Faca, Machado, Mosquete (baioneta) e Desarmado.
Cada familia tem: guarda, ataques (corte esq./dir., de cima, de cima pela esquerda, estocada, correndo...),
pontes de combo (golpe -> golpe) e de cancelar para a defesa, defesas (parry, impacto alto/esq./dir./estocada,
guarda quebrada, desvio, aparado/bloqueado, finta), atordoado e reacao (4 lados) e esquivas (4 lados).
Toda animacao sai em 3a pessoa e em 1a pessoa (_FP, feita para a camera do jogo: eaw_lib.to_cam).

Rodar (Blender 5.3; o Soldado.blend NAO e alterado):
  blender -b Modelos/Soldado.blend --python Modelos/animacoes/combate_completo.py -- gerar [sabre faca machado mosquete desarmado]
      -> Modelos/animacoes/dados/Combate.blend + relatorio.json   (pasta dados fora do Git: refazer rodando)
  blender -b Modelos/animacoes/dados/Combate.blend --python Modelos/animacoes/combate_completo.py -- exportar
      -> Modelos/Export/AS_Combate.fbx (so as acoes novas, so ossos de deformacao)
  blender -b Modelos/animacoes/dados/Combate.blend --python Modelos/animacoes/combate_completo.py -- folha [filtro]
      -> Modelos/animacoes/dados/folhas/*.png (poses-chave de cada animacao)
Marcas de tempo iguais as do sabre (o jogo toca por trecho): corte 15/24/41, de cima 17/27/45, estocada 13/20/35,
correndo 10/18/36, empurrao 8/13/30, parry 1-10 (segura no 10) e 10-20, bloqueado 1-17, finta 11-19.
"""
import bpy, sys, os, json, time, ast
from math import radians, tan
from mathutils import Vector, Matrix, Quaternion, Euler

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
AQUI = os.path.dirname(os.path.abspath(__file__))
DADOS = os.path.join(AQUI, "dados")
os.makedirs(DADOS, exist_ok=True)

# Bibliotecas do Soldado.blend (eaw_lib + mosquete + baioneta + ataques da fase 2) no mesmo espaco de nomes.
exec(bpy.data.texts["eaw_rifle_anims"].as_string(), globals())
exec(bpy.data.texts["eaw_baioneta"].as_string(), globals())
exec(bpy.data.texts["eaw_ataques"].as_string(), globals())
POSES = ast.literal_eval(bpy.data.texts["eaw_poses"].as_string().split("=", 1)[1].strip())

# O reset() da eaw_lib zera posicao e rotacao mas nao a escala: com milhares de poses seguidas o arredondamento das
# rotacoes ia parar na escala dos ossos (a cabeca chegou a escala 0 e o bake falhou). Aqui a escala volta a 1 tambem.
def reset():
    for b in pb:
        b.location = (0, 0, 0); b.rotation_quaternion = (1, 0, 0, 0); b.scale = (1, 1, 1)
    upd()


# Curvas de chegada da linha do tempo do mosquete: "in" acelera ate a pose (pico de velocidade no impacto), "out" freia.
def _ease(t, mode):
    if mode == "lin": return t
    if mode == "in": return t * t
    if mode == "out": return 1 - (1 - t) ** 2
    return t * t * (3 - 2 * t)


REL = {}       # relatorio: nome -> medidas
SO_NOMES = []  # gerar so estas (ex.: so=Corte_Esq,Estocada) para iterar rapido
NOVAS = []     # nomes das acoes novas (exportar)

# ======================================================================================
# Pose de uma mao (sabre, faca, machado, desarmado)
#   b = argumentos do body(); r/l = (direcao da lamina/polegar, dica dos dedos = fio, posicao do pulso)
#   rig = (deslocamento, [(eixo, graus), ...]) corpo inteiro rigido em volta do quadril (reacoes, esquivas)
#   feet = (subida, deslocamento) dos dois pes (salto da esquiva)
# ======================================================================================
def P(b=None, r=None, l=None, rig=None, feet=None):
    return {"b": dict(b or {}), "r": r, "l": l, "rig": rig, "feet": feet}

def vadd(a, d, k=1.0):
    return tuple(x + k * y for x, y in zip(a, d))

def var(p, b=None, r=None, l=None, dr=None, dl=None, rig=None, feet=None, k=1.0):
    q = {"b": dict(p["b"]), "r": p["r"], "l": p["l"], "rig": p.get("rig"), "feet": p.get("feet")}
    if b: q["b"].update(b)
    if r: q["r"] = r
    if l: q["l"] = l
    if dr: q["r"] = (q["r"][0], q["r"][1], vadd(q["r"][2], dr, k))
    if dl: q["l"] = (q["l"][0], q["l"][1], vadd(q["l"][2], dl, k))
    if rig is not None:
        q["rig"] = (tuple(m * k for m in rig[0]), [(a, d * k) for a, d in rig[1]])
    if feet is not None: q["feet"] = (feet[0] * k, tuple(m * k for m in feet[1]))
    return q

AX = {"x": X, "y": Y, "z": Z}
_FREE = ("pelvis", "arma", "vareta", "pistola", "ctrl_hand_r", "ctrl_hand_l", "pole_arm_r", "pole_arm_l")
RIGID = [n for n in _FREE if n in pb and not any(a.name in _FREE for a in pb[n].parent_recursive)]

def rigid(move=(0, 0, 0), rots=(), scale=1.0, only=None):
    """Gira/desloca o corpo de cima inteiro (quadril, maos, arma) em volta do quadril; os pes ficam."""
    p = W("pelvis").translation.copy()
    R = Matrix.Identity(4)
    for a, d in rots:
        R = Matrix.Rotation(radians(d * scale), 4, AX[a]) @ R
    T = Matrix.Translation(p + Vector(move) * scale) @ R @ Matrix.Translation(-p)
    names = [n for n in RIGID if only is None or n in only]
    Ms = {n: W(n).copy() for n in names}
    for n in names:
        setW(n, T @ Ms[n])

def feet_off(lift, d=(0, 0, 0)):
    for s in ("l", "r"):
        M = W(f"ctrl_foot_{s}"); M.translation += Vector(d) + Z * lift; setW(f"ctrl_foot_{s}", M)

# ---------- 1a pessoa: maos sempre dentro da tela da camera do jogo ----------
TH = tan(radians(CAM["fov"] / 2)); TV = TH / CAM["aspect"]
def on_screen_pos(pos, xmin=26.0, xmax=48.0, my=0.70, mz=0.70):
    c = to_cam(Vector(pos))
    if c.x >= 10:
        ry, rz = c.y / c.x, c.z / c.x
    else:   # atras da lente (preparacao): vai para o canto do mesmo lado
        ry = (1 if c.y >= 0 else -1) * my * TH; rz = (1 if c.z >= 0 else -1) * mz * TV
    ry = max(-my * TH, min(my * TH, ry)); rz = max(-mz * TV, min(mz * TV, rz))
    x = max(xmin, min(xmax, c.x))
    return tuple(from_cam(Vector((x, ry * x, rz * x))))

def fp_body(b):
    b2 = dict(b); pm = b2.get("pelvis_move", (0, 0, 0))
    b2["pelvis_move"] = (pm[0], max(pm[1], -0.02), max(pm[2], -0.04))
    b2["spine_lean"] = tuple(min(v, 6) for v in b2.get("spine_lean", (4, 3, 2)))
    return b2

_LASTH = {}
_LASTH = {}
_PERT = [Vector((1, 0, 0)), Vector((0.707, 0.707, 0)), Vector((0, 1, 0)), Vector((-0.707, 0.707, 0)),
         Vector((-1, 0, 0)), Vector((-0.707, -0.707, 0)), Vector((0, -1, 0)), Vector((0.707, -0.707, 0))]
def _cands(b):
    """Lamina como pedida + inclinada 12/24/36 graus para 8 lados (alivio do pulso)."""
    u = b.orthogonal().normalized(); v = b.cross(u).normalized()
    out = [(Quaternion(), 0.0)]
    for dg in (12, 24, 36):
        for p_ in _PERT:
            ax = (u * p_.x + v * p_.y).normalized()
            out.append((Quaternion(ax, radians(dg)), float(dg)))
    return out
def _score(s, h, b, dev, roll=0.0, cont=0.35):
    tw, bend = _tw(f"lowerarm_{s}", f"hand_{s}")
    sc = abs(tw) + 1.5 * max(0, bend - 75) + 0.6 * dev + 0.4 * abs(roll)
    prev = _LASTH.get(s)
    if prev is not None:
        hp = (h - b * h.dot(b)).normalized(); pp = (prev - b * prev.dot(b))
        if pp.length > 1e-6: sc += cont * degrees(hp.angle(pp.normalized()))
    return sc, bend, abs(tw)
def best_hand_c(s, blade, hint, pos, mode="free"):
    """Como o best_hand da eaw_lib (menor torcao, sem dobrar o pulso), com melhorias:
    1) continuidade: entre poses seguidas o giro da mao muda o minimo;
    2) alivio: se o pulso dobra mais de 85 graus ou torce mais de 70, inclina a lamina ate 36 graus;
    3) mode: "free" (sabre/faca: giro livre em volta da lamina), "edge" (machado: o fio fica perto da dica,
       ate 120 graus com custo por grau), "fist" (punho: os nos dos dedos ficam na dica e o polegar gira livre, com custo pequeno por grau)."""
    best = None
    if mode in ("fist", "dedos"):
        kn0 = Vector(hint).normalized(); t0 = Vector(blade); t0 = (t0 - kn0 * t0.dot(kn0)).normalized()
        for q, dev in (_cands(kn0) if mode == "fist" else [(Quaternion(), 0.0)]):   # "dedos": os dedos ficam onde a referencia pos
            if dev and best is not None and best[3] <= 85 and best[4] <= 70: break
            kn = q @ kn0; th0 = q @ t0
            for ang in (range(-180, 180, 15) if mode == "fist" else range(-60, 61, 10)):
                th = Quaternion(kn, radians(ang)) @ th0
                hand(s, th, kn, pos); sc, bend, tw = _score(s, th, kn, dev, ang * (0.4 if mode == "fist" else 0.9), cont=0.15)
                if best is None or sc < best[0]: best = (sc, th.copy(), kn.copy(), bend, tw)
        hand(s, best[1], best[2], pos); _LASTH[s] = best[1].copy()
        reach_fix(s, best[1], best[2])
        return best[1]
    b0 = Vector(blade).normalized(); h0 = Vector(hint)
    rolls = list(range(-120, 121, 15)) if mode == "edge" else list(range(0, 360, 15))
    for q, dev in _cands(b0):
        if dev and best is not None and best[3] <= 85 and best[4] <= 70: break
        b = q @ b0; hq = q @ h0
        for ang in rolls:
            h = Quaternion(b, radians(ang)) @ hq
            hand(s, b, h, pos); sc, bend, tw = _score(s, h, b, dev, ang * 0.75 if mode == "edge" else 0.0)
            if best is None or sc < best[0]: best = (sc, b.copy(), h.copy(), bend, tw)
    hand(s, best[1], best[2], pos); _LASTH[s] = best[2].copy()
    reach_fix(s, best[1], best[2])
    return best[2]

def reach_fix(s, b, h):
    """Alvo fora do alcance do braco: a mao fica onde o braco esticado chega (meio cm antes), sem erro de IK."""
    e = W(f"hand_{s}").translation - W(f"ctrl_hand_{s}").translation
    if e.length > 0.01:
        sh = W(f"upperarm_{s}").translation; tgt = W(f"hand_{s}").translation
        hand(s, b, h, tgt + (sh - tgt).normalized() * 0.005)   # controle e osso da mao coincidem (ik_err da eaw_rifle)

def apply_pose(p, fam, fp=False):
    body(**(fp_body(p["b"]) if fp else p["b"]))
    r, l = p["r"], p["l"]
    rg = p.get("rig")
    if fam["punho"]:   # cotovelos para baixo e colados as costelas
        pole("r", (-0.40, 0.05, 1.02)); pole("l", (0.40, 0.05, 1.02))
    if fp:
        # 1a pessoa: a camera e presa ao corpo; o tranco vai so no quadril e as maos ficam na tela
        if rg: rigid(*rg, scale=0.4, only=("pelvis",))
        r = (r[0], r[1], on_screen_pos(r[2]))
        l = (l[0], l[1], on_screen_pos(l[2])) if fam["punho"] else LOW_L
    if fam["punho"]:
        best_hand_c("r", *r, mode="fist"); best_hand_c("l", *l, mode="fist")
    else:
        best_hand_c("r", *r, mode="free" if fam["modo"] == "best" else "edge")
    if fam["punho"]: pass
    else:
        hand("l", *l); reach_fix("l", Vector(l[0]).normalized(), Vector(l[1]))
    if rg and not fp: rigid(*rg)
    if p.get("feet"): feet_off(*p["feet"])

BODY_DEF = dict(pelvis_yaw=25, pelvis_move=(0, 0, 0), spine_yaw=(-6, -5, -4), spine_lean=(4, 3, 2), neck_yaw=-6, head_pitch=-4)
def _lerp(a, b, t):
    if isinstance(a, (tuple, list)): return tuple(x + (y - x) * t for x, y in zip(a, b))
    return a + (b - a) * t
def _hl(ha, hb, t):
    from math import sin, pi
    A, B = Vector(ha[0]).normalized(), Vector(hb[0]).normalized()
    bl = A.lerp(B, t)
    if A.dot(B) < 0.2: bl += Z * 0.7 * sin(pi * t)   # laminas quase opostas: passa por cima (nao gira o pulso pelo meio)
    if bl.length < 1e-3: bl = Vector(ha[0])
    hn = Vector(ha[1]).normalized().lerp(Vector(hb[1]).normalized(), t)
    return (tuple(bl.normalized()), tuple(hn), _lerp(ha[2], hb[2], t))
def interp_pose(pa, pb_, t):
    """Pose no meio do caminho (corpo, maos, rigido e pes interpolados): via das pontes de combo."""
    ba = dict(BODY_DEF, **pa["b"]); bb = dict(BODY_DEF, **pb_["b"])
    b = {k: _lerp(ba[k], bb[k], t) for k in BODY_DEF}
    z = ((0, 0, 0), [])
    ra, rb = pa.get("rig") or z, pb_.get("rig") or z
    rots = {}
    for a_, d in ra[1]: rots[a_] = rots.get(a_, 0) + d * (1 - t)
    for a_, d in rb[1]: rots[a_] = rots.get(a_, 0) + d * t
    fa, fb = pa.get("feet") or (0, (0, 0, 0)), pb_.get("feet") or (0, (0, 0, 0))
    return {"b": b, "r": _hl(pa["r"], pb_["r"], t), "l": _hl(pa["l"], pb_["l"], t),
            "rig": (_lerp(ra[0], rb[0], t), list(rots.items())), "feet": (_lerp(fa[0], fb[0], t), _lerp(fa[1], fb[1], t))}
def with_vias(keys, n=2):
    """Acrescenta n poses intermediarias entre cada par de poses-chave."""
    out = [keys[0]]
    for (fa, pa), (fb, pb_) in zip(keys, keys[1:]):
        for i in range(1, n + 1):
            t = i / (n + 1); fr = int(round(fa + (fb - fa) * t))
            if fa < fr < fb and fr != out[-1][0]: out.append((fr, interp_pose(pa, pb_, t)))
        out.append((fb, pb_))
    return out

# ---------- dedos ----------
FIST = {"index": (82, 96, 62), "middle": (86, 96, 58), "ring": (88, 96, 56), "pinky": (92, 96, 56)}
OPEN = {"index": (6, 8, 4), "middle": (6, 8, 4), "ring": (8, 8, 4), "pinky": (10, 8, 4)}
def set_fingers(shape, sides=("l", "r")):
    for s in sides:
        for f, angs in shape.items():
            for i, a in enumerate(angs, 1): pb[f"{f}_0{i}_{s}"].rotation_quaternion = Quaternion((1, 0, 0), radians(a))
        if shape is FIST:
            pb[f"thumb_01_{s}"].rotation_quaternion = Euler((radians(-55), radians(20), radians(38))).to_quaternion()
            pb[f"thumb_02_{s}"].rotation_quaternion = Quaternion((1, 0, 0), radians(55))
            pb[f"thumb_03_{s}"].rotation_quaternion = Quaternion((1, 0, 0), radians(40))
        else:
            for i in (1, 2, 3): pb[f"thumb_0{i}_{s}"].rotation_quaternion = Quaternion((1, 0, 0), radians(5))
def key_fingers(fr):
    for s in ("l", "r"):
        for f in ("thumb", "index", "middle", "ring", "pinky"):
            for i in (1, 2, 3): pb[f"{f}_0{i}_{s}"].keyframe_insert("rotation_quaternion", frame=fr)
def fam_fingers(fam, fkeys=None):
    if not fam["punho"]:
        fingers(); return
    for fr, shape in (fkeys or [(1, FIST)]):
        set_fingers(shape); key_fingers(fr)

# ---------- medidas ----------
def measure_hands(a, f0, f1):
    """Desarmado: pico de velocidade de cada punho, torcao/dobra dos pulsos, IK das maos e dos pes."""
    sc = bpy.context.scene; arm.animation_data.action = a
    prev = {}; best = {"l": (0, 0.0), "r": (0, 0.0)}; ik = pe = tw = bd = 0.0
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        for s in ("l", "r"):
            h = mw @ pb[f"hand_{s}"].head
            if s in prev:
                v = (h - prev[s]).length * 30
                if v > best[s][1]: best[s] = (f, round(v, 1))
            prev[s] = h
            t, b = _tw(f"lowerarm_{s}", f"hand_{s}"); tw = max(tw, abs(t)); bd = max(bd, b)
        ik = max(ik, max((mw @ pb[f"hand_{s}"].head - mw @ pb[f"ctrl_hand_{s}"].head).length for s in ("l", "r")) * 100)
        pe = max(pe, max((mw @ pb[f"foot_{s}"].head - mw @ pb[f"ctrl_foot_{s}"].head).length for s in ("l", "r")) * 100)
    return {"pico_punho": best, "piores": {"pulso_torcao": round(tw, 1), "pulso_dobra": round(bd, 1), "ik_erro_cm": round(ik, 1), "pe_erro_cm": round(pe, 1)}}

def measure_fp_hands(a, f0, f1):
    sc = bpy.context.scene; arm.animation_data.action = a; off = []; blob = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        if not any(on_screen(to_cam(mw @ pb[f"hand_{s}"].head)) for s in ("l", "r")): off.append(f)
        for n in ("lowerarm_r", "hand_r", "lowerarm_l", "hand_l"):
            c = to_cam(mw @ pb[n].head)
            if 0 < c.x < 18 and on_screen(c, 1.3): blob.append(f); break
    return {"quadros_sem_mao_nem_lamina": off, "quadros_braco_colado_na_camera": blob}

def _ctrl_dirs(s):
    """Lamina/polegar e dedos que o controle da mao esta usando (inverso do hand() da eaw_lib)."""
    rb, rf = REST[s]
    rest = (mw @ arm.data.bones[f"ctrl_hand_{s}"].matrix_local).to_3x3().normalized()
    R = W(f"ctrl_hand_{s}").to_3x3().normalized() @ rest.inverted()
    return (R @ rb).normalized(), (R @ rf).normalized(), W(f"ctrl_hand_{s}").translation.copy()
def hands_pass(a, fam, keyframes):
    """Entre as poses-chave a rotacao da mao era so interpolada (o pulso torcia no meio). Aqui cada quadro segue a curva
    ja animada (mesmo arco e mesma posicao) e so a orientacao da mao e resolvida de novo, com continuidade."""
    sc = bpy.context.scene; arm.animation_data.action = a
    f0, f1 = min(keyframes), max(keyframes); _LASTH.clear()
    sides = ("r", "l") if fam["punho"] else ("r",)
    mode = "fist" if fam["punho"] else ("free" if fam["modo"] == "best" else "edge")
    prevq = {}
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        for s_ in sides:
            bl, fg, pos = _ctrl_dirs(s_)
            if f in keyframes:   # pose-chave: so registra a continuidade
                _LASTH[s_] = bl.copy() if mode == "fist" else fg.copy(); continue
            tw0, bd0 = _tw(f"lowerarm_{s_}", f"hand_{s_}")
            if bd0 > 80 or abs(tw0) > 60:   # so resolve de novo onde a interpolacao torce/dobra o pulso
                best_hand_c(s_, bl, fg, pos, mode=mode)
                tw1, bd1 = _tw(f"lowerarm_{s_}", f"hand_{s_}")
                if abs(tw1) + 1.5 * max(0, bd1 - 75) > abs(tw0) + 1.5 * max(0, bd0 - 75):   # piorou: volta ao interpolado
                    hand(s_, bl, fg, pos)
            _LASTH[s_] = bl.copy() if mode == "fist" else fg.copy()
            n = f"ctrl_hand_{s_}"; q = pb[n].rotation_quaternion
            if n in prevq and prevq[n].dot(q) < 0: pb[n].rotation_quaternion = -q
            prevq[n] = pb[n].rotation_quaternion.copy()
            pb[n].keyframe_insert("location", frame=f); pb[n].keyframe_insert("rotation_quaternion", frame=f)

SPRING_TRONCO = {k: v for k, v in SPRINGS.items() if k in ("spine_02", "spine_03", "neck_01", "head")}

def build_one(name, keys, fam, ein=(), eout=(), fp=False, fkeys=None, tipo="outro"):
    """keys = [(quadro, pose)]. SRC_ (IK) -> medidas -> assar (FK) -> mola no tronco."""
    full = name + ("_FP" if fp else "")
    t0 = time.time()
    a = new_action("SRC_" + full); fam_fingers(fam, fkeys); _LASTH.clear()
    if tipo == "ponte": keys = with_vias(keys, 2)
    for fr, p in keys:
        apply_pose(p, fam, fp); key(fr)
    ease(a, set(ein), set(eout))
    f0, f1 = keys[0][0], keys[-1][0]
    hands_pass(a, fam, {fr for fr, _ in keys})
    m = measure_hands(a, f0, f1) if fam["punho"] else measure(a, f0, f1)
    if fp: m["fp"] = measure_fp_hands(a, f0, f1) if fam["punho"] else measure_fp(a, f0, f1)
    out = bake(a, full)
    spring_pass(out, springs=SPRING_TRONCO if fam["punho"] else None)
    rig_mode("ik")
    m.update({"quadros": f1, "tipo": tipo, "familia": fam["nome"], "s": round(time.time() - t0, 1)})
    REL[full] = m; NOVAS.append(full)
    return m

# ======================================================================================
# Familias de uma mao: poses
# ======================================================================================
def SB(**k):   # atalho de body()
    return k

# ---------- Sabre: guarda/parry/ataques ja existem (eaw_poses); aqui entra o que faltava ----------
def from_poses(nm):
    last, wind, imp, ks = POSES[nm]
    return last, [(fr, P(b, rh, lh)) for fr, b, rh, lh in ks], wind, imp
SABRE = {
    "nome": "Sabre", "modo": "best", "punho": False, "peso": 1.0, "ponte": 10, "p_def": 6, "lamina_m": 0.85, "fio_unico": True,
    # reves da referencia e curto (espada de perto); girar o tronco no contato traz o arco para a frente
    "alcance": {"Corte_Dir": (0.95, 10.0, 0.10, 25.0)},
    "G": P({}, GUARD_R, LEFT_REST),
    "PARRY": P(*POSES["AS_Sabre_Parry"][3][0][1:]),
    "existentes": {"Corte_Esq": from_poses("AS_Sabre_Corte_Esq"), "Corte_Dir": from_poses("AS_Sabre_Corte_Dir"),
                   "DeCima": from_poses("AS_Sabre_DeCima"), "Estocada": from_poses("AS_Sabre_Estocada")},
    "ataques": {
        # de cima pela esquerda (versao de combo do golpe de cima): diagonal do alto a esquerda para baixo a direita
        "DeCima_Esq": (45, [
            (17, P(SB(pelvis_yaw=40, pelvis_move=(0, 0.03, 0.02), spine_yaw=(6, 6, 5), spine_lean=(-4, -3, -2), neck_yaw=-18, head_pitch=0),
                   ((0.55, 0.45, 0.7), (-0.5, -0.3, 0.8), (0.18, 0.02, 1.68)), ((0, -1, 0), (0.1, 0.2, -1), (0.26, 0.10, 0.98)))),
            (22, P(SB(pelvis_yaw=18, pelvis_move=(0, -0.06, -0.04), spine_yaw=(-4, -4, -3), spine_lean=(8, 6, 4), neck_yaw=-2, head_pitch=-6),
                   ((-0.45, -0.82, 0.35), (-0.6, 0.1, -0.8), (-0.10, -0.50, 1.50)), ((0, -1, 0), (0.3, 0.3, -1), (0.28, 0.06, 1.0)))),
            (27, P(SB(pelvis_yaw=6, pelvis_move=(0, -0.08, -0.07), spine_yaw=(-9, -8, -6), spine_lean=(14, 10, 6), neck_yaw=10, head_pitch=-10),
                   ((-0.65, -0.45, -0.6), (-0.4, 0.6, -0.7), (-0.42, -0.36, 1.02)), ((0, -1, 0), (0.4, 0.5, -0.8), (0.30, 0.16, 1.0)))),
        ], {17}, {22}, "decima"),
    },
}

# ---------- Faca: curta e rapida, mao esquerda aberta a frente (guarda de faca) ----------
FL_FWD = ((0, 0, 1), (0, -1, 0.3), (0.20, -0.32, 1.26))
def FL(pos): return ((0, 0, 1), (0, -1, 0.3), pos)
FACA = {
    "nome": "Faca", "modo": "best", "punho": False, "peso": 0.85, "ponte": 8, "p_def": 5, "lamina_m": 0.22, "fio_unico": True,
    # estocada da referencia (adaga) e curta: braco estendido no contato (ponta chegava a 74 cm)
    "alcance": {"estocada": (0.97, 8.0, 0.06)},
    "G": P(SB(pelvis_yaw=22, pelvis_move=(0, 0, -0.03), spine_yaw=(-6, -5, -4), spine_lean=(6, 4, 3), neck_yaw=-6, head_pitch=-4),
           ((0.05, -0.85, 0.5), (0.2, -0.5, -0.8), (-0.15, -0.34, 1.12)), FL_FWD),
    "PARRY": P(SB(pelvis_yaw=20, pelvis_move=(0, 0.02, -0.02), spine_yaw=(-6, -5, -4), spine_lean=(3, 2, 1), neck_yaw=-6, head_pitch=-6),
               ((0.5, -0.3, 0.8), (0, -0.2, 1), (-0.14, -0.38, 1.46)), FL((0.14, -0.34, 1.36))),
    "ataques": {
        "Corte_Esq": (41, [
            (15, P(SB(pelvis_yaw=10, pelvis_move=(0, 0.04, -0.02), spine_yaw=(-10, -9, -7), spine_lean=(3, 2, 1), neck_yaw=8),
                   ((-0.4, 0.5, 0.75), (0.5, -0.85, 0), (-0.36, -0.08, 1.32)), FL((0.18, -0.30, 1.24)))),
            (20, P(SB(pelvis_yaw=30, pelvis_move=(0, -0.05, -0.03), spine_yaw=(2, 2, 2), spine_lean=(7, 5, 3), neck_yaw=-10),
                   ((0.35, -0.94, 0.0), (1, 0.2, 0), (-0.02, -0.56, 1.28)), FL((0.24, -0.05, 1.18)))),
            (24, P(SB(pelvis_yaw=38, pelvis_move=(0, -0.06, -0.03), spine_yaw=(5, 5, 4), spine_lean=(7, 5, 3), neck_yaw=-16),
                   ((0.9, -0.3, -0.1), (0.3, 0.9, -0.2), (0.26, -0.40, 1.18)), FL((0.24, -0.02, 1.16)))),
        ], {15}, {20}, "corte"),
        "Corte_Dir": (41, [
            (15, P(SB(pelvis_yaw=40, pelvis_move=(0, -0.01, -0.02), spine_yaw=(6, 6, 5), spine_lean=(3, 2, 1), neck_yaw=-20),
                   ((0.6, 0.1, 0.8), (-0.5, -0.5, 0.3), (0.16, -0.18, 1.36)), FL((0.30, -0.10, 1.12)))),
            (20, P(SB(pelvis_yaw=16, pelvis_move=(0, -0.05, -0.03), spine_yaw=(-4, -4, -3), spine_lean=(7, 5, 3), neck_yaw=0),
                   ((-0.35, -0.94, 0), (-1, 0.2, 0), (-0.10, -0.56, 1.28)), FL((0.26, -0.08, 1.16)))),
            (24, P(SB(pelvis_yaw=2, pelvis_move=(0, -0.06, -0.03), spine_yaw=(-9, -9, -7), spine_lean=(7, 5, 3), neck_yaw=14),
                   ((-0.9, -0.3, -0.1), (0.3, -0.9, -0.2), (-0.44, -0.30, 1.18)), FL((0.28, -0.02, 1.12)))),
        ], {15}, {20}, "corte"),
        "DeCima": (45, [
            (17, P(SB(pelvis_yaw=18, pelvis_move=(0, 0.04, 0.0), spine_yaw=(-4, -3, -2), spine_lean=(-3, -2, -1), neck_yaw=-6, head_pitch=0),
                   ((0.05, -0.3, 0.95), (0, -0.95, -0.3), (-0.16, 0.02, 1.70)), FL((0.20, -0.32, 1.30)))),
            (22, P(SB(pelvis_yaw=26, pelvis_move=(0, -0.06, -0.05), spine_yaw=(-6, -5, -4), spine_lean=(9, 6, 4), neck_yaw=-6, head_pitch=-6),
                   ((0.05, -0.8, -0.6), (0, -0.6, 0.8), (-0.08, -0.50, 1.42)), FL((0.24, -0.02, 1.15)))),
            (27, P(SB(pelvis_yaw=28, pelvis_move=(0, -0.08, -0.07), spine_yaw=(-6, -5, -4), spine_lean=(13, 9, 6), neck_yaw=-6, head_pitch=-10),
                   ((0.05, -0.3, -0.95), (0, 0.95, -0.3), (-0.04, -0.42, 1.06)), FL((0.28, 0.08, 1.05)))),
        ], {17}, {22}, "decima"),
        "DeCima_Esq": (45, [
            (17, P(SB(pelvis_yaw=38, pelvis_move=(0, 0.02, 0.0), spine_yaw=(5, 5, 4), spine_lean=(-2, -1, 0), neck_yaw=-16, head_pitch=0),
                   ((0.6, 0.2, 0.75), (-0.6, -0.4, 0.6), (0.16, -0.06, 1.62)), FL((0.30, -0.10, 1.15)))),
            (22, P(SB(pelvis_yaw=18, pelvis_move=(0, -0.06, -0.05), spine_yaw=(-4, -4, -3), spine_lean=(9, 6, 4), neck_yaw=-2, head_pitch=-6),
                   ((-0.4, -0.8, -0.45), (-0.6, -0.1, -0.8), (-0.10, -0.52, 1.40)), FL((0.26, -0.04, 1.14)))),
            (27, P(SB(pelvis_yaw=6, pelvis_move=(0, -0.08, -0.07), spine_yaw=(-9, -8, -6), spine_lean=(13, 9, 6), neck_yaw=10, head_pitch=-10),
                   ((-0.7, -0.2, -0.7), (-0.2, 0.9, -0.4), (-0.40, -0.30, 1.05)), FL((0.28, 0.04, 1.08)))),
        ], {17}, {22}, "decima"),
        "Estocada": (35, [
            (13, P(SB(pelvis_yaw=12, pelvis_move=(0, 0.06, -0.03), spine_yaw=(-6, -5, -4), spine_lean=(2, 1, 0), neck_yaw=6),
                   ((0.05, -1, 0.15), (0.2, 0, -1), (-0.20, 0.04, 1.05)), FL((0.20, -0.36, 1.26)))),
            (17, P(SB(pelvis_yaw=28, pelvis_move=(0, -0.10, -0.05), spine_yaw=(-4, -3, -2), spine_lean=(9, 6, 4), neck_yaw=-4),
                   ((0.03, -1, 0.2), (0.2, 0, -1), (-0.10, -0.50, 1.16)), FL((0.26, 0.02, 1.16)))),
            (20, P(SB(pelvis_yaw=32, pelvis_move=(0, -0.14, -0.07), spine_yaw=(-4, -3, -2), spine_lean=(13, 9, 6), neck_yaw=-6),
                   ((0.02, -1, 0.15), (0.2, 0, -1), (-0.08, -0.60, 1.18)), FL((0.30, 0.12, 1.10)))),
        ], {13}, {17}, "estocada"),
        "Correndo": (36, [
            (10, P(RUN_W, ((-0.35, 0.75, 0.55), (0, -0.5, 0.85), (-0.30, 0.04, 1.58)), FL((0.24, -0.30, 1.22)))),
            (14, P(RUN_I, ((0.3, -0.85, -0.4), (0.1, -0.4, -0.9), (-0.02, -0.52, 1.34)), FL((0.28, 0.04, 1.05)))),
            (18, P(RUN_E, ((0.5, -0.3, -0.8), (-0.3, 0.6, -0.7), (0.16, -0.40, 1.02)), FL((0.32, 0.18, 1.02)))),
        ], {10}, {14}, "correndo"),
    },
}

# ---------- Machado (1 mao): arco largo, quadril gira mais, continua depois do impacto (peso na cabeca) ----------
# A dica dos dedos e a direcao do FIO (no SKM_Machado a cabeca sai para o lado dos dedos do osso weapon_r).
ML_REST = LEFT_REST
MACHADO = {
    "nome": "Machado", "modo": "exact", "punho": False, "peso": 1.3, "ponte": 12, "p_def": 8, "lamina_m": 0.6, "fio_unico": True,
    # mesmo caminho do sabre com lamina 25 cm mais curta: o corpo vai junto (arma pesada)
    "alcance": {"corte": (0.0, 8.0, 0.08), "decima": (0.0, 6.0, 0.06), "Corte_Dir": (0.97, 12.0, 0.12, 25.0)},
    "G": P({}, ((0.05, -0.40, 0.92), (0, -1, 0), (-0.20, -0.26, 1.10)), ML_REST),
    "PARRY": P(SB(pelvis_yaw=20, pelvis_move=(0, 0.02, 0.0), spine_yaw=(-6, -5, -4), spine_lean=(2, 1, 0), neck_yaw=-6, head_pitch=-6),
               ((0.6, -0.2, 0.77), (0, -1, 0), (-0.18, -0.40, 1.48)), ((0, -1, 0), (0.1, 0.1, -1), (0.26, 0.08, 0.95))),
    "ataques": {
        "Corte_Esq": (41, [
            (15, P(SB(pelvis_yaw=4, pelvis_move=(0, 0.07, 0.01), spine_yaw=(-14, -13, -10), spine_lean=(0, -1, -1), neck_yaw=12),
                   ((-0.35, 0.55, 0.75), (0.5, -0.85, 0), (-0.44, 0.06, 1.40)), ((0, -1, 0), (0.2, -0.6, -0.6), (0.22, -0.26, 1.12)))),
            (20, P(SB(pelvis_yaw=34, pelvis_move=(0, -0.06, -0.02), spine_yaw=(3, 3, 2), spine_lean=(8, 6, 3), neck_yaw=-12),
                   ((0.15, -1, 0.0), (1, 0.15, 0), (-0.06, -0.56, 1.22)), ((0, -1, 0), (0.3, 0.3, -1), (0.30, 0.06, 1.0)))),
            (24, P(SB(pelvis_yaw=46, pelvis_move=(0, -0.09, -0.04), spine_yaw=(9, 9, 7), spine_lean=(10, 7, 4), neck_yaw=-22),
                   ((0.95, -0.2, -0.2), (0.2, 0.95, -0.1), (0.30, -0.32, 1.08)), ((0, -1, 0), (0.5, 0.5, -0.7), (0.36, 0.24, 1.0)))),
        ], {15}, {20}, "corte"),
        "Corte_Dir": (41, [
            (15, P(SB(pelvis_yaw=46, pelvis_move=(0, -0.02, 0.0), spine_yaw=(8, 8, 6), spine_lean=(2, 1, 0), neck_yaw=-24),
                   ((0.55, 0.1, 0.83), (-0.85, -0.5, 0.1), (0.20, -0.08, 1.44)), ((0, -1, 0), (0.1, 0.2, -1), (0.24, 0.14, 0.98)))),
            (20, P(SB(pelvis_yaw=16, pelvis_move=(0, -0.06, -0.02), spine_yaw=(-5, -5, -4), spine_lean=(8, 6, 3), neck_yaw=0),
                   ((-0.15, -1, 0), (-1, 0.15, 0), (-0.10, -0.56, 1.24)), ((0, -1, 0), (0.3, 0.4, -1), (0.30, 0.14, 1.0)))),
            (24, P(SB(pelvis_yaw=0, pelvis_move=(0, -0.08, -0.03), spine_yaw=(-12, -11, -9), spine_lean=(10, 7, 4), neck_yaw=16),
                   ((-0.95, -0.2, -0.2), (0.2, -0.95, -0.1), (-0.52, -0.26, 1.10)), ((0, -1, 0), (0.4, 0.6, -0.8), (0.34, 0.20, 1.02)))),
        ], {15}, {20}, "corte"),
        "DeCima": (45, [
            (17, P(SB(pelvis_yaw=20, pelvis_move=(0, 0.06, 0.03), spine_yaw=(-4, -3, -2), spine_lean=(-7, -5, -3), neck_yaw=-6, head_pitch=2),
                   ((0.05, 0.75, 0.65), (0, -0.65, 0.75), (-0.12, 0.10, 1.76)), ((0, -1, 0), (0.1, -0.5, -0.8), (0.22, -0.30, 1.18)))),
            (22, P(SB(pelvis_yaw=28, pelvis_move=(0, -0.08, -0.06), spine_yaw=(-6, -5, -4), spine_lean=(11, 8, 5), neck_yaw=-6, head_pitch=-8),
                   ((0.05, -0.94, 0.34), (0, -0.34, -0.94), (-0.08, -0.50, 1.50)), ((0, -1, 0), (0.2, 0.2, -1), (0.28, 0.04, 0.98)))),
            (27, P(SB(pelvis_yaw=30, pelvis_move=(0, -0.10, -0.10), spine_yaw=(-6, -5, -4), spine_lean=(18, 13, 8), neck_yaw=-6, head_pitch=-12),
                   ((0.05, -0.6, -0.8), (-0.1, 0.8, -0.6), (-0.04, -0.50, 0.92)), ((0, -1, 0), (0.3, 0.4, -0.9), (0.32, 0.18, 0.98)))),
        ], {17}, {22}, "decima"),
        "DeCima_Esq": (45, [
            (17, P(SB(pelvis_yaw=44, pelvis_move=(0, 0.03, 0.02), spine_yaw=(7, 7, 5), spine_lean=(-5, -4, -2), neck_yaw=-18, head_pitch=0),
                   ((0.55, 0.45, 0.7), (-0.55, -0.55, 0.6), (0.18, 0.02, 1.66)), ((0, -1, 0), (0.1, 0.2, -1), (0.26, 0.10, 1.0)))),
            (22, P(SB(pelvis_yaw=18, pelvis_move=(0, -0.08, -0.06), spine_yaw=(-4, -4, -3), spine_lean=(11, 8, 5), neck_yaw=-2, head_pitch=-8),
                   ((-0.45, -0.8, -0.4), (-0.6, -0.2, -0.75), (-0.10, -0.52, 1.42)), ((0, -1, 0), (0.3, 0.3, -1), (0.28, 0.06, 1.0)))),
            (27, P(SB(pelvis_yaw=4, pelvis_move=(0, -0.10, -0.10), spine_yaw=(-10, -9, -7), spine_lean=(16, 11, 7), neck_yaw=12, head_pitch=-12),
                   ((-0.7, -0.3, -0.65), (-0.4, 0.5, -0.75), (-0.40, -0.30, 0.98)), ((0, -1, 0), (0.4, 0.5, -0.8), (0.30, 0.14, 1.0)))),
        ], {17}, {22}, "decima"),
        # estocada com o topo do machado (empurra a cabeca para a frente, fio para cima)
        "Estocada": (35, [
            (13, P(SB(pelvis_yaw=12, pelvis_move=(0, 0.06, 0.0), spine_yaw=(-6, -5, -4), spine_lean=(1, 0, 0), neck_yaw=6),
                   ((0.05, -1, 0.15), (0, 0, 1), (-0.20, 0.04, 1.18)), ((0, -1, 0), (0.2, -0.5, -0.8), (0.22, -0.18, 1.05)))),
            (17, P(SB(pelvis_yaw=28, pelvis_move=(0, -0.1, -0.03), spine_yaw=(-4, -3, -2), spine_lean=(8, 6, 4), neck_yaw=-4),
                   ((0.03, -1, 0.08), (0, 0, 1), (-0.10, -0.46, 1.28)), ((0, -1, 0), (0.3, 0.3, -0.9), (0.28, 0.15, 1.02)))),
            (20, P(SB(pelvis_yaw=32, pelvis_move=(0, -0.14, -0.05), spine_yaw=(-4, -3, -2), spine_lean=(12, 8, 5), neck_yaw=-6),
                   ((0.02, -1, 0.05), (0, 0, 1), (-0.08, -0.56, 1.30)), ((0, -1, 0), (0.4, 0.5, -0.8), (0.32, 0.25, 1.05)))),
        ], {13}, {17}, "estocada"),
        "Correndo": (36, [
            (10, P(RUN_W, ((-0.3, 0.6, 0.75), (0.1, -0.8, 0.5), (-0.30, 0.06, 1.64)), ((0, -1, 0.2), (0.1, -0.5, -0.8), (0.26, -0.32, 1.22)))),
            (14, P(RUN_I, ((0.35, -0.92, 0.15), (0.3, -0.1, -0.95), (0.0, -0.52, 1.40)), ((0, -1, 0), (0.3, 0.3, -1), (0.30, 0.05, 1.02)))),
            (18, P(RUN_E, ((0.6, -0.5, -0.6), (0.3, 0.5, -0.8), (0.22, -0.40, 1.0)), ((0, -1, 0), (0.5, 0.5, -0.7), (0.34, 0.20, 1.02)))),
        ], {10}, {14}, "correndo"),
    },
}

# ---------- Desarmado: punhos fechados na altura das macas do rosto, cotovelos colados ----------
# Mao fechada: "lamina" = lado do polegar, "dedos" = direcao dos nos dos dedos.
def FR_(pos, th=(0, 0.85, 0.5), kn=(0, -0.5, 0.85)): return (th, kn, pos)
GB_ = SB(pelvis_yaw=20, pelvis_move=(0, 0, -0.03), spine_yaw=(-5, -4, -3), spine_lean=(6, 5, 3), neck_yaw=-4, head_pitch=-4)
R_G = FR_((-0.10, -0.27, 1.43)); L_G = FR_((0.12, -0.34, 1.45))   # macas do rosto, a frente do queixo
def pr_(pos, kn=(0, -1, 0.05)): return ((1, 0, 0), kn, pos)    # punho direito deitado (palma para baixo)
def pl_(pos, kn=(0, -1, 0.05)): return ((-1, 0, 0), kn, pos)   # punho esquerdo deitado
def hk(pos, kn): return ((0, 0, 1), kn, pos)                    # gancho: polegar para cima
DESARMADO = {
    "nome": "Desarmado", "modo": "exact", "punho": True, "peso": 0.9, "ponte": 7, "p_def": 5,
    "G": P(GB_, R_G, L_G),
    "PARRY": P(SB(pelvis_yaw=18, pelvis_move=(0, 0, -0.04), spine_yaw=(-4, -3, -2), spine_lean=(8, 6, 4), neck_yaw=-4, head_pitch=-12),
               ((1, 0, 0), (0, -0.15, 1), (-0.08, -0.24, 1.64)), ((-1, 0, 0), (0, -0.15, 1), (0.11, -0.26, 1.64))),
    "ataques": {
        # jab de esquerda (rapido, ombro esquerdo a frente)
        "Soco_Esq": (35, [
            (13, P(SB(pelvis_yaw=24, pelvis_move=(0, 0.03, -0.03), spine_yaw=(-5, -4, -3), spine_lean=(4, 3, 2), neck_yaw=-4, head_pitch=-8),
                   R_G, pl_((0.12, -0.26, 1.48)))),
            (17, P(SB(pelvis_yaw=12, pelvis_move=(0, -0.06, -0.04), spine_yaw=(-8, -8, -6), spine_lean=(8, 6, 4), neck_yaw=4, head_pitch=-8),
                   R_G, pl_((0.06, -0.54, 1.52), (0, -1, 0)))),
            (20, P(SB(pelvis_yaw=14, pelvis_move=(0, -0.05, -0.04), spine_yaw=(-7, -7, -5), spine_lean=(7, 5, 4), neck_yaw=3, head_pitch=-8),
                   R_G, pl_((0.08, -0.48, 1.51), (0, -1, 0)))),
        ], {13}, {17}, "estocada"),
        # direto de direita (gira o quadril e passa o peso para a frente)
        "Soco_Dir": (35, [
            (13, P(SB(pelvis_yaw=20, pelvis_move=(0, 0.04, -0.03), spine_yaw=(-7, -6, -5), spine_lean=(4, 3, 2), neck_yaw=-2, head_pitch=-8),
                   pr_((-0.12, -0.16, 1.47)), L_G)),
            (17, P(SB(pelvis_yaw=44, pelvis_move=(0, -0.08, -0.05), spine_yaw=(6, 6, 5), spine_lean=(8, 6, 4), neck_yaw=-14, head_pitch=-8),
                   pr_((-0.04, -0.55, 1.50), (0, -1, 0)), FR_((0.10, -0.22, 1.50)))),
            (20, P(SB(pelvis_yaw=42, pelvis_move=(0, -0.07, -0.05), spine_yaw=(5, 5, 4), spine_lean=(7, 5, 4), neck_yaw=-12, head_pitch=-8),
                   pr_((-0.05, -0.50, 1.50), (0, -1, 0)), FR_((0.10, -0.22, 1.50)))),
        ], {13}, {17}, "estocada"),
        # gancho de direita: vai da direita para a esquerda (= corte para a esquerda)
        "Gancho_Dir": (41, [
            (15, P(SB(pelvis_yaw=10, pelvis_move=(0, 0.04, -0.03), spine_yaw=(-10, -9, -7), spine_lean=(4, 3, 2), neck_yaw=6, head_pitch=-8),
                   hk((-0.32, -0.24, 1.44), (0.2, -0.95, 0.1)), L_G)),
            (20, P(SB(pelvis_yaw=40, pelvis_move=(0, -0.05, -0.05), spine_yaw=(6, 6, 5), spine_lean=(7, 5, 3), neck_yaw=-14, head_pitch=-8),
                   hk((-0.02, -0.44, 1.50), (0.95, -0.3, 0)), FR_((0.11, -0.24, 1.50)))),
            (24, P(SB(pelvis_yaw=48, pelvis_move=(0, -0.06, -0.05), spine_yaw=(9, 9, 7), spine_lean=(7, 5, 3), neck_yaw=-18, head_pitch=-8),
                   hk((0.18, -0.34, 1.44), (0.85, 0.5, 0)), FR_((0.11, -0.22, 1.50)))),
        ], {15}, {20}, "corte"),
        # gancho de esquerda: da esquerda para a direita (= corte para a direita)
        "Gancho_Esq": (41, [
            (15, P(SB(pelvis_yaw=34, pelvis_move=(0, 0.02, -0.03), spine_yaw=(6, 5, 4), spine_lean=(4, 3, 2), neck_yaw=-10, head_pitch=-8),
                   R_G, hk((0.30, -0.22, 1.44), (-0.2, -0.95, 0.1)))),
            (20, P(SB(pelvis_yaw=8, pelvis_move=(0, -0.05, -0.05), spine_yaw=(-8, -8, -6), spine_lean=(7, 5, 3), neck_yaw=8, head_pitch=-8),
                   R_G, hk((0.02, -0.44, 1.50), (-0.95, -0.3, 0)))),
            (24, P(SB(pelvis_yaw=0, pelvis_move=(0, -0.06, -0.05), spine_yaw=(-11, -10, -8), spine_lean=(7, 5, 3), neck_yaw=12, head_pitch=-8),
                   R_G, hk((-0.16, -0.34, 1.44), (-0.85, 0.5, 0)))),
        ], {15}, {20}, "corte"),
        # de cima (soco por cima, de direita)
        "DeCima": (45, [
            (17, P(SB(pelvis_yaw=14, pelvis_move=(0, 0.05, -0.01), spine_yaw=(-8, -7, -5), spine_lean=(-2, -1, 0), neck_yaw=0, head_pitch=-4),
                   ((1, 0, 0), (0, -0.3, 0.95), (-0.26, 0.0, 1.66)), L_G)),
            (22, P(SB(pelvis_yaw=40, pelvis_move=(0, -0.08, -0.06), spine_yaw=(5, 5, 4), spine_lean=(10, 7, 5), neck_yaw=-12, head_pitch=-6),
                   ((1, 0, 0), (0, -0.8, -0.6), (-0.04, -0.50, 1.52)), FR_((0.10, -0.22, 1.48)))),
            (27, P(SB(pelvis_yaw=44, pelvis_move=(0, -0.09, -0.07), spine_yaw=(7, 7, 5), spine_lean=(13, 9, 6), neck_yaw=-14, head_pitch=-8),
                   ((1, 0, 0), (0.15, -0.7, -0.7), (0.06, -0.42, 1.25)), FR_((0.10, -0.20, 1.46)))),
        ], {17}, {22}, "decima"),
        # de cima de esquerda (versao de combo)
        "DeCima_Esq": (45, [
            (17, P(SB(pelvis_yaw=32, pelvis_move=(0, 0.04, -0.01), spine_yaw=(6, 5, 4), spine_lean=(-2, -1, 0), neck_yaw=-8, head_pitch=-4),
                   R_G, ((-1, 0, 0), (0, -0.3, 0.95), (0.28, 0.0, 1.66)))),
            (22, P(SB(pelvis_yaw=6, pelvis_move=(0, -0.08, -0.06), spine_yaw=(-8, -8, -6), spine_lean=(10, 7, 5), neck_yaw=8, head_pitch=-6),
                   FR_((-0.10, -0.20, 1.48)), ((-1, 0, 0), (0, -0.8, -0.6), (0.06, -0.50, 1.52)))),
            (27, P(SB(pelvis_yaw=2, pelvis_move=(0, -0.09, -0.07), spine_yaw=(-10, -9, -7), spine_lean=(13, 9, 6), neck_yaw=10, head_pitch=-8),
                   FR_((-0.10, -0.20, 1.46)), ((-1, 0, 0), (-0.15, -0.7, -0.7), (-0.06, -0.42, 1.25)))),
        ], {17}, {22}, "decima"),
        # correndo: direita por cima sem parar a corrida
        "Correndo": (36, [
            (10, P(RUN_W, ((1, 0, 0), (0, -0.5, 0.85), (-0.34, 0.0, 1.55)), FR_((0.20, -0.10, 1.30)))),
            (14, P(RUN_I, ((1, 0, 0), (0.3, -0.95, -0.1), (-0.02, -0.55, 1.48)), FR_((0.20, -0.06, 1.30)))),
            (18, P(RUN_E, ((1, 0, 0), (0.5, -0.6, -0.6), (0.12, -0.45, 1.30)), FR_((0.22, 0.02, 1.26)))),
        ], {10}, {14}, "correndo"),
        # empurrao com as duas maos abertas no peito (quebra a guarda, como o chute)
        "Empurrao": (30, [
            (8, P(SB(pelvis_yaw=18, pelvis_move=(0, 0.05, -0.04), spine_yaw=(-4, -3, -2), spine_lean=(0, -1, -1), neck_yaw=-4, head_pitch=-6),
                  ((1, 0, 0), (0, -0.2, 1), (-0.14, -0.18, 1.34)), ((-1, 0, 0), (0, -0.2, 1), (0.16, -0.18, 1.34)))),
            (12, P(SB(pelvis_yaw=16, pelvis_move=(0, -0.10, -0.05), spine_yaw=(-4, -3, -2), spine_lean=(10, 8, 5), neck_yaw=-4, head_pitch=-6),
                   ((1, 0, 0), (0, -0.4, 0.9), (-0.14, -0.55, 1.36)), ((-1, 0, 0), (0, -0.4, 0.9), (0.16, -0.55, 1.36)))),
            (15, P(SB(pelvis_yaw=16, pelvis_move=(0, -0.10, -0.05), spine_yaw=(-4, -3, -2), spine_lean=(10, 8, 5), neck_yaw=-4, head_pitch=-6),
                   ((1, 0, 0), (0, -0.4, 0.9), (-0.14, -0.53, 1.36)), ((-1, 0, 0), (0, -0.4, 0.9), (0.16, -0.53, 1.36)))),
        ], {8}, {12}, "empurrao"),
    },
}
FAMS_1M = {"sabre": SABRE, "faca": FACA, "machado": MACHADO, "desarmado": DESARMADO}

# Medidas da referencia (2026-11-29): as familias com tabela usam as poses medidas onde a referencia tem a animacao.
exec(open(os.path.join(AQUI, "combate_referencia.py"), encoding="utf-8").read(), globals())
exec(open(os.path.join(AQUI, "sintese_golpe.py"), encoding="utf-8").read(), globals())
FAMS_REF = {"faca": FACA_REF, "sabre": SABRE_REF, "machado": SABRE_REF, "desarmado": FIST_REF}

# ======================================================================================
# Defesas, reacoes e esquivas (mesma receita para todas as familias de uma mao)
# ======================================================================================
IMPACTO = {   # direcao do golpe que bateu na guarda -> (empurra as maos, corpo rigido)
    "Defesa_Alta": ((0, 0.05, -0.08), ((0, 0.03, -0.03), [("x", -4)])),
    "Defesa_Esq": ((-0.08, 0.03, 0.0), ((-0.02, 0.02, -0.02), [("z", -6)])),
    "Defesa_Dir": ((0.08, 0.03, 0.0), ((0.02, 0.02, -0.02), [("z", 6)])),
    "Defesa_Estocada": ((0, 0.10, -0.02), ((0, 0.06, -0.02), [("x", -5)])),
}
ATORD = {     # de onde veio o empurrao -> (mao da arma, mao livre, corpo rigido)
    "Frente": ((0, 0.10, 0.12), (0.05, 0.12, 0.15), ((0, 0.10, -0.04), [("x", -12)])),
    "Tras": ((0, -0.04, -0.06), (0, -0.04, -0.04), ((0, -0.08, -0.03), [("x", 10)])),
    "Esq": ((-0.10, 0, 0.06), (-0.06, 0, 0.10), ((-0.08, 0, -0.03), [("y", -10)])),
    "Dir": ((0.10, 0, 0.06), (0.10, 0, 0.05), ((0.08, 0, -0.03), [("y", 10)])),
}
ESQ = {       # direcao da esquiva -> (deslocamento do corpo, giro)
    "Frente": ((0, -1, 0), [("x", 8)]), "Tras": ((0, 1, 0), [("x", -6)]),
    "Esq": ((1, 0, 0), [("y", 8)]), "Dir": ((-1, 0, 0), [("y", -8)]),
}
def F(fr, peso):   # escala o tempo pelo peso da arma
    return 1 + int(round((fr - 1) * peso))

def defesas_1m(fam, fp):
    G, Pp, w = fam["G"], fam["PARRY"], fam["peso"]
    nm = "AS_" + fam["nome"] + "_"
    def go(n, keys, ein=(), eout=(), tipo="defesa"):
        build_one(nm + n, keys, fam, ein, eout, fp=fp, tipo=tipo)
    for n, (dh, rg) in IMPACTO.items():
        if fam["punho"]:   # bracos colados no rosto: o golpe empurra o corpo, os punhos andam pouco
            dh = tuple(0.4 * x for x in dh)
        hit = var(Pp, dr=dh, dl=dh if fam["punho"] else None, rig=rg, k=w)
        reb = var(Pp, dr=dh, dl=dh if fam["punho"] else None, rig=rg, k=-0.25 * w)
        go(n, [(1, Pp), (F(4, w), hit), (F(7, w), reb), (F(12, w), Pp)], eout={F(4, w)})
    # guarda quebrada: defendeu sem folego -> a arma voa para cima e para tras, o corpo recua aberto
    up = (-0.15, 0.15, 0.15)
    go("Defesa_Quebrada", [(1, Pp),
                           (F(5, w), var(Pp, b={"head_pitch": 6}, dr=up, dl=(-up[0], up[1], up[2]), rig=((0, 0.10, -0.02), [("x", -10)]))),
                           (F(12, w), var(Pp, b={"head_pitch": 2}, dr=(-0.10, 0.10, -0.05), dl=(0.05, 0.08, -0.08), rig=((0, 0.12, -0.07), [("x", -6)]))),
                           (F(20, w), var(G, rig=((0, 0.06, -0.04), [("x", -2)]))),
                           (F(28, w), G)], eout={F(5, w)})
    # desvio: a arma joga a lamina do outro para fora (para a direita) e volta
    br = Pp["r"]; q = Quaternion(Vector((0, 1, 0)), radians(0 if fam["punho"] else -40))
    sweep = ((q @ Vector(br[0]))[:], br[1], vadd(br[2], (-0.16, -0.04, -0.06) if fam["punho"] else (-0.22, 0.04, -0.10)))
    go("Desvio", [(1, Pp), (F(4, w), var(Pp, r=sweep, rig=((0, 0, 0), [("z", -10)]))),
                  (F(8, w), var(Pp, r=(sweep[0], sweep[1], vadd(sweep[2], (0.03, 0, 0.02))), rig=((0, 0, 0), [("z", -8)]))),
                  (F(16, w), G)], eout={F(4, w)})
    for d, (dr, dl, rg) in ATORD.items():
        dl2 = dl if not fam["punho"] else dr
        go("Atordoado_" + d, [(1, G), (F(5, w), var(G, dr=dr, dl=dl2, rig=rg)), (F(12, w), var(G, dr=dr, dl=dl2, rig=rg, k=0.6)),
                              (F(20, w), var(G, dr=dr, dl=dl2, rig=rg, k=0.25)), (F(28, w), G)], eout={F(5, w)}, tipo="reacao")
        go("Reacao_" + d, [(1, G), (3, var(G, dr=dr, dl=dl2, rig=rg, k=0.6)), (7, var(G, dr=dr, dl=dl2, rig=rg, k=-0.15)), (16, G)],
           eout={3}, tipo="reacao")
    for d, (dv, rot) in ESQ.items():
        dv = Vector(dv)
        go("Esquiva_" + d, [(1, G), (4, var(G, rig=((0, 0, -0.06), []))),
                            (9, var(G, rig=(tuple(dv * 0.05), rot), feet=(0.06, tuple(dv * 0.05)))),
                            (14, var(G, rig=(tuple(dv * 0.03 + Vector((0, 0, -0.08))), [(a, g * 0.5) for a, g in rot]))),
                            (22, G)], ein={4}, tipo="esquiva")

def basicos_1m(fam, fp):
    """Guarda, ataques novos, parry, bloqueado e finta da familia."""
    G, Pp = fam["G"], fam["PARRY"]; nm = "AS_" + fam["nome"] + "_"
    if fam["nome"] != "Sabre":
        bz = (0, 0, -0.006)
        build_one(nm + "Guarda", [(1, G), (30, var(G, b={"pelvis_move": vadd(G["b"].get("pelvis_move", (0, 0, 0)), bz)}, dr=bz, dl=bz)), (60, G)],
                  fam, fp=fp, tipo="guarda")
    for an, (last, ks, ein, eout, tipo) in fam["ataques"].items():
        fk = [(1, FIST), (6, OPEN), (20, OPEN), (30, FIST)] if an == "Empurrao" else None
        build_one(nm + an, [(1, G)] + ks + [(last, G)], fam, ein, eout, fp=fp, fkeys=fk, tipo=tipo)
    if fam["nome"] != "Sabre":
        build_one(nm + "Parry", [(1, G), (5, Pp), (10, Pp), (20, G)], fam, eout={5}, fp=fp, tipo="defesa")
        imp = fam["ataques"]["Gancho_Dir" if fam["punho"] else "Corte_Esq"][1]
        hit = imp[1][1]; wind = imp[0][1]
        bounce = var(hit, b={"spine_lean": (-2, -2, -1), "pelvis_move": (0, 0.04, -0.02)}, dr=(-0.14, 0.25, 0.12))
        build_one(nm + "Bloqueado", [(1, hit), (5, bounce), (17, G)], fam, eout={5}, fp=fp, tipo="defesa")
        build_one(nm + "Finta", [(1, G), (11, wind), (19, G)], fam, fp=fp, tipo="defesa")

def pontes_1m(fam, fp):
    """Pontes de combo (fim do golpe A -> preparacao do golpe B) e de cancelar o golpe para a defesa."""
    at = dict(fam.get("existentes", {}))
    for an, v in fam["ataques"].items():
        if v[4] in ("corte", "decima", "estocada"): at[an] = v[:4]
    nm = "AS_" + fam["nome"] + "_"
    for a_, (la, ka, _, _) in at.items():
        fim = ka[-1][1]; prep = ka[0][1]
        for b_, (lb, kb, _, _) in at.items():
            if a_ == b_: continue
            build_one(nm + "Combo_" + a_.replace("_", "") + "_" + b_.replace("_", ""), [(1, fim), (fam["ponte"], kb[0][1])], fam, fp=fp, tipo="ponte")
        build_one(nm + a_.replace("_", "") + "_ParaDefesa", [(1, prep), (fam["p_def"], fam["PARRY"])], fam, fp=fp, tipo="ponte")

# ======================================================================================
# Mosquete com baioneta (2 maos): linha do tempo do eaw_rifle (arma + maos presas na arma)
# ======================================================================================
def mrig(fn0, move=(0, 0, 0), rots=(), feet=None, arma=None):
    def fn():
        fn0()
        sc = 0.4 if globals().get("FP") else 1.0
        if arma:
            mv, ax, dg = arma
            C = rp(0.0); R = Matrix.Rotation(radians(dg), 4, Vector(ax))
            setW("arma", Matrix.Translation(C + Vector(mv)) @ R @ Matrix.Translation(-C) @ W("arma")); rod(); cock(0)
        rigid(move, rots, sc, only=("pelvis",) if globals().get("FP") else None)   # 1a pessoa: so o quadril (camera presa ao corpo)
        if feet: feet_off(*feet)
    fn.lift = getattr(fn0, "lift", 1.0); fn.fp_shift = getattr(fn0, "fp_shift", None)
    return fn
def kscale(rg, k): return (tuple(m * k for m in rg[0]), [(a, d * k) for a, d in rg[1]])

EST_ALTA_W = b_pose((-0.18, 0.12, 1.22), (0.05, -1, 0.12), sl=0.40, pel=(0, 0.05, 0), yaw=-22, lean=(2, 1, 0),
                    pr=(-0.5, 0.35, 1.15), pl=(0.40, -0.25, 1.0), dl=(0.02, -0.06, 0), lift=0.5)
EST_ALTA_I = b_pose((-0.12, -0.38, 1.40), (0.02, -1, 0.10), sl=0.33, pel=(0, -0.15, -0.06), yaw=-10, lean=(11, 8, 6), look=6,
                    pr=(-0.5, 0.1, 1.3), pl=(0.40, -0.35, 1.15), dl=(0.02, -0.10, 0), lift=0.10)
DC_W = b_pose((-0.16, 0.0, 1.40), (0.05, -0.45, 0.89), up=(0, 0.89, 0.45), sl=0.40, pel=(0, 0.05, 0.02), yaw=-12, lean=(-4, -3, -2), look=2,
              pr=(-0.55, 0.3, 1.40), pl=(0.45, 0.0, 1.4), lift=0.0, fp_shift=(0, -0.06, -0.24))
DC_I = b_pose((-0.12, -0.30, 1.38), (0.03, -0.95, -0.30), up=(0, -0.3, 1), sl=0.45, pel=(0, -0.10, -0.06), yaw=-10, lean=(12, 9, 6), look=-6,
              pr=(-0.5, 0.1, 1.2), pl=(0.40, -0.25, 1.2), lift=0.1, fp_shift=(0, -0.04, -0.10))
DC_E = b_pose((-0.10, -0.28, 1.12), (0.02, -0.70, -0.71), up=(0, -0.7, 0.7), sl=0.45, pel=(0, -0.12, -0.10), yaw=-10, lean=(17, 12, 8), look=-12,
              pr=(-0.5, 0.1, 1.0), pl=(0.40, -0.25, 1.0), lift=0.3)
THRUST_RUN = b_pose((-0.12, -0.42, 1.10), (0.02, -1, 0.02), sl=0.33, pel=(0, -0.18, -0.08), yaw=-10, lean=(15, 11, 7), look=6,
                    pr=(-0.5, 0.1, 1.05), pl=(0.40, -0.35, 0.95), dl=(0.02, -0.10, 0), lift=0.45)
MOSQ_NOVOS = {
    "AS_Mosquete_Estocada_Alta": [(1, GA, "ease", att(0.42)), (13, EST_ALTA_W, "ease", att(0.40)), (20, EST_ALTA_I, "in", att(0.33)), (35, GA, "ease", att(0.42))],
    "AS_Mosquete_DeCima": [(1, GA, "ease", att(0.42)), (17, DC_W, "ease", att(0.40)), (22, DC_I, "in", att(0.45)), (27, DC_E, "out", att(0.45)), (45, GA, "ease", att(0.42))],
    "AS_Mosquete_Correndo": [(1, GA, "ease", att(0.42)), (10, CHARGE, "ease", att(0.40)), (18, THRUST_RUN, "in", att(0.33)), (36, GA, "ease", att(0.42))],
}
# golpes do mosquete para as pontes: (preparacao, sl), (fim do golpe, sl)
def _bk(nm, iw, ie):
    k = BAY[nm]; return (k[iw][1], k[iw][3]["l"] if len(k[iw]) > 3 else 0.40), (k[ie][1], k[ie][3]["l"] if len(k[ie]) > 3 else 0.36)
MOSQ_AT = {
    "Estocada": ((CHARGE, 0.40), (THRUST, 0.33)),
    "EstocadaLonga": _bk("AS_Mosquete_EstocadaLonga", 1, -2),
    "Coronhada": ((BAY["AS_Mosquete_Coronhada"][1][1], 0.50), (BAY["AS_Mosquete_Coronhada"][2][1], 0.42)),
    "EstocadaAlta": ((EST_ALTA_W, 0.40), (EST_ALTA_I, 0.33)),
    "DeCima": ((DC_W, 0.40), (DC_E, 0.45)),
}
M_IMP = {   # impacto na guarda: (pose de defesa, sl, deslocamento/giro da arma, corpo rigido)
    "Defesa_Alta": (DEF_ALTA, 0.58, ((0, 0.02, -0.06), (1, 0, 0), 0), ((0, 0.03, -0.05), [("x", -4)])),
    "Defesa_Esq": (DEF_ESQ, 0.44, ((-0.06, 0.03, 0), (0, 0, 1), -4), ((-0.02, 0.02, -0.03), [("z", -5)])),
    "Defesa_Dir": (DEF_DIR, 0.52, ((0.06, 0.03, 0), (0, 0, 1), 4), ((0.02, 0.02, -0.03), [("z", 5)])),
    "Defesa_Estocada": (GA, 0.42, ((0, 0.05, 0), (0, 0, 1), -10), ((0, 0.04, -0.02), [("x", -4)])),
}
MOSQ = {"nome": "Mosquete", "peso": 1.2, "ponte": 12, "p_def": 7}

def build_m(name, keys, fp, tipo):
    global FP
    FP = fp; full = name + ("_FP" if fp else ""); t0 = time.time()
    src = timeline(full, keys, fp=fp)
    f0, f1 = keys[0][0], keys[-1][0]
    mh = measure_hands(src, f0, f1)["piores"]
    m = {"piores": {"ik_erro_cm": worst[0], "q_ik": worst[1], "pulso_torcao": mh["pulso_torcao"], "pulso_dobra": mh["pulso_dobra"]}}
    if fp: m["fp"] = measure_fp_rifle(src, f0, f1)
    bake(src, full); rig_mode("ik")
    m.update({"quadros": f1, "tipo": tipo, "familia": "Mosquete", "s": round(time.time() - t0, 1)})
    REL[full] = m; NOVAS.append(full); FP = False
    return m

def cam_rifle(b):
    """Camera de 1a pessoa das armas de fogo no jogo (AEAWCharacter: corpo igual ao de 3a, olho a 158 cm, 6 cm a frente)."""
    return Vector((-(b.y - E_CAM.y) * 100, -b.x * 100, (b.z - E_CAM.z) * 100))
def measure_fp_rifle(a, f0, f1):
    sc = bpy.context.scene; arm.animation_data.action = a; off = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        pts = [mw @ pb["arma_boca"].head, mw @ pb["arma_ponta"].head, mw @ pb["hand_l"].head, mw @ pb["hand_r"].head]
        if not any(on_screen(cam_rifle(p)) for p in pts): off.append(f)
    return {"quadros_sem_arma_na_tela": off}

def build_mosquete(fp):
    w = MOSQ["peso"]
    for n, ks in MOSQ_NOVOS.items():
        build_m(n, ks, fp, "ataque")
    for n, (base, sl, arma_, rg) in M_IMP.items():
        hit = mrig(base, *rg, arma=arma_); reb = mrig(base, *kscale(rg, -0.25))
        build_m("AS_Mosquete_" + n, [(1, base, "ease", att(sl)), (F(4, w), hit, "out", att(sl)), (F(7, w), reb, "ease", att(sl)),
                                     (F(12, w), base, "ease", att(sl))], fp, "defesa")
    A = att(0.42)
    build_m("AS_Mosquete_Defesa_Quebrada", [(1, GA, "ease", A),
            (F(5, w), mrig(GA, (0, 0.10, -0.02), [("x", -10)], arma=((0, 0.06, 0.12), (1, 0, 0), 25)), "out", A),
            (F(12, w), mrig(GA, (0, 0.12, -0.07), [("x", -6)], arma=((0, 0.03, 0.04), (1, 0, 0), 10)), "ease", A),
            (F(20, w), mrig(GA, (0, 0.06, -0.04), [("x", -2)]), "ease", A), (F(28, w), GA, "ease", A)], fp, "defesa")
    build_m("AS_Mosquete_Desvio", [(1, GA, "ease", A),
            (F(4, w), mrig(GA, (0, 0, 0), [("z", -6)], arma=((-0.04, 0, 0.02), (0, 0, 1), -22)), "out", A),
            (F(8, w), mrig(GA, (0, 0, 0), [("z", -5)], arma=((-0.03, 0, 0.02), (0, 0, 1), -18)), "ease", A),
            (F(16, w), GA, "ease", A)], fp, "defesa")
    for d, (_, _, rg) in ATORD.items():
        build_m("AS_Mosquete_Atordoado_" + d, [(1, GA, "ease", A), (F(5, w), mrig(GA, *rg), "out", A), (F(12, w), mrig(GA, *kscale(rg, 0.6)), "ease", A),
                                              (F(20, w), mrig(GA, *kscale(rg, 0.25)), "ease", A), (F(28, w), GA, "ease", A)], fp, "reacao")
        build_m("AS_Mosquete_Reacao_" + d, [(1, GA, "ease", A), (3, mrig(GA, *kscale(rg, 0.6)), "out", A),
                                           (7, mrig(GA, *kscale(rg, -0.15)), "ease", A), (16, GA, "ease", A)], fp, "reacao")
    for d, (dv, rot) in ESQ.items():
        dv = Vector(dv)
        build_m("AS_Mosquete_Esquiva_" + d, [(1, GA, "ease", A), (4, mrig(GA, (0, 0, -0.06)), "ease", A),
                (9, mrig(GA, tuple(dv * 0.05), rot, feet=(0.06, tuple(dv * 0.05))), "out", A),
                (14, mrig(GA, tuple(dv * 0.03 + Vector((0, 0, -0.08))), [(a, g * 0.5) for a, g in rot]), "ease", A),
                (22, GA, "ease", A)], fp, "esquiva")
    build_mosquete_ref(fp)   # correr, guardar e sacar pela lanca da referencia
    NOVOS_AT.clear(); NOVOS_AT.update(build_mosquete_golpes_ref(fp))
    AT = dict(MOSQ_AT); AT.update(NOVOS_AT)   # golpes pela lanca: as pontes saem/chegam nas poses novas
    for a_, (pa, fa) in AT.items():
        for b_, (pb_, fb) in AT.items():
            if a_ == b_: continue
            a0 = {"r": 1} if a_ == "EstocadaLonga" and a_ not in NOVOS_AT else att(fa[1])   # fim da estocada longa antiga: mao esquerda solta
            build_m("AS_Mosquete_Combo_" + a_ + "_" + b_, [(1, fa[0], "ease", a0), (MOSQ["ponte"], pb_[0], "ease", att(pb_[1]))], fp, "ponte")
        build_m("AS_Mosquete_" + a_ + "_ParaDefesa", [(1, pa[0], "ease", att(pa[1])), (MOSQ["p_def"], DEF_ALTA, "ease", att(0.58))], fp, "ponte")

# ---------- Mosquete: correr, guardar e sacar pela lanca da referencia (2 maos numa haste) ----------
# Da lanca sai, a cada quadro-chave: onde a mao direita segura (pelo angulo do braco e o comprimento do NOSSO braco), a
# direcao da haste, o "cima" dela, onde a mao esquerda fica ao longo da haste (ou solta) e o giro/inclinacao do corpo.
# O mosquete e posto igual a haste e as maos ficam presas nele (como o resto do mosquete).
MOSQ_REF = {"psa": "ANIM_spear/AnimSet/ANIM_3p_spear.psa", "p": "3p_spear_", "comp_m": 1.50}
def _mosq_pose_ref(m, virar=True, sl_lim=(0.25, 0.65), ombro_posado=False):
    _setup(); V = lambda n: _v(m[n][0])
    q = _q(m["arma_r"][1]); fwd = (q @ Vector((1, 0, 0))).normalized(); up = (q @ Vector((0, 0, 1))).normalized()
    if virar and fwd.y > 0.3 and fwd.z < 0.2: fwd = -fwd   # a ponta do mosquete vai para a frente (a lanca as vezes aponta o cabo)
    # (virar=False: coronhada, em que a referencia golpeia com o cabo para a frente)
    ombro = _rest("upperarm_r").translation
    off = (V("pulso_r") - V("ombro_r")) * _A
    grip = ombro + off
    lado = V("pulso_l") - V("pulso_r"); ao_longo = lado.dot(fwd); fora = (lado - fwd * ao_longo).length
    esq = fora < 14.0 and ao_longo > 5.0
    sl = max(sl_lim[0], min(sl_lim[1], ao_longo * _A / MOSQ_REF["comp_m"])) if esq else 0.42
    d = descritor(m)
    kw = dict(up=tuple(up), sl=sl, pel=tuple(d["quadril_desloc"] * 0.5), yaw=d["quadril_giro"],
              lean=(d["incl_frente"] * 0.4, d["incl_frente"] * 0.35, d["incl_frente"] * 0.25),
              spine_yaw=(d["tronco_giro"] * 0.3, d["tronco_giro"] * 0.35, d["tronco_giro"] * 0.35), look=-d["cabeca_baixa"], left=esq)
    if ombro_posado:
        # Golpes (2026-11-30): a pegada sai do ombro JA GIRADO (a lanca e segurada com o tronco de lado; medida a partir do
        # ombro em repouso a mao esquerda ficava ate 18 cm longe da arma) e a distancia entre as maos e a da referencia (m).
        sl = max(0.25, min(0.70, ao_longo * _A)) if esq else 0.42; kw["sl"] = sl
        base = b_pose(tuple(grip), tuple(fwd), **kw)
        cot_r = (V("cotovelo_r") - V("ombro_r")) * _A; cot_l = (V("cotovelo_l") - V("ombro_l")) * _A
        def pose():
            base()                                   # corpo, pes, polos (a arma vai ser reposta abaixo)
            g = W("upperarm_r").translation + off
            rifle(g, fwd, up)
            # cotovelos onde a referencia os poe (antes: polo fixo -> na preparacao o cotovelo ia para tras e o pulso
            # direito dobrava ate 164 graus)
            for s_, oc, alvo in (("r", cot_r, g), ("l", cot_l, rp(sl, 0.006) if esq else None)):
                if alvo is None: continue
                o = W(f"upperarm_{s_}").translation; c = o + oc; dd = c - (o + alvo) * 0.5
                if dd.length > 0.01: pole(s_, c + dd.normalized() * 0.35)
            hands_on_rifle(sl, right=True, left=esq)
            if not esq:
                hand("l", (0, -1, 0.2), (0.3, -0.2, -1), Vector((0.30, -0.10, 1.00)))
            rod(); cock(0)
        pose.lift = base.lift; pose.fp_shift = base.fp_shift
    else:
        pose = b_pose(tuple(grip), tuple(fwd), **kw)
    return pose, ({"l": sl, "r": 1} if esq else {"r": 1})

def build_mosquete_ref(fp):
    if not os.path.isdir(CR.PASTA_REF): return
    ref = _ref(MOSQ_REF["psa"]); P = MOSQ_REF["p"]
    for nome, sq, passo in (("Correr", "sprint", 5), ("Guardar", "equipdown", 3), ("Sacar", "equipup", 3)):
        if P + sq not in ref.seqs: continue
        n = ref.quadros(P + sq); rate = ref.seqs[P + sq]["rate"]; keys = []
        for t in list(range(0, n - 1, passo)) + [n - 1]:
            f = 1 + int(round(t / rate * 30))
            if keys and f <= keys[-1][0]: f = keys[-1][0] + 1
            pose, at = _mosq_pose_ref(ref.pose(P + sq, t))
            keys.append((f, pose, "ease", at))
        if nome == "Correr": keys[-1] = (keys[-1][0], keys[0][1], "ease", keys[0][3])
        if nome == "Guardar": keys[0] = (keys[0][0], GA, "ease", att(0.42))      # sai da nossa guarda
        if nome == "Sacar": keys[-1] = (keys[-1][0], GA, "ease", att(0.42))     # termina na nossa guarda
        if SO_NOMES and nome not in SO_NOMES: continue
        build_m("AS_Mosquete_" + nome, keys, fp, "outro")

# ---------- Baioneta pela lanca da referencia (item 4, 2026-11-30): golpes, reacoes, bloqueado, guarda quebrada ----------
# Cada quadro da sequencia da referencia vira uma pose do mosquete (_mosq_pose_ref: punho, direcao e "cima" da haste, mao
# esquerda ao longo dela, giro e inclinacao do corpo), no tempo do jogo (marcas). Comeca e termina na nossa guarda: o
# comeco da preparacao e o fim da volta da referencia (que saem do idle dela) sao pulados e a guarda entra com suavidade.
# Mapeamento medido (frente = -Y): stab02 = estocada da cintura (mao termina 10 cm acima do quadril, 68 cm a frente);
# stab01 = estocada alta (prepara alto e empurra de cima); stab021 = estocada longa (recua 64 cm, vai 67 cm);
# smash = coronhada (golpe com o cabo para a frente); sattack = golpe correndo (de cima para baixo).
NOVOS_AT = {}
MOSQ_GOLPES_REF = {   # nosso nome -> (sequencias da referencia, marcas do jogo, virar a haste)
    "Estocada": (("stab02downtoup", "stab02release", "stab02recover"), (1, 13, 20, 35), True),
    "Estocada_Alta": (("stab01downtoup", "stab01release", "stab01recover"), (1, 13, 20, 35), True),
    "EstocadaLonga": (("stab021downtoup", "stab021release", "stab021recover"), (1, 17, 27, 45), True),
    "Coronhada": (("smashdowntoup", "smashrelease", "smashrecover"), (1, 15, 24, 41), False),
    "Correndo": (("sattackdowntoup", "sattackrelease", "sattackrecover"), (1, 10, 18, 36), True),
}
MOSQ_REACOES_REF = {   # nosso nome -> (sequencia da referencia, quadros a 30 fps)
    "Atordoado_Frente": "dazedF01", "Atordoado_Tras": "dazedB01", "Atordoado_Esq": "dazedL01", "Atordoado_Dir": "dazedR01",
    "Reacao_Frente": "hitFR", "Reacao_Tras": "hitBR", "Reacao_Esq": "hitFL", "Reacao_Dir": "hitBL",
    "Bloqueado": "parried", "Defesa_Quebrada": "parrydazed",
}

def _mosq_seq_ref(ref, P, partes, marcas, virar=True, pula_ini=0.35, pula_fim=0.30):
    """Chaves (quadro, pose, modo, maos) da sequencia da referencia no tempo das marcas, da guarda a guarda."""
    keys = [(1, GA, "ease", att(0.42))]; ult = marcas[-1]
    for i, sq in enumerate(partes):
        s_ = P + sq + "_new" if P + sq + "_new" in ref.seqs else P + sq
        n = ref.quadros(s_); a, b = marcas[i], marcas[i + 1]
        for t in range(1, n):
            u = t / float(n - 1)
            if i == 0 and u < pula_ini: continue
            if i == len(partes) - 1 and u > 1.0 - pula_fim: continue
            f = a + int(round((b - a) * u))
            if f <= keys[-1][0] or f >= ult: continue
            pose, at = _mosq_pose_ref(ref.pose(s_, t), virar, ombro_posado=True)
            keys.append((f, pose, "lin" if len(keys) > 1 else "ease", at))
    keys.append((ult, GA, "ease", att(0.42)))
    return keys

_GRIP_ULT = {}
def _grip_livre(s, target, blade, hint, lim):
    """Mao no ponto da arma, girada em volta do cano no angulo que menos dobra/torce o pulso (sem pular entre quadros)."""
    b = Vector(blade).normalized(); ult = _GRIP_ULT.get(s, 0); best = None
    for ang in range(-lim, lim + 1, 15):
        h = Quaternion(b, radians(ang)) @ Vector(hint)
        grip(s, target, b, h); tw, bend = _tw(f"lowerarm_{s}", f"hand_{s}")
        sc_ = 0.35 * abs(tw) + 2.0 * max(0.0, bend - 70.0) + 0.1 * abs(ang) + 0.8 * abs(ang - ult)
        if best is None or sc_ < best[0]: best = (sc_, ang, h)
    grip(s, target, b, best[2]); _GRIP_ULT[s] = best[1]

def hands_on_rifle_livre(s_left=0.33, right=True, left=True):
    """Como hands_on_rifle, mas a mao pode girar em volta do cano (antes era um angulo fixo: pulso ate 168 graus)."""
    f, u, r = rfwd(), rup(), rright()
    if right: _grip_livre("r", rp(-0.02, 0.0), (f + 0.25 * u).normalized(), (-0.8 * u - 0.6 * r), 60)
    if left: _grip_livre("l", rp(s_left, 0.006), f, (0.75 * r + 0.65 * u), 120)

def build_mosquete_golpes_ref(fp):
    g_ = globals(); fixo = g_["hands_on_rifle"]
    g_["hands_on_rifle"] = hands_on_rifle_livre   # o timeline chama hands_on_rifle a cada quadro
    try:
        return _build_mosquete_golpes_ref(fp)
    finally:
        g_["hands_on_rifle"] = fixo

def _build_mosquete_golpes_ref(fp):
    """Gera os golpes e reacoes da baioneta pela lanca. Devolve, por golpe, (pose, mao esq) no fim da preparacao e no fim
    do golpe (para as pontes de combo)."""
    if not os.path.isdir(CR.PASTA_REF): return {}
    ref = _ref(MOSQ_REF["psa"]); P = MOSQ_REF["p"]; pontas = {}
    for nome, (partes, marcas, virar) in MOSQ_GOLPES_REF.items():
        if not all(P + q in ref.seqs or P + q + "_new" in ref.seqs for q in partes): continue
        if SO_NOMES and nome not in SO_NOMES: continue
        keys = _mosq_seq_ref(ref, P, partes, marcas, virar)
        _GRIP_ULT.clear(); build_m("AS_Mosquete_" + nome, keys, fp, "ataque")
        def em(fr):
            k = min(keys, key=lambda k_: abs(k_[0] - fr)); return (k[1], k[3].get("l", 0.40) if "l" in k[3] else 0.40)
        if nome != "Correndo": pontas[nome.replace("_", "")] = (em(marcas[1]), em(marcas[2]))   # correndo nao entra no combo
    for nome, sq in MOSQ_REACOES_REF.items():
        if P + sq not in ref.seqs or (SO_NOMES and nome not in SO_NOMES): continue
        n = ref.quadros(P + sq); L = max(12, 1 + int(round((n - 1) / ref.seqs[P + sq]["rate"] * 30)))
        _GRIP_ULT.clear()
        build_m("AS_Mosquete_" + nome, _mosq_seq_ref(ref, P, (sq,), (1, L), True, pula_ini=0.12, pula_fim=0.20), fp,
                "reacao" if not nome.startswith(("Bloq", "Defesa")) else "defesa")
    print("BAIONETA REF", sorted(pontas), "fp" if fp else "", flush=True)
    return pontas

# ---------- Pistola: correr, guardar e sacar pela adaga da referencia (arma de uma mao na direita) ----------
# Da adaga sai: onde o punho fica (angulos do braco com o NOSSO braco), a direcao dos dedos (o indicador aponta o cano)
# e o lado da lamina (o "cima" do punho); o corpo pelo descritor. A pistola fica presa a mao pelo codigo dela
# (eaw_pistola, carregado num espaco de nomes separado; o gancho POST_FRAME so vale enquanto monta a pistola).
def build_pistola_ref(fp):
    if not os.path.isdir(CR.PASTA_REF) or "eaw_pistola" not in bpy.data.texts: return
    ns = dict(globals()); exec(bpy.data.texts["eaw_pistola"].as_string(), ns)
    ref = _ref(FACA_REF["psa"]); P = FACA_REF["p"]
    def pose_ref(m, coldre=False):
        _setup(); V = lambda n: _v(m[n][0])
        fist = _rest("upperarm_r").translation + (V("pulso_r") - V("ombro_r")) * _A
        # a mao direita na orientacao da mao da referencia (como o sintetizador); a pistola segue a mao pela pegada fixa dela
        Fr = _frame_mao(V("pulso_r"), V("medio_r"), V("indicador_r"), V("minimo_r")); Rr = Fr @ _mao_rest("r").transposed()
        lam_r = (Rr @ REST["r"][0]).normalized(); ded_r = (Rr @ REST["r"][1]).normalized()
        # mao livre: a da adaga (balanca ao correr, acompanha o guardar/sacar)
        pl = _rest("upperarm_l").translation + (V("pulso_l") - V("ombro_l")) * _A
        Fl = _frame_mao(V("pulso_l"), V("medio_l"), V("indicador_l"), V("minimo_l")); Rl = Fl @ _mao_rest("l").transposed()
        lam_l = (Rl @ REST["l"][0]).normalized(); ded_l = (Rl @ REST["l"][1]).normalized()
        D = descritor(m); tg = D["tronco_giro"]; lf = D["incl_frente"]
        polos = {}
        for s in ("r", "l"):   # cotovelo no plano do braco da referencia (a mao nao dobra contra o antebraco)
            om = _rest(f"upperarm_{s}").translation; co = om + (V(f"cotovelo_{s}") - V(f"ombro_{s}")) * _A
            pu = om + (V(f"pulso_{s}") - V(f"ombro_{s}")) * _A; dd = co - (om + pu) * 0.5
            polos[s] = tuple(co + (dd.normalized() * 0.35 if dd.length > 1e-3 else Vector((0, 0.3, 0))))
        def fn():
            body(pelvis_yaw=D["quadril_giro"], pelvis_move=tuple(D["quadril_desloc"] * 0.5), spine_yaw=(tg * 0.3, tg * 0.35, tg * 0.35),
                 spine_lean=(lf * 0.4, lf * 0.35, lf * 0.25), neck_yaw=-tg * 0.5, head_pitch=-D["cabeca_baixa"])
            pole("r", polos["r"]); pole("l", polos["l"])
            hand("r", lam_r, ded_r, fist); setW("pistola", ns["pw"]())   # pistola presa a mao
            hand("l", lam_l, ded_l, pl); ns["rod_stow"]()
        return fn
    globals()["POST_FRAME"] = ns["POST_FRAME"]
    try:
        for nome, sq, passo in (("Correr", "sprint", 5), ("Guardar", "equipdown", 4), ("Sacar", "equipup", 4)):
            if P + sq not in ref.seqs or (SO_NOMES and nome not in SO_NOMES): continue
            n = ref.quadros(P + sq); rate = ref.seqs[P + sq]["rate"]; keys = []
            ts = list(range(0, n - 1, passo)) + [n - 1]
            for t in ts:
                f = 1 + int(round(t / rate * 30))
                if keys and f <= keys[-1][0]: f = keys[-1][0] + 1
                coldre = (nome == "Guardar" and t == ts[-1]) or (nome == "Sacar" and t == ts[0])
                keys.append((f, pose_ref(ref.pose(P + sq, t), coldre), "ease"))
            if nome == "Correr": keys[-1] = (keys[-1][0], keys[0][1], "ease")
            if nome == "Guardar": keys[0] = (keys[0][0], ns["k_pguard"](), "ease")   # sai da guarda da pistola
            if nome == "Sacar": keys[-1] = (keys[-1][0], ns["k_pguard"](), "ease")   # termina na guarda da pistola
            full = "AS_Pistola_" + nome + ("_FP" if fp else ""); t0 = time.time()
            src = timeline(full, keys, fp=fp); f0, f1 = keys[0][0], keys[-1][0]
            mh = measure_hands(src, f0, f1)["piores"]
            bake(src, full); rig_mode("ik")
            REL[full] = {"piores": {"ik_erro_cm": worst[0], "q_ik": worst[1], "pulso_torcao": mh["pulso_torcao"], "pulso_dobra": mh["pulso_dobra"]},
                         "quadros": f1, "tipo": "outro", "familia": "Pistola", "s": round(time.time() - t0, 1)}
            NOVAS.append(full)
    finally:
        globals().pop("POST_FRAME", None)

# ======================================================================================
# Etapas
# ======================================================================================
def gerar(fams):
    rig_mode("ik"); t0 = time.time()
    for fname in fams:
        for fp in (((True,) if "fp1" in ARGS else (False,)) if SO_NOMES else (False, True)):
            if SO_NOMES and fname in FAMS_REF and (not fp or FAMS_REF[fname].get("psa_fp")):   # iteracao rapida: so o sintetizador
                build_familia_sintese(FAMS_1M[fname], FAMS_REF[fname], fp); continue
            if fname == "pistola":
                build_pistola_ref(fp)
            elif fname == "mosquete":
                if SO_NOMES: build_mosquete_ref(fp); build_mosquete_golpes_ref(fp); continue   # iteracao rapida: so as da referencia
                build_mosquete(fp)
            else:
                fam = FAMS_1M[fname]
                basicos_1m(fam, fp); defesas_1m(fam, fp); pontes_1m(fam, fp)
                # 1a pessoa pelo sintetizador so com referencia de 1a pessoa (faca): a de 1 mao (sabre, machado) e so de
                # 3a pessoa, e a guarda dela fica baixa, fora da tela (60 de 60 quadros); essas ficam com a 1a pessoa anterior.
                if fname in FAMS_REF and os.path.isdir(CR.PASTA_REF) and (not fp or FAMS_REF[fname].get("psa_fp")):
                    feitos = build_familia_sintese(fam, FAMS_REF[fname], fp)   # poses-chave da referencia + movimento nosso
                    print(f"  {fname} fp={fp}: {len(feitos)} animacoes pelo sintetizador", flush=True)
            print(f"FAMILIA {fname} fp={fp}: {len(NOVAS)} acoes ate agora, {time.time() - t0:.0f} s", flush=True)
    rig_mode("fk")
    NOVAS[:] = list(dict.fromkeys(NOVAS))   # as refeitas pela referencia aparecem duas vezes
    txt = bpy.data.texts.get("eaw_combate_lista") or bpy.data.texts.new("eaw_combate_lista")
    txt.from_string(json.dumps(NOVAS))
    with open(os.path.join(DADOS, "relatorio_teste.json" if SO_NOMES else "relatorio.json"), "w", encoding="utf-8") as f:
        json.dump(REL, f, ensure_ascii=False, indent=1)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(DADOS, "Combate_teste.blend" if SO_NOMES else "Combate.blend"), copy=True)
    resumo()

def resumo():
    bad = []
    for n, m in REL.items():
        pi = m.get("piores", {})
        ik = pi.get("ik_erro_cm", 0); pe = pi.get("pe_erro_cm", 0); dob = pi.get("pulso_dobra", 0); tor = pi.get("pulso_torcao", 0)
        fpo = m.get("fp", {}); off = fpo.get("quadros_sem_mao_nem_lamina", fpo.get("quadros_sem_arma_na_tela", []))
        if ik > 2.5 or pe > 2.5 or dob > 100 or tor > 75 or len(off) > 3:
            bad.append((n, ik, pe, dob, pi.get("q_dobra"), tor, pi.get("q_torcao"), len(off)))
    print(f"RESUMO: {len(REL)} acoes; com alerta: {len(bad)}")
    for b in bad: print("  ALERTA", b)

def exportar():
    lista = json.loads(bpy.data.texts["eaw_combate_lista"].as_string())
    keep = set(lista)
    for a in list(bpy.data.actions):
        if a.name not in keep: bpy.data.actions.remove(a)
    rig_mode("fk")
    sys.path.insert(0, AQUI)
    import ossos_novos   # ossos novos (2026-11-30): o FBX das animacoes precisa da mesma hierarquia do esqueleto
    ossos_novos.adicionar_ossos(arm)
    for o in bpy.data.objects: o.select_set(False)
    arm.select_set(True); bpy.context.view_layer.objects.active = arm
    arm.animation_data.action = bpy.data.actions[lista[0]]
    nome = arm.name; arm.name = "Armature"
    try:
        out = os.path.join(AQUI, "..", "Export", "AS_Combate.fbx")
        bpy.ops.export_scene.fbx(filepath=os.path.abspath(out), use_selection=True, object_types={'ARMATURE'},
                                 apply_scale_options='FBX_SCALE_ALL', global_scale=1.0, apply_unit_scale=True,
                                 use_armature_deform_only=True, add_leaf_bones=False, bake_anim=True,
                                 bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False, bake_anim_step=1.0,
                                 bake_anim_simplify_factor=0.0, bake_anim_force_startend_keying=True)
        print("EXPORTADO", os.path.abspath(out), len(lista), "acoes")
    finally:
        arm.name = nome

# ---------- Agonia (2026-11-30, ideia do usuario): membro arrancado -> cai e agoniza 10 s no chao ----------
# A referencia tem as quedas com o membro cortado (3p_death_L/Rarmdecap, L/Rlegdecap) e o agonizar no chao (dyingidle01):
# pose do corpo inteiro pela referencia (aplicar_ref: quadril e coluna giram por inteiro, o corpo deita), no tempo dela.
AGONIA = {   # nosso nome -> (sequencia da referencia, conjunto)
    "AS_Agonia_PernaE": ("3p_death_Llegdecap", r"ANIM_3p_common_PKG\AnimSet\ANIM_1p_deaths.psa"),
    "AS_Agonia_PernaD": ("3p_death_Rlegdecap", r"ANIM_3p_common_PKG\AnimSet\ANIM_1p_deaths.psa"),
    "AS_Agonia_BracoE": ("3p_death_Larmdecap", r"ANIM_3p_common_PKG\AnimSet\ANIM_1p_deaths.psa"),
    "AS_Agonia_BracoD": ("3p_death_Rarmdecap", r"ANIM_3p_common_PKG\AnimSet\ANIM_1p_deaths.psa"),
    "AS_Agonia_Chao": ("3p_death_dyingidle01", r"ANIM_3p_common_PKG\AnimSet\ANIM_execution.psa"),
}

def agonia():
    rig_mode("ik"); fam = FAMS_1M["sabre"]; feitas = []
    for nome, (sq, psa) in AGONIA.items():
        ref = _ref(psa)
        if sq not in ref.seqs: print("AGONIA falta", sq); continue
        n = ref.quadros(sq); rate = ref.seqs[sq]["rate"]
        ultimo = 1 + int(round((n - 1) / rate * 30))
        laco = nome.endswith("Chao")
        build_ref(nome, ref, [sq], [1, ultimo], fam, False, "agonia", ultimo_igual_primeiro=laco, por_parte=max(4, (ultimo - 1) // 2))
        feitas.append(nome); print("AGONIA", nome, sq, "quadros", ultimo, flush=True)
    rig_mode("fk")
    keep = set(feitas)
    for a in list(bpy.data.actions):
        if a.name not in keep: bpy.data.actions.remove(a)
    for o in bpy.data.objects: o.select_set(False)
    arm.select_set(True); bpy.context.view_layer.objects.active = arm
    arm.animation_data.action = bpy.data.actions[feitas[0]]
    sys.path.insert(0, AQUI)
    import ossos_novos
    ossos_novos.adicionar_ossos(arm)
    nome0 = arm.name; arm.name = "Armature"
    try:
        out = os.path.abspath(os.path.join(AQUI, "..", "Export", "AS_Agonia.fbx"))
        bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={'ARMATURE'},
                                 apply_scale_options='FBX_SCALE_ALL', global_scale=1.0, apply_unit_scale=True,
                                 use_armature_deform_only=True, add_leaf_bones=False, bake_anim=True,
                                 bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False, bake_anim_step=1.0,
                                 bake_anim_simplify_factor=0.0, bake_anim_force_startend_keying=True)
        print("EXPORTADO", out, len(feitas))
    finally:
        arm.name = nome0
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(DADOS, "Agonia.blend"), copy=True)

def folha(filtro=""):
    """Poses-chave de cada animacao (3a pessoa, de lado e de frente), em uma imagem por animacao."""
    import numpy as np
    sc = bpy.context.scene; rig_mode("fk")
    pasta = os.path.join(DADOS, "folhas"); os.makedirs(pasta, exist_ok=True)
    sc.render.engine = 'BLENDER_WORKBENCH'; sc.render.resolution_x = 320; sc.render.resolution_y = 400
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'OBJECT'
    vis = {"Alpha_Surface", "Alpha_Joints", "SKM_Sabre_Mao", "SKM_Faca", "SKM_Machado", "SKM_Mosquete"}
    cam = bpy.data.objects.get("CAM_TESTE") or bpy.data.objects["Camera"]; sc.camera = cam
    rel = json.load(open(os.path.join(DADOS, "relatorio.json"), encoding="utf-8")) if os.path.exists(os.path.join(DADOS, "relatorio.json")) else {}
    lista = json.loads(bpy.data.texts["eaw_combate_lista"].as_string())
    filtros = [f for f in filtro.split(",") if f]
    for n in lista:
        if filtros and not any(f in n for f in filtros): continue
        if ("Combo_" in n or "ParaDefesa" in n) and not any("Combo" in f or "ParaDefesa" in f for f in filtros): continue
        if n.endswith("_FP"): continue
        a = bpy.data.actions[n]; arm.animation_data.action = a
        f0, f1 = [int(round(x)) for x in a.frame_range]
        fam = n.split("_")[1]
        arma_vis = {"Sabre": "SKM_Sabre_Mao", "Faca": "SKM_Faca", "Machado": "SKM_Machado", "Mosquete": "SKM_Mosquete"}.get(fam)
        for o in bpy.data.objects:
            if o.type == 'MESH': o.hide_render = not (o.name in ("Alpha_Surface", "Alpha_Joints") or o.name == arma_vis)
        qs = sorted({f0, f1, *[min(f1, max(f0, q)) for q in (f0 + (f1 - f0) // 4, f0 + (f1 - f0) // 2, f0 + 3 * (f1 - f0) // 4)]})
        tiles = []
        for vista in ((Vector((2.6, -1.6, 1.25)), 0), (Vector((0.0, -3.0, 1.25)), 1)):
            row = []
            for q in qs:
                sc.frame_set(q)
                cam.location = vista[0]; d = Vector((0, -0.2, 1.1)) - cam.location
                cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
                p = os.path.join(pasta, "_tmp.png"); sc.render.filepath = p; bpy.ops.render.render(write_still=True)
                img = bpy.data.images.load(p); arr = np.array(img.pixels[:]).reshape(img.size[1], img.size[0], 4); bpy.data.images.remove(img)
                row.append(arr)
            tiles.append(np.concatenate(row, axis=1))
        sheet = np.concatenate(tiles[::-1], axis=0)
        im = bpy.data.images.new(n, sheet.shape[1], sheet.shape[0]); im.pixels = sheet.ravel()
        im.filepath_raw = os.path.join(pasta, n + ".png"); im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im)
        print("FOLHA", n, qs, flush=True)

if __name__ == "__main__":
    etapa = ARGS[0] if ARGS else "gerar"
    if etapa == "gerar":
        fams = [a for a in ARGS[1:] if a in ("sabre", "faca", "machado", "mosquete", "desarmado", "pistola")] or ["sabre", "faca", "machado", "mosquete", "desarmado", "pistola"]
        so = [a[3:] for a in ARGS[1:] if a.startswith("so=")]
        SO_NOMES[:] = so[0].split(",") if so else []
        gerar(fams)
    elif etapa == "exportar":
        exportar()
    elif etapa == "agonia":
        agonia()
    elif etapa == "comparar":
        fam_c = ARGS[1] if len(ARGS) > 1 and ARGS[1] in FAMS_REF else "faca"; resto = [a for a in ARGS[1:] if a != fam_c]
        comparar(FAMS_REF[fam_c], resto[0].split(",") if resto else None, FAMS_1M[fam_c]["nome"])
    elif etapa == "folha":
        folha(ARGS[1] if len(ARGS) > 1 else "")
