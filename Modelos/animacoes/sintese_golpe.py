"""Sintetizador de golpes do Empires at War (2026-11-29).

A referencia so da as POSES-CHAVE (guarda, preparacao, contato, fim do golpe, extremos das reacoes) e o RITMO
(onde cai o contato dentro do golpe). O movimento entre elas e nosso, com principios de animacao:
- cadeia de forca: o quadril chega antes do tronco, o tronco antes do braco (atraso por canal);
- arcos: a mao anda em arco em volta do ombro (direcao gira, distancia muda aos poucos);
- velocidade: prepara suave, acelera ate o contato (pico de velocidade no quadro do contato) e freia depois;
- antecipacao: pequeno recuo da mao antes de preparar;
- pes plantados (so da passo quando a referencia anda mais de 10 cm); passo de verdade: o pe fica travado, sai do chao
  num arco curto e pousa parado (a referencia arrasta o pe no chao: 60-130 cm de escorregao por golpe);
- caminho da mao: alem do fim da preparacao e do contato, um ponto do meio do caminho da referencia (sem ele a mao
  cortava caminho: 40-60% do percurso e metade da velocidade da referencia no golpe de cima e na estocada);
- cabeca estabilizada (gira menos que o tronco, olhando o alvo);
- pulso sem torcao: a lamina segue a referencia e o giro da mao e escolhido pelo best_hand_c (menor torcao).
Roda dentro do combate_completo.py (depois do combate_referencia.py).
"""
from math import atan2, asin, degrees, sin, cos, pi, sqrt, radians

def _cl(x): return max(-1.0, min(1.0, x))
def _yaw(f): return degrees(atan2(f.x, -f.y))          # 0 = frente (-Y); + = gira para a esquerda (como o body())
def _frente_de(esq):
    e = Vector((esq.x, esq.y, 0)).normalized(); return Vector((e.y, -e.x, 0))

def _frame_antebraco(ub, fb):
    """Eixos do antebraco: x ao longo do antebraco, y para o lado do braco (plano do cotovelo)."""
    x = fb.normalized(); y = ub - x * ub.dot(x)
    if y.length < 1e-4: y = Vector((0, 0, 1)) - x * x.z
    y.normalize(); return Matrix((x, y, x.cross(y))).transposed()

def descritor(m):
    """Pose medida -> numeros nossos (angulos, deslocamentos, alvos relativos ao ombro, lamina da mao)."""
    _setup()
    v = lambda fn: _v(m[fn][0])
    raiz = v("raiz"); raiz.z = 0.0
    fq = _frente_de(v("quadril_l") - v("quadril_r")); fo = _frente_de(v("ombro_l") - v("ombro_r"))
    esq_o = Vector((-fo.y, fo.x, 0))
    up = (v("pescoco") - v("pelve")).normalized()
    hf = _delta(m, "cabeca") @ Vector((0, -1, 0))
    d = {
        "quadril_giro": _yaw(fq), "tronco_giro": _yaw(fo) - _yaw(fq),
        "incl_frente": degrees(asin(_cl(up.dot(fo)))), "incl_lado": degrees(asin(_cl(up.dot(esq_o)))),
        "cabeca_giro": _yaw(Vector((hf.x, hf.y, 0))) - _yaw(fo), "cabeca_baixa": -degrees(asin(_cl(hf.z))),
        "quadril_desloc": (v("pelve") - raiz - _v(_REF_BIND["pelve"][0])) * _K,
    }
    eixos_tronco = Matrix((fo, esq_o, fo.cross(esq_o))).transposed()   # frente, esquerda, cima do tronco
    for s in ("l", "r"):
        # clavicula: direcao clavicula -> ombro no espaco do tronco (o ombro sobe ao erguer o braco)
        # variacao em relacao a pose de repouso da referencia (a clavicula dela ja aponta 30 graus para cima no repouso)
        agora = eixos_tronco.transposed() @ (v(f"ombro_{s}") - v(f"clavicula_{s}")).normalized()
        rep = (_v(_REF_BIND[f"ombro_{s}"][0]) - _v(_REF_BIND[f"clavicula_{s}"][0])).normalized()   # repouso: frente -Y, esquerda +X
        rep_local = Vector((-rep.y, rep.x, rep.z))   # (frente, esquerda, cima)
        d[f"clavq_{s}"] = rep_local.rotation_difference(agora)
        # angulos do braco da referencia com os comprimentos do NOSSO braco (proporcoes diferentes: copiar a posicao
        # do pulso torcia o cotovelo e dobrava o pulso)
        U = (_rest(f"lowerarm_{s}").translation - _rest(f"upperarm_{s}").translation).length
        F = (_rest(f"hand_{s}").translation - _rest(f"lowerarm_{s}").translation).length
        ub = (v(f"cotovelo_{s}") - v(f"ombro_{s}")).normalized(); fb = (v(f"pulso_{s}") - v(f"cotovelo_{s}")).normalized()
        d[f"cot_{s}"] = ub * U
        d[f"mao_{s}"] = ub * U + fb * F
        Fr = _frame_mao(v(f"pulso_{s}"), v(f"medio_{s}"), v(f"indicador_{s}"), v(f"minimo_{s}"))
        R = Fr @ _mao_rest(s).transposed()
        lam = (R @ REST[s][0]).normalized(); ded = (R @ REST[s][1]).normalized()
        Fa = _frame_antebraco(ub, fb)   # mao guardada em relacao ao antebraco: entre as poses-chave ela acompanha o braco
        d[f"lam_{s}"] = Fa.transposed() @ lam; d[f"ded_{s}"] = Fa.transposed() @ ded
        d[f"pe_{s}"] = _rest(f"ctrl_foot_{s}").translation + _desloc(m, f"tornozelo_{s}")
        d[f"pe_rot_{s}"] = _delta(m, f"tornozelo_{s}")
        # 1a pessoa: onde a mao e a lamina ficam vistas da camera da referencia (o script dela poe a camera num soquete
        # da cabeca, com a posicao e a rotacao da cabeca, sem rolar). Distancia na escala do nosso braco.
        if "olho_l" in m:
            cf, cr, cu, olho = _camera_ref(m)
            w = v(f"pulso_{s}") - olho
            d[f"cam_{s}"] = Vector((w.dot(cf), w.dot(cr), w.dot(cu))) * _A
            c = v(f"cotovelo_{s}") - olho
            d[f"camcot_{s}"] = Vector((c.dot(cf), c.dot(cr), c.dot(cu))) * _A
            d[f"camlam_{s}"] = Vector((lam.dot(cf), lam.dot(cr), lam.dot(cu)))
            d[f"camded_{s}"] = Vector((ded.dot(cf), ded.dot(cr), ded.dot(cu)))
    return d

_FRENTE_CABECA = []
def _camera_ref(m):
    """Camera de 1a pessoa da referencia: nos olhos, olhando para onde a cabeca olha, sem rolar.
    A frente da cabeca (eixo local) e calibrada no idle de 3a pessoa, em que o soldado olha reto para a frente."""
    if not _FRENTE_CABECA:
        r3 = _ref(r"ANIM_3p_Vanguard_PKG\AnimSet\ANIM_3p_1hsharp.psa")
        q3 = _q(r3.pose("3p_1hsharp_idle01", 0)["cabeca"][1])
        _FRENTE_CABECA.append(q3.inverted() @ Vector((0, -1, 0)))
    f = (_q(m["cabeca"][1]) @ _FRENTE_CABECA[0]).normalized()
    r = f.cross(Vector((0, 0, 1))).normalized(); u = r.cross(f)
    olho = (_v(m["olho_l"][0]) + _v(m["olho_r"][0])) * 0.5
    return f, r, u, olho

# ---------- mistura de duas poses-chave ----------
def _arco(a, b, t):
    """Vetor a partir do ombro: a direcao gira (arco) e o comprimento muda linear."""
    la, lb = a.length, b.length
    if la < 1e-4 or lb < 1e-4: return a.lerp(b, t)
    qa = a.normalized(); qb = b.normalized()
    ang = qa.angle(qb)
    if ang < 1e-3: d = qa
    else:
        ax = qa.cross(qb)
        if ax.length < 1e-6: ax = Vector((0, 0, 1))
        d = Quaternion(ax.normalized(), ang * t) @ qa
    return d * (la + (lb - la) * t)

def _frame_q(lam, ded):
    x = lam.normalized(); y = ded - x * ded.dot(x)
    y = y.normalized() if y.length > 1e-5 else x.orthogonal().normalized()
    return Matrix((x, y, x.cross(y))).transposed().to_quaternion()

