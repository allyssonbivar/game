"""Animacoes de combate a partir das MEDIDAS da referencia (pedido do usuario, 2026-11-29).

Roda dentro do combate_completo.py (mesmo espaco de nomes: body, hand, key, bake, measure, setW, W...).
Para cada animacao: le a pose da referencia em ~10 momentos (curvas_referencia.py), passa para o nosso esqueleto
(posicoes escaladas e deslocadas a partir da pose de repouso; rotacoes como diferenca da pose de repouso; maos pelo
desenho da mao: dedos e palma) e grava como poses-chave NOSSAS, com as nossas marcas de tempo. O Blender interpola
entre elas. Nada da referencia vai para o jogo alem dessas medidas.
"""
import sys as _sys
_sys.path.insert(0, AQUI)
import curvas_referencia as CR

# ---------- pose de repouso do nosso esqueleto (mundo) ----------
def _rest(n): return (mw @ arm.data.bones[n].matrix_local).copy()
def _q(t): return Quaternion((t[3], t[0], t[1], t[2]))     # (x, y, z, w) -> mathutils
def _v(t): return Vector(t)

_REF_BIND = None
_K = None          # metros por unidade da referencia (pelve a pelve)
_A = None          # idem para o braco (ombro -> cotovelo -> pulso)
def _setup():
    global _REF_BIND, _K, _A
    if _REF_BIND is not None: return
    rp = CR.Referencia(r"ANIM_Dagger\AnimSet\3p_Dagger.psa")
    _REF_BIND = rp.repouso()
    _K = _rest("pelvis").translation.z / _REF_BIND["pelve"][0][2]
    b = _REF_BIND
    braco_ref = (_v(b["cotovelo_l"][0]) - _v(b["ombro_l"][0])).length + (_v(b["pulso_l"][0]) - _v(b["cotovelo_l"][0])).length
    braco_nosso = (_rest("lowerarm_l").translation - _rest("upperarm_l").translation).length + \
                  (_rest("hand_l").translation - _rest("lowerarm_l").translation).length
    _A = braco_nosso / braco_ref

def _frame_mao(pulso, medio, indic, minimo):
    """Desenho da mao: x = para os dedos, y = do dedo minimo para o indicador, z = normal da palma."""
    x = (medio - pulso).normalized()
    y = indic - minimo; y = (y - x * y.dot(x)).normalized()
    return Matrix((x, y, x.cross(y))).transposed()

_MAO_REST = {}
def _mao_rest(s):
    if s not in _MAO_REST:
        _MAO_REST[s] = _frame_mao(_rest(f"hand_{s}").translation, _rest(f"middle_01_{s}").translation,
                                  _rest(f"index_01_{s}").translation, _rest(f"pinky_01_{s}").translation)
    return _MAO_REST[s]

_ROT = (("pelvis", "pelve"), ("spine_01", "coluna1"), ("spine_02", "coluna2"), ("spine_03", "coluna3"),
        ("neck_01", "pescoco"), ("head", "cabeca"), ("clavicle_l", "clavicula_l"), ("clavicle_r", "clavicula_r"))

def _gira(nosso, delta, pos=None):
    R0 = _rest(nosso)
    p = W(nosso).translation if pos is None else pos
    setW(nosso, Matrix.Translation(p) @ (delta.to_matrix() @ R0.to_3x3().normalized()).to_4x4())

def _delta(m, fn):
    return _q(m[fn][1]) @ _q(_REF_BIND[fn][1]).inverted()

def _desloc(m, fn):
    """Deslocamento em relacao a pose de repouso, sem o movimento da raiz no chao (no jogo quem anda e o codigo)."""
    raiz = _v(m["raiz"][0]); raiz.z = 0.0
    return (_v(m[fn][0]) - raiz - _v(_REF_BIND[fn][0])) * _K