def _mistura(A, B, t):
    out = {}
    for k, va in A.items():
        vb = B[k]
        if k.startswith(("mao_", "cot_", "cam_", "camcot_")): out[k] = _arco(va, vb, t)   # cam_: arco em volta do olho
        elif k.startswith("pe_rot_") or k.startswith("clavq_"): out[k] = va.slerp(vb, t)
        elif k.startswith(("lam_", "ded_", "camlam_", "camded_")): continue
        elif isinstance(va, Vector): out[k] = va.lerp(vb, t)
        else: out[k] = va + (vb - va) * t
    for s in ("l", "r"):   # lamina e dedos juntos (sem desmontar a mao)
        q = _frame_q(A[f"lam_{s}"], A[f"ded_{s}"]).slerp(_frame_q(B[f"lam_{s}"], B[f"ded_{s}"]), t).to_matrix()
        out[f"lam_{s}"] = q.col[0].copy(); out[f"ded_{s}"] = q.col[1].copy()
        if f"camlam_{s}" in A and f"camlam_{s}" in B:
            q = _frame_q(A[f"camlam_{s}"], A[f"camded_{s}"]).slerp(_frame_q(B[f"camlam_{s}"], B[f"camded_{s}"]), t).to_matrix()
            out[f"camlam_{s}"] = q.col[0].copy(); out[f"camded_{s}"] = q.col[1].copy()
    return out

# ---------- montar a pose no nosso esqueleto ----------
FP_PELA_CAMERA = [True]
FP_CAM_FRENTE = [0.0772]  # 1a pessoa: camera 7,7 cm a frente do olho (0,14 braco) - na referencia de 1a pessoa os ombros
                          # ficam 0,24 braco atras do olho (no nosso corpo, 0,10): o braco passa por baixo e por tras da tela.
                          # O mesmo valor esta no jogo (AEAWCharacter::HeadCamForward).
FP_MAO_MIN = [0.62]       # 1a pessoa: distancia minima da mao ao olho, em bracos (a guarda fica a 0,88; os golpes 0,8-1,0)   # 1a pessoa presa a camera como a referencia (desligar para comparar)
def aplicar_sintese(d, fp=False):
    reset()
    for s in ("l", "r"):
        R0 = _rest(f"ctrl_foot_{s}")
        setW(f"ctrl_foot_{s}", Matrix.Translation(d[f"pe_{s}"]) @ (d[f"pe_rot_{s}"].to_matrix() @ R0.to_3x3().normalized()).to_4x4())
    mv = d["quadril_desloc"] * (0.35 if fp else 1.0)
    rotW("pelvis", Z, d["quadril_giro"], mv)
    giro0 = d["quadril_giro"]
    for n, w in (("spine_01", 0.3), ("spine_02", 0.35), ("spine_03", 0.35)):
        rotW(n, Z, d["tronco_giro"] * w)
        f = Quaternion(Z, radians(giro0 + d["tronco_giro"] * 0.5)) @ Vector((0, -1, 0))
        esq = Vector((-f.y, f.x, 0))
        rotW(n, esq, d["incl_frente"] * w * (0.6 if fp else 1.0))
        rotW(n, f, -d["incl_lado"] * w)
    rotW("neck_01", Z, d["cabeca_giro"] * 0.5); rotW("head", Z, d["cabeca_giro"] * 0.5)
    fo = Quaternion(Z, radians(giro0 + d["tronco_giro"])) @ Vector((0, -1, 0))
    rotW("head", Vector((-fo.y, fo.x, 0)), d["cabeca_baixa"])
    # claviculas: mesma direcao (clavicula -> ombro) que a referencia, no espaco do nosso tronco
    ft = fo.copy(); et = Vector((-fo.y, fo.x, 0)); eixos = Matrix((ft, et, ft.cross(et))).transposed()
    for s in ("r", "l"):
        rr = (_rest(f"upperarm_{s}").translation - _rest(f"clavicle_{s}").translation).normalized()
        alvo_dir = (eixos @ (d[f"clavq_{s}"] @ Vector((-rr.y, rr.x, rr.z)))).normalized()
        base = W(f"clavicle_{s}").translation; atual = (W(f"upperarm_{s}").translation - base).normalized()
        q = atual.rotation_difference(alvo_dir)
        if q.angle < radians(35):   # limite anatomico do ombro
            setW(f"clavicle_{s}", Matrix.Translation(base) @ q.to_matrix().to_4x4() @ Matrix.Translation(-base) @ W(f"clavicle_{s}"))
    nossa_cam = None
    if fp and FP_PELA_CAMERA[0] and "cam_r" in d:
        f = (W("head").to_3x3() @ (_rest("head").to_3x3().inverted() @ Vector((0, -1, 0)))).normalized()
        r = f.cross(Vector((0, 0, 1))).normalized(); nossa_cam = (f, r, r.cross(f), eye() + f * FP_CAM_FRENTE[0])
    for s in ("r", "l"):
        ombro = W(f"upperarm_{s}").translation
        alvo = ombro + d[f"mao_{s}"]
        if nossa_cam:
            cf, cr, cu, olho = nossa_cam; c = d[f"cam_{s}"].copy()
            # Melhor que a referencia: a mao fica no mesmo lugar da tela (mesma direcao), mas nunca colada na lente
            # (na defesa a referencia traz a mao esquerda a 0,44 braco do olho: na tela ficava uma mao enorme).
            braco = (_rest(f"lowerarm_{s}").translation - _rest(f"upperarm_{s}").translation).length + \
                    (_rest(f"hand_{s}").translation - _rest(f"lowerarm_{s}").translation).length
            if c.length < FP_MAO_MIN[0] * braco: c = c.normalized() * FP_MAO_MIN[0] * braco
            alvo = olho + cf * c.x + cr * c.y + cu * c.z
            cl, cd = d[f"camlam_{s}"], d[f"camded_{s}"]
            lam = (cf * cl.x + cr * cl.y + cu * cl.z).normalized(); ded = (cf * cd.x + cr * cd.y + cu * cd.z).normalized()
            hand(s, lam, ded, alvo); reach_fix(s, lam, ded)
            k = d[f"camcot_{s}"]; cot = olho + cf * k.x + cr * k.y + cu * k.z   # cotovelo no plano do braco da referencia
            meio = (ombro + alvo) * 0.5; dd = cot - meio
            if dd.length > 0.01:
                M = W(f"pole_arm_{s}"); M.translation = cot + dd.normalized() * 0.35; setW(f"pole_arm_{s}", M)
            continue
        # 1a pessoa: as poses vem do conjunto de 1a pessoa da referencia (feito para a camera); sem empurrar o pulso
        # mao como medida (dedos e palma na direcao da referencia); a torcao do antebraco fica para os ossos de torcao
        Fa = _frame_antebraco(d[f"cot_{s}"], d[f"mao_{s}"] - d[f"cot_{s}"])
        lam = Fa @ d[f"lam_{s}"]; ded = Fa @ d[f"ded_{s}"]
        hand(s, lam, ded, alvo); reach_fix(s, lam, ded)
        cot = ombro + d[f"cot_{s}"]; meio = (ombro + alvo) * 0.5; dd = cot - meio
        if dd.length > 0.01:
            M = W(f"pole_arm_{s}"); M.translation = cot + dd.normalized() * 0.35; setW(f"pole_arm_{s}", M)

# ---------- curvas de tempo ----------
def _suave(u): return u * u * (3 - 2 * u)
def _acelera(u): return u * u                       # chega no contato com a maior velocidade
def _freia(u): return 1 - (1 - u) ** 2              # sai do contato rapido e freia

# atraso por canal (quadros): o quadril chega antes, o tronco depois, o braco por ultimo
ATRASO = {"quadril_giro": -2.5, "quadril_desloc": -2.0, "tronco_giro": -1.2, "incl_frente": -1.2, "incl_lado": -1.2,
          "cabeca_giro": -0.5, "cabeca_baixa": -0.5}

PASSO_MIN = 0.03   # m: abaixo disto o pe so se ajeita (sem levantar)

def _pes_no_chao(keys, s):
    """Onde o pe pousa em cada pose-chave: no chao (altura da primeira pose) e, se andou menos de 10 cm, no mesmo lugar.
    Ate 15 cm fica onde estava. Na referencia o pe pode estar no ar no quadro do contato (no meio do passo); segurar essa pose deixava o pe 0,5 s
    no ar com o peso do lado de fora do outro pe."""
    p0, q0 = keys[0][1][f"pe_{s}"], keys[0][1][f"pe_rot_{s}"]
    out = []
    for fr, d in keys:
        p, q = d[f"pe_{s}"].copy(), d[f"pe_rot_{s}"]
        if (p - p0).to_2d().length < 0.15:   # ate 15 cm: ajeitar o pe ia e voltava em 0,2 s (parecia tropeco)
            p, q = p0.copy(), q0.copy()
        else:
            dq = q @ q0.inverted(); tw = Quaternion((dq.w, 0, 0, dq.z)).normalized()   # so o giro em volta do eixo vertical
            p.z = p0.z; q = tw @ q0
        out.append((fr, p, q))
    # pe que sai e volta em ate 12 quadros (no Corte_Dir a referencia joga a perna de tras para tras no contato e
    # traz de volta): pousar la e voltar dava dois passos em 0,3 s e a perna nao alcancava o chao. Fica plantado.
    for i in range(1, len(out) - 1):
        (fa, pa, qa), (fi, pi_, qi), (fb, pb, qb) = out[i - 1], out[i], out[i + 1]
        if (pi_ - pa).to_2d().length >= 0.15 and (pb - pa).to_2d().length < 0.15 and fb - fa <= 12:
            out[i] = (fi, pa.copy(), qa.copy())
    return out

def _pe_passo(pk, f, contato_seg):
    """Pe no quadro f: travado, e em cada trecho em que ele muda de lugar, um passo levantado (sobe, anda e pousa
    com velocidade zero nas duas pontas: o pe nunca escorrega apoiado). Ate o contato o pe pousa no fim do trecho
    (o peso chega com o golpe); depois dele o passo sai logo no comeco do trecho (volta para a guarda)."""
    f = max(pk[0][0], min(pk[-1][0], f))
    for i in range(len(pk) - 1):
        if pk[i][0] <= f <= pk[i + 1][0]: break
    fa, pa, ra = pk[i]; fb, pb, rb = pk[i + 1]
    D = (pb - pa).to_2d().length
    n = max(1, fb - fa)
    if D < PASSO_MIN:
        u = _suave((f - fa) / n); return pa.lerp(pb, u), ra.slerp(rb, u), 0.0
    L = min(n, int(round(5 + 12 * D)))          # 10 cm ~ 6 quadros (0,2 s), 35 cm ~ 9 quadros (0,3 s)
    w0 = fb - L if i <= contato_seg else min(fa + 2, fb - L)
    if f <= w0: return pa.copy(), ra.copy(), 0.0
    if f >= w0 + L: return pb.copy(), rb.copy(), 0.0
    t = (f - w0) / L; u = _suave(t)
    h = max(0.05, min(0.09, 0.35 * D))          # altura do passo: 5 a 9 cm no tornozelo (o dedo sai 3-7 cm do chao)
    return pa.lerp(pb, u) + Vector((0, 0, h * sin(pi * t))), ra.slerp(rb, u), 1.0

MANGA_MIN = 0.14   # m: braco (manga) nunca mais perto que isto da camera de 1a pessoa

def _manga_longe_da_camera(d, fp):
    """1a pessoa (item 6, 2026-11-30): no golpe de cima pela esquerda o antebraco passava a 0,9 cm da camera (a manga tapava a
    tela num quadro). Se o braco chega a menos de MANGA_MIN do olho, a mao e o cotovelo andam de lado na tela, o necessario."""
    for _ in range(8):
        f_ = (W("head").to_3x3() @ (_rest("head").to_3x3().inverted() @ Vector((0, -1, 0)))).normalized()
        r_ = f_.cross(Vector((0, 0, 1))).normalized(); u_ = r_.cross(f_); olho = eye() + f_ * FP_CAM_FRENTE[0]
        pior = None
        for lado in ("r", "l"):
            for a1, a2 in (("upperarm", "lowerarm"), ("lowerarm", "hand")):
                p1 = W(f"{a1}_{lado}").translation; p2 = W(f"{a2}_{lado}").translation
                for t in (0.0, 0.25, 0.5, 0.75, 1.0):
                    v = p1.lerp(p2, t) - olho
                    if v.dot(f_) > 0 and (pior is None or v.length < pior[0]): pior = (v.length, lado, v)
        if pior is None or pior[0] >= MANGA_MIN: return
        dist, lado, v = pior
        lat = v - f_ * v.dot(f_)
        lat = lat.normalized() if lat.length > 1e-3 else -u_
        mv = Vector((0.0, lat.dot(r_), lat.dot(u_))) * 1.6 * (MANGA_MIN - dist + 0.02)   # mexer a mao move menos o meio do antebraco
        d[f"cam_{lado}"] = d[f"cam_{lado}"] + mv; d[f"camcot_{lado}"] = d[f"camcot_{lado}"] + mv
        aplicar_sintese(d, fp)

def sintetizar(name, keys, curvas, fam, fp=False, tipo="outro", antecipacao=0.0, estabilizar=0.5, vias=None, contato_seg=1, pe_livre=(),
               joelho_max=None):
    """keys = [(quadro, descritor)]; curvas[i] = curva de tempo do trecho keys[i] -> keys[i+1].
    vias = {i: [descritores]}: pontos por onde a mao passa dentro do trecho i (a curva de tempo vale para o trecho todo;
    cada pedaco recebe a parte do tempo proporcional ao caminho da mao, para a velocidade nao pular nos pontos)."""
    vias = vias or {}
    full = name + ("_FP" if fp else "")
    if SO_NOMES and name.split("_", 2)[-1] not in SO_NOMES: return None
    t0 = time.time()
    a = new_action("SRC_" + full); fam_fingers(fam); _prev_ref.clear(); _LASTH.clear()
    frames = [k[0] for k in keys]
    giro_guarda = keys[0][1]["tronco_giro"]
    pes = {s: _pes_no_chao(keys, s) for s in ("l", "r") if s not in pe_livre}   # pe livre (chute): segue as chaves no ar
    chao_livre = {s: min(k[1][f"pe_{s}"].z for k in keys) for s in pe_livre}
    def em(fr):
        fr = max(frames[0], min(frames[-1], fr))
        for i in range(len(keys) - 1):
            if keys[i][0] <= fr <= keys[i + 1][0]: break
        fa, A = keys[i]; fb, B = keys[i + 1]
        u = 0.0 if fb == fa else (fr - fa) / float(fb - fa)
        c = curvas[i](u)
        if vias.get(i):
            pts = [A] + vias[i] + [B]
            seg = [max(1e-4, (pts[j + 1]["mao_r"] - pts[j]["mao_r"]).length) for j in range(len(pts) - 1)]
            tot = sum(seg); acc = 0.0
            for j, sl in enumerate(seg):
                if c <= (acc + sl) / tot or j == len(seg) - 1:
                    return _mistura(pts[j], pts[j + 1], max(0.0, min(1.0, (c * tot - acc) / sl))), i, u
                acc += sl
        return _mistura(A, B, c), i, u
    for f in range(frames[0], frames[-1] + 1):
        d, i, u = em(f)
        for ch, atr in ATRASO.items():   # cadeia de forca
            d[ch] = em(f - atr)[0][ch]
        if i == 0 and antecipacao:       # antecipacao: a mao recua um pouco antes de preparar
            rec = sin(pi * min(1.0, u * 1.6)) * (1 - u) * antecipacao
            for s in ("r",):
                dirp = (keys[1][1][f"mao_{s}"] - keys[0][1][f"mao_{s}"])
                if dirp.length > 1e-4: d[f"mao_{s}"] = d[f"mao_{s}"] - dirp.normalized() * rec
        if not fp:   # 3a pessoa: cabeca olha o alvo; 1a pessoa: a cabeca e a camera (fica como a referencia planejou)
            d["cabeca_giro"] -= (d["tronco_giro"] - giro_guarda) * estabilizar
        for s in ("l", "r"):
            if s in pe_livre:
                # nunca abaixo do chao: o mais baixo que o pe fica nas chaves (antes era a altura do 1o quadro; na corrida o pe
                # comeca levantado e nunca mais descia — a perna ficava dobrada o ciclo todo)
                d[f"pe_{s}"] = d[f"pe_{s}"].copy(); d[f"pe_{s}"].z = max(d[f"pe_{s}"].z, chao_livre[s])
                continue
            d[f"pe_{s}"], d[f"pe_rot_{s}"], _ = _pe_passo(pes[s], f, contato_seg)
        aplicar_sintese(d, fp)
        if fp and FP_PELA_CAMERA[0] and "cam_r" in d:
            _manga_longe_da_camera(d, fp)
        for s in pe_livre:   # chute: o joelho para em ~158 graus como na referencia (153-159), nunca trava esticado
            a_ = (_rest(f"calf_{s}").translation - _rest(f"thigh_{s}").translation).length
            b_ = (_rest(f"foot_{s}").translation - _rest(f"calf_{s}").translation).length
            dmax = sqrt(a_ * a_ + b_ * b_ - 2 * a_ * b_ * cos(radians(joelho_max or JOELHO_CHUTE_MAX)))
            quadril = W(f"thigh_{s}").translation; v_ = d[f"pe_{s}"] - quadril
            if v_.length > dmax:
                d[f"pe_{s}"] = quadril + v_.normalized() * dmax; aplicar_sintese(d, fp)
        key_ref(f)
    f0, f1 = frames[0], frames[-1]
    mm = measure(a, f0, f1)
    mm["lamina"] = medir_lamina(a, f0, f1, fam.get("lamina_m", 0.22))
    if tipo in ("corte", "decima"): mm["fio"] = medir_fio(a, mm["lamina"]["pico_q"], f0, f1, fam.get("lamina_m", 0.22))
    if fp: mm["fp"] = medir_fp_cabeca(a, f0, f1)
    out = bake(a, full); spring_pass(out); rig_mode("ik")
    mm.update({"quadros": f1, "tipo": tipo, "familia": fam["nome"], "fonte": "sintese", "s": round(time.time() - t0, 1)})
    REL[full] = mm; NOVAS.append(full)
    return mm