def aplicar_ref(m, fp=False):
    """Monta no nosso esqueleto (controles IK) a pose medida m (de CR.Referencia.pose)."""
    _setup()
    reset()
    # quadril e tronco
    _gira("pelvis", _delta(m, "pelve"), _rest("pelvis").translation + _desloc(m, "pelve"))
    for nosso, fn in _ROT[1:]:
        _gira(nosso, _delta(m, fn))
    # pes e joelhos
    for s in ("l", "r"):
        alvo = _rest(f"ctrl_foot_{s}").translation + _desloc(m, f"tornozelo_{s}")
        _gira(f"ctrl_foot_{s}", _delta(m, f"tornozelo_{s}"), alvo)
        quadril = W(f"thigh_{s}").translation
        joelho = quadril + (_v(m[f"joelho_{s}"][0]) - _v(m[f"quadril_{s}"][0])) * _K
        meio = (quadril + alvo) * 0.5; d = joelho - meio
        if d.length > 0.01 and f"pole_leg_{s}" in pb:
            M = W(f"pole_leg_{s}"); M.translation = joelho + d.normalized() * 0.4; setW(f"pole_leg_{s}", M)
    # maos e cotovelos (a partir do NOSSO ombro, com a proporcao do braco)
    for s in ("l", "r"):
        ombro = W(f"upperarm_{s}").translation
        alvo = ombro + (_v(m[f"pulso_{s}"][0]) - _v(m[f"ombro_{s}"][0])) * _A
        cot = ombro + (_v(m[f"cotovelo_{s}"][0]) - _v(m[f"ombro_{s}"][0])) * _A
        if fp:
            alvo = Vector(on_screen_pos(alvo)) if s == "r" else Vector(LOW_L[2])
        Fr = _frame_mao(_v(m[f"pulso_{s}"][0]), _v(m[f"medio_{s}"][0]), _v(m[f"indicador_{s}"][0]), _v(m[f"minimo_{s}"][0]))
        R = Fr @ _mao_rest(s).transposed()
        Rc = _rest(f"ctrl_hand_{s}")
        setW(f"ctrl_hand_{s}", Matrix.Translation(alvo) @ (R @ Rc.to_3x3().normalized()).to_4x4())
        meio = (ombro + alvo) * 0.5; d = cot - meio
        if d.length > 0.01:
            M = W(f"pole_arm_{s}"); M.translation = cot + d.normalized() * 0.35; setW(f"pole_arm_{s}", M)
        e = W(f"hand_{s}").translation - W(f"ctrl_hand_{s}").translation
        if e.length > 0.01:   # braco esticado alem do alcance: a mao fica onde o braco chega
            C = W(f"ctrl_hand_{s}"); C.translation = W(f"hand_{s}").translation; setW(f"ctrl_hand_{s}", C)

_KEYS_REF = KEYS + ("clavicle_l", "clavicle_r", "pole_leg_l", "pole_leg_r")
_prev_ref = {}
def key_ref(f):
    for n in _KEYS_REF:
        if n not in pb: continue
        q = pb[n].rotation_quaternion
        if n in _prev_ref and _prev_ref[n].dot(q) < 0: pb[n].rotation_quaternion = -q
        _prev_ref[n] = pb[n].rotation_quaternion.copy()
        pb[n].keyframe_insert("location", frame=f); pb[n].keyframe_insert("rotation_quaternion", frame=f)

# ---------- de quais sequencias vem cada animacao ----------
_CACHE_REF = {}
def _ref(psa):
    if psa not in _CACHE_REF: _CACHE_REF[psa] = CR.Referencia(psa)
    return _CACHE_REF[psa]

def amostras(ref, partes, marcas, por_parte=4):
    """Quadros nossos -> pose medida. partes = sequencias em ordem; marcas = quadros nossos de inicio/fim de cada parte."""
    out = []
    for k, sq in enumerate(partes):
        a, b = marcas[k], marcas[k + 1]
        n = ref.quadros(sq.lstrip("~")) if sq != "=" else 1
        passos = sorted({a, b, *[int(round(a + (b - a) * i / por_parte)) for i in range(1, por_parte)]})
        for fr in passos:
            if out and out[-1][0] == fr: continue
            u = (fr - a) / float(b - a)
            if sq == "=":            # segura a pose do fim da parte anterior
                ant = partes[k - 1].lstrip("~"); out.append((fr, ref.pose(ant, ref.quadros(ant) - 1 if not partes[k - 1].startswith("~") else 0))); continue
            if sq.startswith("~"):   # parte tocada ao contrario
                s2 = sq[1:]; out.append((fr, ref.pose(s2, (1.0 - u) * (ref.quadros(s2) - 1)))); continue
            out.append((fr, ref.pose(sq, u * (n - 1))))
    return out