def medir_lamina(a, f0, f1, comp):
    """Velocidade da ponta da lamina de verdade (weapon_r + comp metros na direcao da lamina), relativa a pelve."""
    sc = bpy.context.scene; arm.animation_data.action = a; prev = None; vels = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        g = mw @ pb["weapon_r"].head; d = (mw @ pb["weapon_r_tip"].head - g).normalized()
        p = g + d * comp - mw @ pb["pelvis"].head
        vels.append((f, round((p - prev).length * 30, 2) if prev is not None else 0.0)); prev = p
    pico = max(vels, key=lambda x: x[1])
    # alcance real: o quanto a ponta (com a lamina desta arma) chega a frente da raiz do soldado
    frente = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        g = mw @ pb["weapon_r"].head; d = (mw @ pb["weapon_r_tip"].head - g).normalized(); p = g + d * comp - mw.translation
        frente.append((round(-p.y, 2), f, round(p.z, 2)))
    a = max(frente)
    return {"pico_q": pico[0], "pico_m_s": pico[1], "alcance_m": a[0], "alcance_q": a[1], "alcance_alt": a[2]}

def medir_fio(a, q, f0, f1, comp):
    """No pico de velocidade: o fio (lado dos nos dos dedos, em sabre, faca e machado) vai na frente da lamina?
    cos = alinhamento fio x movimento. Se estiver atras, procura o giro da mao que poe o fio na frente:
    antebraco (pronacao/supinacao, ate 180) + pulso em volta da lamina, com a lamina no mesmo caminho (ate 30 graus)
    e o pulso dentro do limite (mao a ate 75 graus do antebraco)."""
    sc = bpy.context.scene; arm.animation_data.action = a
    def em(f):
        sc.frame_set(max(f0, min(f1, f)))
        g = mw @ pb["weapon_r"].head; d = (mw @ pb["weapon_r_tip"].head - g).normalized()
        return g, d
    ga, da = em(q - 1); gb, db = em(q + 1); g, d = em(q)
    kr = (mw @ pb["middle_01_r"].head - mw @ pb["hand_r"].head).normalized()
    fa = (mw @ pb["hand_r"].head - mw @ pb["lowerarm_r"].head).normalized()
    v = (gb + db * comp * 0.75) - (ga + da * comp * 0.75)
    if v.length < 1e-5: return {"cos": 1.0}
    v.normalize()
    def alinh(dd, kk):
        e = kk - dd * kk.dot(dd); vp = v - dd * v.dot(dd)
        return e.normalized().dot(vp.normalized()) if e.length > 1e-5 and vp.length > 1e-5 else 1.0
    c0 = alinh(d, kr); out = {"cos": round(c0, 2), "dobra": round(degrees(fa.angle(kr)))}
    if c0 >= 0.6: return out
    melhor = None
    for ga_ in range(-180, 181, 10):
        Ra = Matrix.Rotation(radians(ga_), 3, fa); d1 = Ra @ d; k1 = Ra @ kr
        if degrees(d1.angle(d)) > 30: continue
        for gb_ in range(-180, 181, 10):
            Rb = Matrix.Rotation(radians(gb_), 3, d1); k2 = Rb @ k1
            dob = degrees(fa.angle(k2))
            if dob > 75: continue
            c = alinh(d1, k2); custo = -c + (abs(ga_) + abs(gb_)) * 0.0008 + max(0, dob - 50) * 0.004
            if melhor is None or custo < melhor[0]: melhor = (custo, ga_, gb_, c, dob, degrees(d1.angle(d)))
    if melhor:
        out.update({"antebraco": melhor[1], "pulso": melhor[2], "cos_depois": round(melhor[3], 2), "dobra_depois": round(melhor[4]),
                    "lamina_desvio": round(melhor[5])})
    return out

def virar_fio(K, antebraco, pulso, s="r", V=None):
    """Gira a mao em volta do antebraco e depois em volta da lamina (quadro do antebraco), da preparacao ao fim do golpe;
    a volta para a guarda desfaz. Os pontos do meio do caminho (V) giram junto (copias novas: o original fica intacto)."""
    Ra = Matrix.Rotation(radians(antebraco), 3, Vector((1, 0, 0)))   # x do quadro do antebraco = o antebraco
    def gira(d):
        lam = Ra @ d[f"lam_{s}"]; ded = Ra @ d[f"ded_{s}"]
        d[f"lam_{s}"] = lam; d[f"ded_{s}"] = Matrix.Rotation(radians(pulso), 3, lam.normalized()) @ ded
    for _, d in K[1:-1]: gira(d)
    if V is not None:
        for i in list(V):
            V[i] = [dict(d) for d in V[i]]
            for d in V[i]: gira(d)

def medir_fp_olho(a, f0, f1):
    """1a pessoa com a camera nos olhos (como a referencia e como o mosquete no jogo): quadros sem mao nem lamina na tela."""
    sc = bpy.context.scene; arm.animation_data.action = a; off = []; perto = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        g = mw @ pb["weapon_r"].head; tip = mw @ pb["weapon_r_tip"].head; d = (tip - g).normalized()
        pts = [mw @ pb["hand_r"].head, g + d * 0.11, g + d * 0.22, mw @ pb["hand_l"].head]
        if not any(on_screen(cam_rifle(p)) for p in pts): off.append(f)
        if any(0 < cam_rifle(mw @ pb[n].head).x < 18 for n in ("hand_r", "lowerarm_r")): perto.append(f)
    return {"quadros_sem_mao_nem_lamina": off, "quadros_braco_colado_na_camera": perto}

CAM_CABECA = {"giro": 1.0}   # a camera olha para onde a cabeca da animacao olha (o corpo de 1a pessoa e inclinado para isso), sem rolar
def cam_cabeca(p):
    """Ponto do mundo -> espaco da camera presa nos olhos (cm: X frente, Y direita, Z cima), seguindo a cabeca."""
    f = (W("head").to_3x3() @ (_rest("head").to_3x3().inverted() @ Vector((0, -1, 0)))).normalized()
    olho = eye() + f * FP_CAM_FRENTE[0]   # mesma camera do jogo (a frente do olho)
    yaw = degrees(atan2(f.x, -f.y)) * CAM_CABECA["giro"]; pitch = degrees(asin(_cl(f.z))) * CAM_CABECA["giro"]
    # olhando para -Y, girar +X levanta o olhar: olhar para baixo (pitch negativo) e giro positivo em X... com sinal trocado
    R = (Matrix.Rotation(radians(yaw), 3, "Z") @ Matrix.Rotation(radians(-pitch), 3, "X")).inverted()   # sem rolar
    d = R @ (p - olho)
    return Vector((-d.y * 100, -d.x * 100, d.z * 100))

def medir_fp_cabeca(a, f0, f1):
    """1a pessoa com a camera seguindo a cabeca: quadros sem mao nem lamina na tela e quadros com o braco na lente."""
    sc = bpy.context.scene; arm.animation_data.action = a; off = []; perto = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        g = mw @ pb["weapon_r"].head; tip = mw @ pb["weapon_r_tip"].head; dl = (tip - g).normalized()
        pts = [mw @ pb["hand_r"].head, g + dl * 0.11, g + dl * 0.22, mw @ pb["hand_l"].head]
        if not any(on_screen(cam_cabeca(p)) for p in pts): off.append(f)
        if any(0 < cam_cabeca(mw @ pb[n].head).x < 18 for n in ("hand_r", "lowerarm_r")): perto.append(f)
    return {"quadros_sem_mao_nem_lamina": off, "quadros_braco_colado_na_camera": perto}

def dobra_referencia(ref, sq):
    """Dobra do pulso da propria referencia (antebraco x mao) em cada quadro, para comparar com a nossa."""
    out = []
    for t in range(ref.quadros(sq)):
        m = ref.pose(sq, t)
        ante = (_v(m["pulso_r"][0]) - _v(m["cotovelo_r"][0])).normalized(); mao = (_v(m["medio_r"][0]) - _v(m["pulso_r"][0])).normalized()
        out.append(round(degrees(ante.angle(mao)), 1))
    return out

# ---------- poses-chave tiradas da referencia ----------
def _vel_mao(ref, sq, s="r"):
    n = ref.quadros(sq)
    ps = []
    for t in range(n):
        m = ref.pose(sq, t); ps.append(_v(m[f"pulso_{s}"][0]) - _v(m["pelve"][0]))
    return [(ps[min(n - 1, t + 1)] - ps[max(0, t - 1)]).length for t in range(n)]

def chaves_golpe(ref, P, partes, marcas, pes_plantados=True, fp=False, guarda=None, contato_frente=False):
    """Guarda -> fim da preparacao -> CONTATO (maior velocidade da mao no golpe) -> fim do golpe -> guarda."""
    prep, golpe, rec = [P + s for s in partes]
    nprep, ngol = ref.quadros(prep), ref.quadros(golpe)
    vel = _vel_mao(ref, golpe); tc = max(range(ngol), key=lambda t: vel[t])
    if contato_frente:
        # Cortes: o contato e quando a mao passa NA FRENTE do corpo (onde o alvo esta), entre os quadros rapidos
        # (>= 60% do pico). No reves da referencia o pico de velocidade vem depois de a mao passar para o lado
        # (61 cm a direita): a ponta chegava so a 1,19 m e no jogo passava antes do alvo.
        def lado(t):
            m = ref.pose(golpe, t); return abs(_v(m["pulso_r"][0]).x - _v(m["pelve"][0]).x)
        rapidos = [t for t in range(ngol) if vel[t] >= 0.6 * vel[tc]]
        tc = min(rapidos, key=lado)
    w, r, last = marcas[1], marcas[2], marcas[3]
    fc = int(round(w + (r - w) * max(0.25, min(0.8, tc / max(1, ngol - 1)))))
    # comeca e termina na guarda da familia: na referencia o reves e o de cima pela esquerda comecam onde o golpe
    # anterior do combo terminou (40-67 cm longe da guarda), o que dava um pulo ao sair da guarda.
    G = {k: (v.copy() if hasattr(v, 'copy') else v) for k, v in guarda.items()} if guarda else descritor(ref.pose(prep, 0))
    K = [(1, G), (w, descritor(ref.pose(prep, nprep - 1))), (fc, descritor(ref.pose(golpe, tc))),
         (r, descritor(ref.pose(golpe, ngol - 1))), (last, G)]
    # meio do caminho da mao (pulso relativo a pelve) entre o fim da preparacao e o contato na referencia
    ps = [_v(ref.pose(golpe, t)["pulso_r"][0]) - _v(ref.pose(golpe, t)["pelve"][0]) for t in range(tc + 1)]
    cam = [0.0]
    for t in range(1, len(ps)): cam.append(cam[-1] + (ps[t] - ps[t - 1]).length)
    V = {}
    if tc >= 2 and cam[-1] > 1e-6:
        tm = min(range(1, tc), key=lambda t: abs(cam[t] - 0.5 * cam[-1]))
        V[1] = [descritor(ref.pose(golpe, tm))]
    # meio do caminho da mao na PREPARACAO (guarda -> fim da preparacao): na referencia a mao desce e vai para tras antes de
    # subir; sem este ponto o braco ia pelo caminho mais curto, na frente do rosto (em 1a pessoa a manga tapava a camera)
    pp = [_v(ref.pose(prep, t)["pulso_r"][0]) - _v(ref.pose(prep, t)["pelve"][0]) for t in range(nprep)]
    cp = [0.0]
    for t in range(1, len(pp)): cp.append(cp[-1] + (pp[t] - pp[t - 1]).length)
    if nprep >= 3 and cp[-1] > 1e-6:
        tp = min(range(1, nprep - 1), key=lambda t: abs(cp[t] - 0.5 * cp[-1]))
        V[0] = [descritor(ref.pose(prep, tp))]
    if pes_plantados:   # sem passo: os pes ficam onde estao na guarda (nada de escorregar)
        passo = max((K[2][1][f"pe_{s}"] - G[f"pe_{s}"]).length for s in ("l", "r"))
        if passo < 0.10 or fp:   # 1a pessoa: so os bracos aparecem, pes sempre plantados
            for d in [d for _, d in K] + [d for vs in V.values() for d in vs]:
                for s in ("l", "r"): d[f"pe_{s}"] = G[f"pe_{s}"].copy(); d[f"pe_rot_{s}"] = G[f"pe_rot_{s}"].copy()
    return K, [_suave, _acelera, _freia, _suave], V

def alongar(K, braco=0.0, inclina=0.0, avanco=0.0, giro=0.0, s="r"):
    """Mais alcance no contato (K[2]) e metade no fim do golpe (K[3]): braco estendido (fracao do comprimento total,
    cotovelo com leve dobra), tronco inclinado para a frente (graus) e quadril para a frente (metros; pes plantados)."""
    U = (_rest(f"lowerarm_{s}").translation - _rest(f"upperarm_{s}").translation).length
    F = (_rest(f"hand_{s}").translation - _rest(f"lowerarm_{s}").translation).length
    for i, w in ((2, 1.0), (3, 0.5)):
        d = K[i][1]
        if braco:
            m = d[f"mao_{s}"]; dist = m.length; alvo = max(dist, (U + F) * braco)
            dist2 = dist + (alvo - dist) * w; dirm = m.normalized()
            c = d[f"cot_{s}"]; lado = c - dirm * c.dot(dirm)
            lado = lado.normalized() if lado.length > 1e-5 else dirm.orthogonal().normalized()
            # cotovelo no triangulo ombro-cotovelo-mao com a nova distancia
            x = (U * U - F * F + dist2 * dist2) / (2 * dist2); h = max(0.0, U * U - x * x) ** 0.5
            d[f"cot_{s}"] = dirm * x + lado * h; d[f"mao_{s}"] = dirm * dist2
        d["incl_frente"] += inclina * w
        d["tronco_giro"] += giro * w   # gira o tronco no contato: traz o arco do golpe para a frente
        d["quadril_desloc"] = d["quadril_desloc"] + Vector((0, -avanco * w, 0))

# Transicoes de combo da referencia (golpe A -> golpe B). O 2o golpe da sequencia (reves, de cima pela esquerda) comeca
# onde o 1o terminou: a preparacao dele E a transicao. Os outros pares tem a sua propria animacao "XtoY".
def fonte_ponte(ref, P, ids, a, b):
    ra, rb = ids.get(a), ids.get(b)
    if not ra or not rb: return None
    for sq in ((ra + "to" + rb), (rb + "downtoup") if rb in (ra + "1",) else None):
        if sq and P + sq in ref.seqs: return P + sq
    return None

def chaves_ponte(ref, sq, A, B):
    """Ponte A -> B com o arco da transicao da referencia por cima da nossa interpolacao (o desvio da mao em relacao a
    reta, nao a pose dela: o inicio e o fim sao os nossos, com o fio e o alcance ja ajustados). Tempo: o da transicao
    da referencia + 0,1 s (regra do script da referencia)."""
    n = ref.quadros(sq); dur = n / ref.seqs[sq]["rate"] + 0.1
    total = max(4, int(round(dur * 30)) + 1)
    ps = [_v(ref.pose(sq, t)["pulso_r"][0]) - _v(ref.pose(sq, t)["pelve"][0]) for t in range(n)]
    a, b = ps[0], ps[-1]; ab = b - a
    def desvio(t):
        p = ps[t] - a
        if ab.length < 1e-6: return p.length
        u = ab.normalized(); return (p - u * p.dot(u)).length
    K = [(1, A)]
    if n > 2:
        tm = max(range(1, n - 1), key=desvio); u = tm / (n - 1)
        Ar, Br, Mr = descritor(ref.pose(sq, 0)), descritor(ref.pose(sq, n - 1)), descritor(ref.pose(sq, tm))
        base, rbase = _mistura(A, B, u), _mistura(Ar, Br, u); M = dict(base)
        for k, v in base.items():
            if k.startswith(("mao_", "cot_")) or k == "quadril_desloc": M[k] = v + (Mr[k] - rbase[k])
            elif isinstance(v, float) or isinstance(v, int): M[k] = v + (Mr[k] - rbase[k])
        K.append((1 + int(round((total - 1) * u)), M))
    K.append((total, B))
    return K, [_suave] * (len(K) - 1), round(dur, 3)