def build_ref(name, ref, partes, marcas, fam, fp=False, tipo="outro", ultimo_igual_primeiro=True, por_parte=4):
    full = name + ("_FP" if fp else "")
    t0 = time.time()
    a = new_action("SRC_" + full); fam_fingers(fam); _prev_ref.clear()
    poses = amostras(ref, partes, marcas, por_parte)
    if ultimo_igual_primeiro:   # emenda exata com a guarda
        poses[-1] = (poses[-1][0], poses[0][1])
    for fr, m in poses:
        aplicar_ref(m, fp); key_ref(fr)
    f0, f1 = poses[0][0], poses[-1][0]
    mm = measure(a, f0, f1)
    if fp: mm["fp"] = measure_fp(a, f0, f1)
    out = bake(a, full); rig_mode("ik")
    mm.update({"quadros": f1, "tipo": tipo, "familia": fam["nome"], "fonte": "referencia", "s": round(time.time() - t0, 1)})
    REL[full] = mm; NOVAS.append(full)
    return mm

# Faca: (nosso nome, [partes], [marcas], tipo)
FACA_REF = {
    "psa": r"ANIM_Dagger\AnimSet\3p_Dagger.psa", "psa_fp": r"ANIM_Dagger\AnimSet\1p_Dagger.psa", "p": "3p_dagger_",
    "guarda": ("idle01", 100),
    "golpes": {
        "Corte_Esq": (["slash01downtoup", "slash01release", "slash01recover"], [1, 15, 24, 41], "corte"),
        "Corte_Dir": (["slash011downtoup", "slash011release", "slash011recover"], [1, 15, 24, 41], "corte"),
        "DeCima": (["slash02downtoup", "slash02release", "slash02recover"], [1, 17, 27, 45], "decima"),
        "DeCima_Esq": (["slash021downtoup", "slash021release", "slash021recover"], [1, 17, 27, 45], "decima"),
        "Estocada": (["stabdowntoup", "stabrelease", "stabrecover"], [1, 13, 20, 35], "estocada"),
    },
    "defesas": {
        "Parry": (["parryup", "=", "parryrecover"], [1, 5, 10, 20], "defesa"),
        "Finta": (["slash01downtoup", "~slash01downtoup"], [1, 11, 19], "defesa"),
        "Bloqueado": (["parried"], [1, 17], "defesa"),
        "Defesa_Alta": (["parryhitH"], [1, 10], "defesa"), "Defesa_Esq": (["parryhitL"], [1, 10], "defesa"),
        "Defesa_Dir": (["parryhitR"], [1, 10], "defesa"), "Defesa_Estocada": (["parryhitS"], [1, 9], "defesa"),
        "Defesa_Quebrada": (["parrydazed"], [1, 29], "defesa"),
        "Atordoado_Frente": (["dazedF01"], [1, 29], "reacao"), "Atordoado_Tras": (["dazedB01"], [1, 27], "reacao"),
        # pelos lados para onde a cabeca vai: dazedL01 e empurrado para a esquerda (o golpe veio da direita)
        "Atordoado_Esq": (["dazedR01"], [1, 29], "reacao"), "Atordoado_Dir": (["dazedL01"], [1, 29], "reacao"),
        "Reacao_Frente": (["hitBR"], [1, 16], "reacao"), "Reacao_Tras": (["hitBL"], [1, 16], "reacao"),
        "Reacao_Esq": (["hitFL"], [1, 16], "reacao"), "Reacao_Dir": (["hitFR"], [1, 16], "reacao"),
        "Esquiva_Frente": (["DodgeFup_new", "DodgeFdown", "DodgeFland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Tras": (["DodgeBup_new", "DodgeBdown", "DodgeBland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Esq": (["DodgeLup_new", "DodgeLdown", "DodgeLland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Dir": (["DodgeRup_new", "DodgeRdown", "DodgeRland_new"], [1, 9, 11, 22], "esquiva"),
    },
    # pontes: nosso id -> id da referencia
    "ids": {"CorteEsq": "slash01", "CorteDir": "slash011", "DeCima": "slash02", "DeCimaEsq": "slash021", "Estocada": "stab"},
    # 1a pessoa: a mao esquerda aberta da guarda 16 graus mais para o centro (como aparece no jogo da referencia)
    "fp_guarda": {"l": (0.0, 16.0), "r": (0.0, 8.0)},
}

# Sabre (e espadas): conjunto de 1 mao afiada da referencia. Mesma estrutura de golpes/defesas da faca, sem 1a pessoa
# propria: a 1a pessoa sai do mesmo movimento (camera na cabeca), so com os pes presos e sem estabilizar a cabeca.
SABRE_REF = dict(FACA_REF, psa=r"ANIM_3p_Vanguard_PKG\AnimSet\ANIM_3p_1hsharp.psa", p="3p_1hsharp_",
                 # 1a pessoa: enquadramento, braco direito e cabeca da espada longa de 1a pessoa (feita para a camera);
                 # o braco esquerdo vem do conjunto de 1 mao (a espada longa e de duas maos, o sabre e de uma)
                 psa_fp=r"ANIM_1p_longsword\AnimSet\ANIM_1p_longsword.psa", p_fp="3p_longsword_", braco_esq_3p=True,
                 # mao livre (esquerda): a da adaga de 1a pessoa (uma mao, aberta, sobe como contrapeso nos golpes)
                 braco_esq_de=("ANIM_Dagger/AnimSet/1p_Dagger.psa", "3p_dagger_"),
                 # a espada longa (duas maos) segura a mao 68 graus abaixo do olhar; o sabre de uma mao fica com a mao e a
                 # guarda visiveis no canto de baixo, como a espada no jogo da referencia
                 fp_guarda={}, fp_guarda_alvo={"r": (36.0, -30.0, (0.0, -0.03, 1.0))})

# Desarmado (punhos): conjunto de punhos da referencia, em 3a e 1a pessoa. Cada soco vai para o nosso nome pela mao que
# golpeia (medido: a mao mais rapida no golpe), porque o jogo escolhe o braco que acerta pelo nome do golpe.
FIST_REF = {
    "psa": r"ANIM_fist\AnimSet\ANIM_3p_fist.psa", "psa_fp": r"ANIM_fist\AnimSet\ANIM_1p_fist.psa", "p": "3p_fist_",
    "guarda": ("idle01", 135), "golpe_base": "Soco_Esq",
    "golpes": {
        "Soco_Esq": (["stab011downtoup", "stab011release", "stab011recover"], [1, 13, 20, 35], "estocada"),    # mao esquerda
        "Soco_Dir": (["stab01downtoup", "stab01release", "stab01recover"], [1, 13, 20, 35], "estocada"),       # direita
        "Gancho_Dir": (["slash01downtoup", "slash01release", "slash01recover"], [1, 15, 24, 41], "corte"),     # direita
        "Gancho_Esq": (["slash011downtoup", "slash011release", "slash011recover"], [1, 15, 24, 41], "corte"),  # esquerda
        "DeCima": (["slash021downtoup", "slash021release", "slash021recover"], [1, 17, 27, 45], "decima"),     # direita
        "DeCima_Esq": (["slash02downtoup", "slash02release", "slash02recover"], [1, 17, 27, 45], "decima"),   # esquerda
    },
    "defesas": {
        "Parry": (["parryup", "=", "parryrecover"], [1, 5, 10, 20], "defesa"),
        "Bloqueado": (["parried"], [1, 17], "defesa"),
        "Defesa_Alta": (["parryhitH"], [1, 10], "defesa"), "Defesa_Esq": (["parryhitL"], [1, 10], "defesa"),
        "Defesa_Dir": (["parryhitR"], [1, 10], "defesa"), "Defesa_Estocada": (["parryhitS"], [1, 9], "defesa"),
        "Defesa_Quebrada": (["parrydazed"], [1, 29], "defesa"),
        "Atordoado_Frente": (["dazedF"], [1, 29], "reacao"), "Atordoado_Tras": (["dazedB"], [1, 27], "reacao"),
        "Atordoado_Esq": (["dazedR"], [1, 29], "reacao"), "Atordoado_Dir": (["dazedL"], [1, 29], "reacao"),
        "Reacao_Frente": (["hitBR"], [1, 16], "reacao"), "Reacao_Tras": (["hitBL"], [1, 16], "reacao"),
        "Reacao_Esq": (["hitFL"], [1, 16], "reacao"), "Reacao_Dir": (["hitFR"], [1, 16], "reacao"),
        "Esquiva_Frente": (["DodgeFup_new", "DodgeFdown", "DodgeFland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Tras": (["DodgeBup_new", "DodgeBdown", "DodgeBland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Esq": (["DodgeLup_new", "DodgeLdown", "DodgeLland_new"], [1, 9, 11, 22], "esquiva"),
        "Esquiva_Dir": (["DodgeRup_new", "DodgeRdown", "DodgeRland_new"], [1, 9, 11, 22], "esquiva"),
    },
    "ids": {"SocoEsq": "stab011", "SocoDir": "stab01", "GanchoDir": "slash01", "GanchoEsq": "slash011",
            "DeCima": "slash021", "DeCimaEsq": "slash02"},
}

class RefMista:
    """Referencia de 1a pessoa com o braco esquerdo trocado pelo de outro conjunto (mesmo golpe, mesmo momento relativo),
    reancorado na clavicula esquerda. O resto do sintetizador usa como uma referencia comum."""
    BRACO_L = ("clavicula_l", "ombro_l", "cotovelo_l", "pulso_l", "medio_l", "indicador_l", "minimo_l")
    def __init__(self, base, pb, outra, po, ancora="clavicula", golpes=None):
        """golpes = (referencia, prefixo): nos golpes e transicoes o braco esquerdo vem dela, presa a camera."""
        self.b, self.pb, self.o, self.po, self.ancora, self.g = base, pb, outra, po, ancora, golpes; self.seqs = base.seqs
    def quadros(self, s): return self.b.quadros(s)
    def repouso(self): return self.b.repouso()
    def pose(self, seq, t):
        if self.g and ("slash" in seq or "stab" in seq):
            return RefMista(self.b, self.pb, self.g[0], self.g[1], ancora="camera").pose(seq, t)
        m = dict(self.b.pose(seq, t))
        so = self.po + seq[len(self.pb):] if seq.startswith(self.pb) else None
        if so in self.o.seqs:
            n1, n2 = self.b.quadros(seq), self.o.quadros(so); mo = self.o.pose(so, t * (n2 - 1) / max(1, n1 - 1))
        else:
            mo = self.o.pose(self.po + "idle01", 0)
        if self.ancora == "camera":
            # o braco esquerdo vem de outro conjunto de 1a pessoa: mesmo lugar em relacao a camera (olhos + direcao da cabeca)
            f1, r1, u1, o1 = _camera_ref(m); f2, r2, u2, o2 = _camera_ref(mo)
            M1 = Matrix((f1, r1, u1)).transposed(); M2 = Matrix((f2, r2, u2))
            Rq = (M1 @ M2).to_quaternion()
            for k in self.BRACO_L:
                p, q = mo[k]
                pn = o1 + (M1 @ (M2 @ (Vector(p) - o2)))
                qn = Rq @ _q(q)
                m[k] = (tuple(pn), (qn.x, qn.y, qn.z, qn.w))
            return m
        c1, c2 = m["clavicula_l"][0], mo["clavicula_l"][0]
        for k in self.BRACO_L:
            p, q = mo[k]; m[k] = (tuple(p[i] - c2[i] + c1[i] for i in range(3)), q)
        return m

def build_familia_ref(fam, spec, fp):
    """Tudo o que a referencia tem para a familia; o resto continua com as nossas poses."""
    ref = _ref(spec["psa_fp"] if fp and spec.get("psa_fp") else spec["psa"])
    P = spec["p"]; nm = "AS_" + fam["nome"] + "_"
    feitos = set()
    def tem(*sq): return all(s == "=" or P + s.lstrip("~") in ref.seqs for s in sq)
    g, nq = spec["guarda"]
    if tem(g):
        build_ref(nm + "Guarda", ref, [P + g], [1, nq], fam, fp, "guarda"); feitos.add("Guarda")
    for nome, (partes, marcas, tipo) in {**spec["golpes"], **spec["defesas"]}.items():
        if tem(*partes):
            build_ref(nm + nome, ref, [s if s == "=" else ("~" + P + s[1:] if s.startswith("~") else P + s) for s in partes], marcas, fam, fp, tipo,
                      ultimo_igual_primeiro=tipo != "defesa" or nome in ("Parry",)); feitos.add(nome)
    ids = spec["ids"]
    for a_, ra in ids.items():
        for b_, rb in ids.items():
            if a_ == b_: continue
            sq = f"{ra}to{rb}"
            if tem(sq):
                build_ref(nm + f"Combo_{a_}_{b_}", ref, [P + sq], [1, fam["ponte"]], fam, fp, "ponte", ultimo_igual_primeiro=False, por_parte=3)
                feitos.add(f"Combo_{a_}_{b_}")
        if tem(f"{ra}toparry"):
            build_ref(nm + f"{a_}_ParaDefesa", ref, [P + f"{ra}toparry"], [1, fam["p_def"]], fam, fp, "ponte", ultimo_igual_primeiro=False, por_parte=3)
            feitos.add(f"{a_}_ParaDefesa")
    return feitos

# ---------- comparacao lado a lado (estudo; imagens em dados/comparar, fora do Git) ----------
_LIGA = [("pelve", "coluna1"), ("coluna1", "coluna2"), ("coluna2", "coluna3"), ("coluna3", "pescoco"), ("pescoco", "cabeca")]
for _s in ("l", "r"):
    _LIGA += [("coluna3", f"clavicula_{_s}"), (f"clavicula_{_s}", f"ombro_{_s}"), (f"ombro_{_s}", f"cotovelo_{_s}"),
              (f"cotovelo_{_s}", f"pulso_{_s}"), (f"pulso_{_s}", f"medio_{_s}"), ("pelve", f"quadril_{_s}"),
              (f"quadril_{_s}", f"joelho_{_s}"), (f"joelho_{_s}", f"tornozelo_{_s}"), (f"tornozelo_{_s}", f"dedao_pe_{_s}")]

def _boneco(m, desloc):
    """Esqueleto da referencia em bastoes, na nossa escala e sem o movimento da raiz."""
    _setup()
    raiz = _v(m["raiz"][0]); raiz.z = 0.0
    nomes = sorted({a for l in _LIGA for a in l})
    pts = [((_v(m[n][0]) - raiz) * _K + Vector(desloc)) for n in nomes]
    me = bpy.data.meshes.new("boneco_ref"); me.from_pydata(pts, [(nomes.index(a), nomes.index(b)) for a, b in _LIGA], [])
    ob = bpy.data.objects.new("boneco_ref", me); bpy.context.scene.collection.objects.link(ob)
    sk = ob.modifiers.new("pele", "SKIN")
    for v in me.skin_vertices[0].data: v.radius = (0.025, 0.025)
    ob.color = (1.0, 0.45, 0.2, 1.0)
    return ob

def comparar(spec, nomes=None, familia="Faca"):
    """Para cada animacao da familia: nosso soldado (cinza) e a referencia (laranja) lado a lado em 5 momentos."""
    import numpy as np
    sc = bpy.context.scene; rig_mode("fk")
    pasta = os.path.join(DADOS, "comparar"); os.makedirs(pasta, exist_ok=True)
    sc.render.engine = 'BLENDER_WORKBENCH'; sc.render.resolution_x = 360; sc.render.resolution_y = 360
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'OBJECT'
    cam = bpy.data.objects.get("CAM_TESTE") or bpy.data.objects["Camera"]; sc.camera = cam
    ref = _ref(spec["psa"]); P = spec["p"]
    arma = {"Faca": "SKM_Faca", "Machado": "SKM_Machado", "Sabre": "SKM_Sabre_Mao"}
    tabela = {**spec["golpes"], **spec["defesas"]}
    for nome, (partes, marcas, tipo) in tabela.items():
        if nomes and nome not in nomes: continue
        an = f"AS_{familia}_" + nome
        if an not in bpy.data.actions: continue
        arm.animation_data.action = bpy.data.actions[an]
        for o in bpy.data.objects:
            if o.type == 'MESH': o.hide_render = o.name not in ("Alpha_Surface", "Alpha_Joints", arma.get(familia, ""))
        partes_p = [s if s == "=" else ("~" + P + s[1:] if s.startswith("~") else P + s) for s in partes]
        poses = dict(amostras(ref, partes_p, marcas, por_parte=2))
        qs = sorted(poses)[:: max(1, len(poses) // 5)][:5]
        linhas = []
        for vista in (Vector((2.2, -2.6, 1.3)), Vector((0.6, -3.4, 1.3))):
            fila = []
            for q in qs:
                sc.frame_set(q)
                b = _boneco(poses[q], (1.0, 0.0, 0.0))
                cam.location = vista; d = Vector((0.5, -0.1, 1.0)) - vista
                cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
                p = os.path.join(pasta, "_tmp.png"); sc.render.filepath = p; bpy.ops.render.render(write_still=True)
                bpy.data.objects.remove(b, do_unlink=True)
                img = bpy.data.images.load(p); arr = np.array(img.pixels[:]).reshape(img.size[1], img.size[0], 4); bpy.data.images.remove(img)
                fila.append(arr)
            linhas.append(np.concatenate(fila, axis=1))
        folha_ = np.concatenate(linhas[::-1], axis=0)
        im = bpy.data.images.new(an, folha_.shape[1], folha_.shape[0]); im.pixels = folha_.ravel()
        im.filepath_raw = os.path.join(pasta, an + ".png"); im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im)
        print("COMPARAR", an, qs, flush=True)