def chaves_reacao(ref, P, partes, marcas, base_inicio=True):
    """Pose inicial -> extremo (onde a cabeca e as maos mais se afastam) -> volta. Para defesas, reacoes e esquivas."""
    K = []
    for k, sq in enumerate(partes):
        sq = P + sq; n = ref.quadros(sq)
        a, b = marcas[k], marcas[k + 1]
        d0 = descritor(ref.pose(sq, 0))
        if not K: K.append((a, d0))
        def dist(t):
            d = descritor(ref.pose(sq, t))
            return (d["mao_r"] - d0["mao_r"]).length + abs(d["tronco_giro"] - d0["tronco_giro"]) * 0.01 + (d["quadril_desloc"] - d0["quadril_desloc"]).length
        te = max(range(n), key=dist) if n > 2 else n - 1
        fe = int(round(a + (b - a) * te / max(1, n - 1)))
        if a < fe < b: K.append((fe, descritor(ref.pose(sq, te))))
        K.append((b, descritor(ref.pose(sq, n - 1))))
    if base_inicio:   # termina exatamente onde comecou (emenda com a guarda)
        K[-1] = (K[-1][0], K[0][1])
    curvas = [_freia if i == 0 else _suave for i in range(len(K) - 1)]
    return K, curvas

def ajustar_guarda_fp(D, ajuste):
    """Gira, no espaco da camera, o braco de cada lado: ajuste = {"r"|"l": (sobe_graus, para_o_centro_graus)}.
    Camera: x frente, y direita, z cima (destro)."""
    for s, (sobe, centro) in ajuste.items():
        R = Matrix.Rotation(radians(-sobe), 3, "Y") @ Matrix.Rotation(radians(-centro if s == "r" else centro), 3, "Z")
        for k in (f"cam_{s}", f"camcot_{s}", f"camlam_{s}", f"camded_{s}"):
            if k in D: D[k] = R @ D[k]

JOELHO_CHUTE_MAX = 158.0   # graus (referencia: 153-159 no impacto)
CHUTE_SEQS = ("shovestart", "shoverelease_new", "shoverecover")
_BRACO = ("mao_", "cot_", "lam_", "ded_", "cam_", "camcot_", "camlam_", "camded_", "clavq_")
CHUTE_INFO = {}   # familia -> {"perna": "l"/"r", "marcas": (fim_prep, fim_golpe, ultimo)} (o jogo usa: perna que acerta e tempos)

def chute_ref(spec, nm, G, fam, fp):
    """Gera <familia>_Chute a partir do empurrao com o pe da referencia (sempre do conjunto de 3a pessoa da familia,
    para a mesma perna nas duas vistas)."""
    ref = _ref(spec["psa"]); P = spec["p"]
    if not all(P + q in ref.seqs for q in CHUTE_SEQS): return False
    D0 = descritor(ref.pose(P + CHUTE_SEQS[0], 0))
    amostras = []; t_acc = 0.0; marcas = []
    for k, q in enumerate(CHUTE_SEQS):
        n = ref.quadros(P + q); rate = ref.seqs[P + q]["rate"]
        for t in range(0 if k == 0 else 1, n):
            amostras.append((t_acc + t / rate, descritor(ref.pose(P + q, t))))
        t_acc += (n - 1) / rate
        marcas.append(1 + int(round(t_acc * 30)))
    # perna que chuta: a que mais sobe
    lado = max(("l", "r"), key=lambda s_: max(d[f"pe_{s_}"].z for _, d in amostras))
    apoio = "r" if lado == "l" else "l"
    ks = []
    for tm, D in amostras:
        f = 1 + int(round(tm * 30))
        if ks and f <= ks[-1][0]: continue
        K = dict(D)
        for kk, vv in G.items():   # bracos na guarda da arma
            if kk.startswith(_BRACO): K[kk] = vv.copy() if hasattr(vv, "copy") else vv
        for kk in ("quadril_giro", "tronco_giro", "incl_frente", "incl_lado", "cabeca_giro", "cabeca_baixa"):
            K[kk] = G[kk] + (D[kk] - D0[kk])   # o movimento da referencia em cima da nossa guarda
        K["quadril_desloc"] = G["quadril_desloc"] + (D["quadril_desloc"] - D0["quadril_desloc"])
        K[f"pe_{apoio}"] = G[f"pe_{apoio}"].copy(); K[f"pe_rot_{apoio}"] = G[f"pe_rot_{apoio}"].copy()
        K[f"pe_{lado}"] = G[f"pe_{lado}"] + (D[f"pe_{lado}"] - D0[f"pe_{lado}"])
        K[f"pe_rot_{lado}"] = (D[f"pe_rot_{lado}"] @ D0[f"pe_rot_{lado}"].inverted()) @ G[f"pe_rot_{lado}"]
        K = {kk: K[kk] for kk in G}   # mesmas chaves da guarda (a mistura entre poses precisa das duas)
        ks.append((f, K))
    ks[0] = (ks[0][0], G); ks[-1] = (ks[-1][0], G)
    mm = sintetizar(nm + "Chute", ks, [lambda u: u] * (len(ks) - 1), fam, fp, "chute", estabilizar=0.3, contato_seg=0, pe_livre=(lado,))
    CHUTE_INFO[fam["nome"]] = {"perna": lado, "marcas": (marcas[0], marcas[1], ks[-1][0])}
    if mm is not None:
        mm["chute"] = CHUTE_INFO[fam["nome"]]
    print("CHUTE", nm, "perna", lado, "marcas", CHUTE_INFO[fam["nome"]]["marcas"], "fp" if fp else "")
    return True

PSA_1HSHARP = (r"ANIM_3p_Vanguard_PKG\AnimSet\ANIM_3p_1hsharp.psa", "3p_1hsharp_")   # reserva (a faca nao tem corrida armada)

def _ref_com(spec, seqs):
    """Conjunto de 3a pessoa da familia se tiver as sequencias; senao o de 1 mao (sabre)."""
    for psa, P in ((spec["psa"], spec["p"]), PSA_1HSHARP):
        r = _ref(psa)
        if all(P + q in r.seqs for q in seqs): return r, P
    return None, None

def _pernas_de(K, J, D0, G, quadril=True):
    """Poe em K as pernas (os dois pes e a altura do quadril) da pose J da referencia, medidas a partir do idle D0 dela,
    em cima da nossa guarda G."""
    K = dict(K)
    for s in ("l", "r"):
        K[f"pe_{s}"] = G[f"pe_{s}"] + (J[f"pe_{s}"] - D0[f"pe_{s}"])
        K[f"pe_rot_{s}"] = (J[f"pe_rot_{s}"] @ D0[f"pe_rot_{s}"].inverted()) @ G[f"pe_rot_{s}"]
    if quadril: K["quadril_desloc"] = K["quadril_desloc"] + (J["quadril_desloc"] - D0["quadril_desloc"])
    return K

def correndo_salto_ref(spec, nm, G, chaves, fam, fp):
    """Golpe correndo e golpe no pulo (2026-11-30), feitos do golpe de cima da familia (chaves["DeCima"]):
    - Correndo: a preparacao e a pose da corrida armada da referencia (sprintcharge: corre com a arma levantada) e
      solta o golpe de cima. Marcas do jogo 10/18/36. As pernas no jogo vem da corrida.
    - Salto: o golpe de cima com as pernas do pulo da referencia: no ar os dois joelhos dobram (~50 graus) e os pes
      sobem; ao pousar o quadril desce para amortecer (joelhos ~57 graus) e volta. Marcas do jogo 12/19/40.
    A referencia nao tem golpe no pulo: so as pernas vem dela."""
    feitos = set()
    if "DeCima" not in chaves: return feitos
    K = chaves["DeCima"]   # (1,G) (fim prep) (contato) (fim golpe) (ultimo,G)
    so_mesmas = lambda D: {kk: D[kk] for kk in G}
    r, P = _ref_com(spec, ("sprintcharge",))
    if r is not None:
        n = r.quadros(P + "sprintcharge")
        W = descritor(r.pose(P + "sprintcharge", n // 2))
        for s in ("l", "r"): W[f"pe_{s}"] = G[f"pe_{s}"].copy(); W[f"pe_rot_{s}"] = G[f"pe_rot_{s}"].copy()
        W = so_mesmas(W)
        ks = [(1, G), (10, W), (14, K[2][1]), (18, K[3][1]), (36, G)]
        sintetizar(nm + "Correndo", ks, [_suave, _acelera, _freia, _suave], fam, fp, "decima", antecipacao=0.03)
        feitos.add("Correndo")
    r, P = _ref_com(spec, ("jumpdown", "jumppreland", "idle01"))
    if r is not None:
        D0 = descritor(r.pose(P + "idle01", 0))
        J = descritor(r.pose(P + "jumpdown", r.quadros(P + "jumpdown") // 2))             # no ar
        A = descritor(r.pose(P + "jumppreland", r.quadros(P + "jumppreland") // 2))       # amortecendo o pouso
        ks = [(1, G), (6, so_mesmas(_pernas_de(G, J, D0, G))), (12, so_mesmas(_pernas_de(K[1][1], J, D0, G))),
              (15, so_mesmas(_pernas_de(K[2][1], J, D0, G))), (19, so_mesmas(_pernas_de(K[3][1], J, D0, G))),
              (26, so_mesmas(_pernas_de(K[3][1], A, D0, G))), (40, G)]
        sintetizar(nm + "Salto", ks, [_suave, _suave, _acelera, _freia, _suave, _suave], fam, fp, "decima",
                   contato_seg=0, pe_livre=("l", "r"))
        feitos.add("Salto")
    print("CORRENDO/SALTO", nm, sorted(feitos), "fp" if fp else "")
    return feitos

# ---------- Locomocao pela referencia (item 5, 2026-11-30): pernas e quadril de todas as armas ----------
# No jogo as pernas vem destas animacoes (o tronco/bracos vem do combate). Pes, quadril e tronco absolutos da referencia
# (o descritor ja poe na escala do nosso esqueleto); os bracos ficam na guarda (nao aparecem: o combate cobre).
LOCO_SEQS = {
    # andar normal (corrida leve da referencia), 8 direcoes
    "Loco_Frente": "frun", "Loco_FrenteEsq": "flrun", "Loco_FrenteDir": "frrun", "Loco_Esq": "lrun", "Loco_Dir": "rrun",
    "Loco_Tras": "brun", "Loco_TrasEsq": "blrun", "Loco_TrasDir": "brrun",
    # correr (sprint): frente e diagonais
    "Loco_Correr": "sprint", "Loco_CorrerFrenteEsq": "sprintFL", "Loco_CorrerFrenteDir": "sprintFR",
    "Loco_CorrerTrasEsq": "sprintBL", "Loco_CorrerTrasDir": "sprintBR",
    # agachado
    "Loco_AgachadoParado": "crouchidle", "Loco_AgachadoFrente": "crouchfrun", "Loco_AgachadoTras": "crouchBrun",
    "Loco_AgachadoEsq": "crouchlrun", "Loco_AgachadoDir": "crouchrrun",
    # pulo: subir, no ar (laco), preparar o pouso, pousar
    "Loco_PuloSubir": "jumpup", "Loco_PuloAr": "jumpdown", "Loco_PuloPrepara": "jumppreland", "Loco_PuloPouso": "jumppland",
}
LOCO_SEQS["Loco_PuloPouso"] = "jumpland"
LOCO_LACO = {k for k in LOCO_SEQS if not k.startswith("Loco_Pulo") or k == "Loco_PuloAr"}
LOCO_INFO = {}

def locomocao_ref(G, fam):
    import json
    ref, P = _ref(PSA_1HSHARP[0]), PSA_1HSHARP[1]
    feitos = set()
    for nome, sq in LOCO_SEQS.items():
        if P + sq not in ref.seqs: continue
        if SO_NOMES and nome not in SO_NOMES and nome.split("_", 1)[-1] not in SO_NOMES: continue
        n = ref.quadros(P + sq); rate = ref.seqs[P + sq]["rate"]; ks = []
        for t in range(n):
            f = 1 + int(round(t / rate * 30))
            if ks and f <= ks[-1][0]: continue
            D = descritor(ref.pose(P + sq, t))
            K = {kk: (D[kk] if kk in D and not kk.startswith(_BRACO) else (vv.copy() if hasattr(vv, "copy") else vv)) for kk, vv in G.items()}
            ks.append((f, K))
        if nome in LOCO_LACO and len(ks) > 2: ks[-1] = (ks[-1][0], ks[0][1])   # laco fechado
        # velocidade natural: o pe apoiado (baixo) desliza para tras na velocidade do corpo
        vel = []
        for (fa, A), (fb, B) in zip(ks, ks[1:]):
            for lado in ("l", "r"):
                pa, pb_ = A[f"pe_{lado}"], B[f"pe_{lado}"]; chao = min(k[1][f"pe_{lado}"].z for k in ks)
                if pa.z < chao + 0.025 and pb_.z < chao + 0.025:
                    vel.append(((pb_ - pa).to_2d().length * 30.0 / (fb - fa), (pb_ - pa).to_2d()))
        vm = sorted(v for v, _ in vel)[len(vel) // 2] if vel else 0.0
        sintetizar("AS_" + nome, ks, [lambda u: u] * (len(ks) - 1), fam, False, "loco", estabilizar=0.0, contato_seg=0,
                   pe_livre=("l", "r"), joelho_max=176.0)
        LOCO_INFO[nome] = {"seq": sq, "quadros": ks[-1][0], "duracao_s": round((ks[-1][0] - 1) / 30.0, 3), "velocidade_cm_s": round(vm * 100)}
        print("LOCO", nome, LOCO_INFO[nome], flush=True)
        feitos.add(nome)
    with open(os.path.join(AQUI, "dados", "locomocao.json"), "w", encoding="utf-8") as fh:
        json.dump(LOCO_INFO, fh, indent=1, ensure_ascii=False)
    return feitos

def build_familia_sintese(fam, spec, fp):
    """Faca (e as outras familias com tabela): golpes, guarda e defesas pelo sintetizador."""
    if fp and spec.get("psa_fp"):
        ref = _ref(spec["psa_fp"]); P = spec.get("p_fp", spec["p"])
        if spec.get("braco_esq_3p") or spec.get("braco_esq_de"):
            golpes = None
            if spec.get("braco_esq_de"): psa_e, p_e = spec["braco_esq_de"]; golpes = (_ref(psa_e), p_e)
            ref = RefMista(ref, P, _ref(spec["psa"]), spec["p"], golpes=golpes)
    else:
        ref = _ref(spec["psa"]); P = spec["p"]
    nm = "AS_" + fam["nome"] + "_"; feitos = set()
    # guarda: o idle INTEIRO da referencia (balanco, respiracao, peso), em poses-chave a cada 10 quadros; laco fechado
    g, _ = spec["guarda"]
    balanco = []   # variacao do idle em relacao ao quadro 0 (usada tambem na defesa segurada)
    if P + g in ref.seqs:
        n = ref.quadros(P + g); G = descritor(ref.pose(P + g, 0))
        for t in range(0, n - 5, 10):
            D = descritor(ref.pose(P + g, t))
            for s in ("l", "r"): D[f"pe_{s}"] = G[f"pe_{s}"].copy(); D[f"pe_rot_{s}"] = G[f"pe_rot_{s}"].copy()   # pes plantados
            balanco.append((1 + t, D))
        balanco.append((n, G))   # fecha o laco no quadro 0
        if fp and spec.get("fp_guarda"):   # enquadramento da guarda por arma (como se cada arma tivesse a sua inclinacao de camera)
            vistos = set()
            for _, D in balanco:
                if id(D) not in vistos: vistos.add(id(D)); ajustar_guarda_fp(D, spec["fp_guarda"])
        if fp and spec.get("fp_guarda_alvo"):   # alvo direto: mao num ponto da tela e lamina numa direcao (o balanco vai junto)
            vistos = set(); RR = {}
            for _, D in balanco:
                if id(D) in vistos: continue
                vistos.add(id(D))
                for s, (az, el, lam_alvo) in spec["fp_guarda_alvo"].items():
                    if s not in RR:   # rotacoes calculadas no 1o quadro e aplicadas a todos (mantem o balanco)
                        alvo = Vector((cos(radians(el)) * cos(radians(az)), cos(radians(el)) * sin(radians(az)), sin(radians(el))))
                        R1 = D[f"cam_{s}"].normalized().rotation_difference(alvo).to_matrix()
                        R2 = (R1 @ D[f"camlam_{s}"]).normalized().rotation_difference(Vector(lam_alvo).normalized()).to_matrix()
                        RR[s] = (R1, R2)
                    R1, R2 = RR[s]
                    D[f"cam_{s}"] = R1 @ D[f"cam_{s}"]; D[f"camcot_{s}"] = R1 @ D[f"camcot_{s}"]
                    D[f"camlam_{s}"] = R2 @ (R1 @ D[f"camlam_{s}"]); D[f"camded_{s}"] = R2 @ (R1 @ D[f"camded_{s}"])
        sintetizar(nm + "Guarda", balanco, [_suave] * (len(balanco) - 1), fam, fp, "guarda"); feitos.add("Guarda")
    # Correr (laco), Guardar a arma e Sacar a arma: poses da referencia ao longo da sequencia, com o tempo dela.
    # Os pes ficam plantados (no jogo as pernas vem do andar/correr); o enquadramento de 1a pessoa vem da camera.
    G0 = balanco[0][1] if balanco else (descritor(ref.pose(P + g, 0)) if P + g in ref.seqs else None)
    for nome_m, sq_m, passo in (("Correr", "sprint", 5), ("Guardar", "equipdown", 4), ("Sacar", "equipup", 4)):
        if G0 is None or P + sq_m not in ref.seqs: continue
        n = ref.quadros(P + sq_m); rate = ref.seqs[P + sq_m]["rate"]; ks = []
        for t in list(range(0, n - 1, passo)) + [n - 1]:
            D = descritor(ref.pose(P + sq_m, t))
            for s in ("l", "r"): D[f"pe_{s}"] = G0[f"pe_{s}"].copy(); D[f"pe_rot_{s}"] = G0[f"pe_rot_{s}"].copy()
            f = 1 + int(round(t / rate * 30))
            if ks and f <= ks[-1][0]: f = ks[-1][0] + 1
            ks.append((f, D))
        if nome_m == "Correr": ks[-1] = (ks[-1][0], ks[0][1])   # fecha o laco
        if nome_m == "Guardar": ks[0] = (ks[0][0], G0)          # sai da nossa guarda
        if nome_m == "Sacar": ks[-1] = (ks[-1][0], G0)          # termina na nossa guarda
        sintetizar(nm + nome_m, ks, [_suave] * (len(ks) - 1), fam, fp, "outro", estabilizar=0.3); feitos.add(nome_m)
    chaves = {}
    G_familia = descritor(ref.pose(P + g, 0)) if P + g in ref.seqs else None
    if fp and (spec.get("fp_guarda") or spec.get("fp_guarda_alvo")) and balanco: G_familia = balanco[0][1]   # os golpes saem da guarda ajustada
    for nome, (partes, marcas, tipo) in spec["golpes"].items():
        if all(P + s in ref.seqs for s in partes):
            K, C, V = chaves_golpe(ref, P, partes, marcas, fp=fp, guarda=G_familia, contato_frente=False)   # testado: no reves a lamina apontava para cima e no Corte_Esq pegava um passo
            # alcance por arma (fam["alcance"][tipo] = (braco, inclina, avanco)): a referencia e de outra arma/tamanho
            ajuste = fam.get("alcance", {}).get(nome) or fam.get("alcance", {}).get(tipo)   # por golpe, senao por tipo
            if ajuste: alongar(K, *ajuste)
            mm = sintetizar(nm + nome, K, C, fam, fp, tipo, antecipacao=0.03, vias=V); feitos.add(nome)
            # A espada da referencia tem dois fios: no reves ela corta com o falso fio. Sabre, faca e machado tem um so:
            # a mao gira (antebraco + pulso) para o fio ir na frente, e o golpe e refeito. Uma passada so: uma segunda
            # poe o fio mais na frente mas tira a lamina do caminho (o golpe encurta).
            fio0 = mm.get("fio", {}) if mm else {}
            if fam.get("fio_unico") and fio0.get("cos", 1) < 0.6 and fio0.get("cos_depois", -9) > fio0["cos"] + 0.1:
                Kb = [(f, dict(d)) for f, d in K]; Vb = dict(V)
                virar_fio(K, fio0["antebraco"], fio0["pulso"], V=V)
                novo = sintetizar(nm + nome, K, C, fam, fp, tipo, antecipacao=0.03, vias=V)
                alc = lambda r: r["max_alcance(q,alc,alt,x,v)"][1]
                # torcao: sem os ossos de torcao do antebraco, acima de ~150 graus a malha do pulso amassa (pior que o fio atras)
                tor = lambda r: r["piores"]["pulso_torcao"]
                motivo = ("fio" if novo["fio"]["cos"] <= fio0["cos"] else "dobra" if novo["piores"]["pulso_dobra"] > 100
                          else "alcance" if alc(novo) < 0.85 * alc(mm) else "torcao" if tor(novo) > max(150, tor(mm) + 20) else "")
                if motivo:
                    K[:] = Kb; V = Vb; mm = sintetizar(nm + nome, K, C, fam, fp, tipo, antecipacao=0.03, vias=V)   # piorou: volta
                    mm["fio_nao_virado"] = {**fio0, "motivo": motivo, "cos_tentado": novo["fio"]["cos"], "torcao_tentada": tor(novo)}
                else:
                    mm = novo; mm["fio_virado"] = fio0
            chaves[nome] = K
    # Chute (2026-11-30): o empurrao com o pe da referencia (inicio, soltura, volta), no tempo dela. Pernas, quadril e tronco
    # vem dela; os bracos ficam na guarda da arma; a perna de apoio fica plantada; a perna que chuta vai livre no ar.
    # Antes o chute de sabre/faca/machado era o antigo (feito a mao): a perna nao esticava (joelho 145 graus no impacto).
    if G_familia is not None and chute_ref(spec, nm, G_familia, fam, fp): feitos.add("Chute")
    if G_familia is not None: feitos |= correndo_salto_ref(spec, nm, G_familia, chaves, fam, fp)
    if G_familia is not None and fam["nome"] == "Sabre" and not fp: feitos |= locomocao_ref(G_familia, fam)
    # parry: levanta rapido, segura (quadros 5-10) e volta; finta: vai ate a preparacao do corte e volta
    base_g = spec.get("golpe_base", "Corte_Esq")   # golpe de referencia da guarda (punhos: Soco_Esq)
    if P + "parryup" in ref.seqs and base_g in chaves:
        G = chaves[base_g][0][1]
        Pd = descritor(ref.pose(P + "parryup", ref.quadros(P + "parryup") - 1))
        for s in ("l", "r"): Pd[f"pe_{s}"] = G[f"pe_{s}"].copy(); Pd[f"pe_rot_{s}"] = G[f"pe_rot_{s}"].copy()
        sintetizar(nm + "Parry", [(1, G), (5, Pd), (10, Pd), (20, G)], [_freia, _suave, _suave], fam, fp, "defesa"); feitos.add("Parry")
        # defesa segurada: a pose da defesa com o mesmo balanco do idle por cima (antes ficava congelada num quadro)
        if balanco:
            B0 = balanco[0][1]; Ks = []
            for f, D in balanco:
                K = dict(Pd)
                for k, v in D.items():
                    if k.startswith(("mao_", "cot_", "cam_", "camcot_")) or k == "quadril_desloc" or isinstance(v, (int, float)):
                        K[k] = Pd[k] + (v - B0[k])
                Ks.append((f, K))
            sintetizar(nm + "Defesa_Segura", Ks, [_suave] * (len(Ks) - 1), fam, fp, "defesa"); feitos.add("Defesa_Segura")
        W = chaves[base_g][1][1]
        sintetizar(nm + "Finta", [(1, G), (11, W), (19, G)], [_suave, _suave], fam, fp, "defesa"); feitos.add("Finta")
        # pontes de combo: do fim do golpe A direto a preparacao do golpe B; cancelar: da preparacao para a guarda alta
        ids = {k.replace("_", ""): k for k in chaves}
        for ia, a_ in ids.items():
            for ib, b_ in ids.items():
                if ia == ib: continue
                sq = fonte_ponte(ref, P, spec.get("ids", {}), ia, ib)
                if sq:   # transicao da referencia: arco e tempo dela
                    Kp, Cp, dur = chaves_ponte(ref, sq, chaves[a_][3][1], chaves[b_][1][1])
                    mm = sintetizar(nm + f"Combo_{ia}_{ib}", Kp, Cp, fam, fp, "ponte")
                    if mm: mm["ponte_ref"] = {"seq": sq[len(P):], "dur_s": dur}
                else:    # par sem transicao na referencia: ponte direta
                    sintetizar(nm + f"Combo_{ia}_{ib}", [(1, chaves[a_][3][1]), (fam["ponte"], chaves[b_][1][1])], [_suave], fam, fp, "ponte")
                feitos.add(f"Combo_{ia}_{ib}")
            sintetizar(nm + f"{ia}_ParaDefesa", [(1, chaves[a_][1][1]), (fam["p_def"], Pd)], [_freia], fam, fp, "ponte")
            feitos.add(f"{ia}_ParaDefesa")
    for nome, (partes, marcas, tipo) in spec["defesas"].items():
        partes_ok = [s for s in partes if s not in ("=",) and not s.startswith("~")]
        if not partes_ok or len(partes_ok) != len(partes) or not all(P + s in ref.seqs for s in partes_ok): continue
        K, C = chaves_reacao(ref, P, partes, marcas, base_inicio=tipo != "defesa")
        sintetizar(nm + nome, K, C, fam, fp, tipo, estabilizar=0.3, contato_seg=0); feitos.add(nome)
    return feitos
