# Fisica das animacoes da faca: as nossas (o .blend aberto) x as da referencia (.psa), cada uma no seu tempo.
# So leitura (nao salva o .blend). Uso:
#   blender -b Modelos/animacoes/dados/Combate.blend --python Modelos/animacoes/medir_fisica.py -- saida.json [Nome1,Nome2]
# Medidas: escorregao dos pes apoiados; atrito necessario (aceleracao horizontal do centro de massa / (g + vertical));
# queda mais rapida que g; equilibrio (centro de massa extrapolado de Hof x apoio dos pes, 5 cm de largura);
# suavidade (log dimensionless jerk; mais perto de zero = mais suave); submovimentos da mao; pico de velocidade do
# pulso; freio; ordem da cadeia de forca (quadril -> tronco -> braco -> antebraco -> mao). A referencia e medida com o
# movimento da raiz (como foi feita); as nossas ficam no lugar (no jogo a capsula anda: golpes 2-5 cm, esquivas muito).
import bpy, sys, json, math, os
from mathutils import Vector

AQUI = r"C:\Users\allys\Desktop\Projeto\game\Modelos\animacoes"
sys.path.insert(0, AQUI)
import curvas_referencia as CR
src = open(os.path.join(AQUI, "combate_referencia.py"), encoding="utf-8").read()
i0 = src.index("FACA_REF = {"); i1 = src.index("\n}\n", i0) + 3
ns = {}; exec(src[i0:i1], ns); SPEC = ns["FACA_REF"]
SAIDA = sys.argv[sys.argv.index("--") + 1]
SO = sys.argv[sys.argv.index("--") + 2].split(",") if len(sys.argv) > sys.argv.index("--") + 2 else None

G = 981.0
arm = bpy.data.objects["SK_Soldado"]; mw = arm.matrix_world
for pb in arm.pose.bones:
    for c in pb.constraints: c.mute = True          # acoes ja estao assadas em FK
ROLE = {"pelve": "pelvis", "coluna3": "spine_03", "pescoco": "neck_01", "cabeca": "head"}
for s in "lr":
    ROLE.update({f"ombro_{s}": f"upperarm_{s}", f"cotovelo_{s}": f"lowerarm_{s}", f"pulso_{s}": f"hand_{s}",
                 f"medio_{s}": f"middle_01_{s}", f"quadril_{s}": f"thigh_{s}", f"joelho_{s}": f"calf_{s}",
                 f"tornozelo_{s}": f"foot_{s}", f"dedao_pe_{s}": f"ball_{s}"})
sc = bpy.context.scene

def serie_nossa(nome):
    a = bpy.data.actions.get(nome)
    if not a: return None
    arm.animation_data.action = a
    f0, f1 = int(a.frame_range[0]), int(a.frame_range[1])
    S = []
    for f in range(f0, f1 + 1):
        sc.frame_set(f)
        S.append({r: (mw @ arm.pose.bones[b].head) * 100.0 for r, b in ROLE.items()})
    return S, 1.0 / sc.render.fps

ref = CR.Referencia(SPEC["psa"])
alt_nossa = (mw @ arm.data.bones["head"].head_local).z * 100.0
alt_ref = ref.repouso()["cabeca"][0][2]
K = alt_nossa / alt_ref

def serie_ref(partes):
    S = []; marcas = [0]; rate = None
    for k, sq in enumerate(partes):
        nome = SPEC["p"] + sq
        rate = ref.seqs[nome]["rate"]
        n = ref.quadros(nome)
        off = Vector((0, 0, 0))
        if k > 0:
            p0 = ref.pose(nome, 0); off = S[-1]["raiz"] - Vector(p0["raiz"][0]) * K; off.z = 0
        for i in range(0 if k == 0 else 1, n):
            p = ref.pose(nome, i)
            S.append({r: Vector(p[r][0]) * K + off for r in list(ROLE) + ["raiz"]})
        marcas.append(len(S) - 1)
    return S, 1.0 / rate, marcas

# ---------------- medidas ----------------
def dif(xs, dt):
    n = len(xs); out = []
    for i in range(n):
        a, b = max(0, i - 1), min(n - 1, i + 1)
        out.append((xs[b] - xs[a]) / ((b - a) * dt) if b > a else xs[i] * 0)
    return out

def ldj(pos, dt):
    v = dif(pos, dt); a = dif(v, dt); j = dif(a, dt)
    vp = max(x.length for x in v); T = dt * (len(pos) - 1)
    if vp < 1e-6: return None
    integ = sum(x.length_squared for x in j) * dt
    return -math.log(max(1e-12, T ** 3 / vp ** 2 * integ))

def picos(sp):
    vp = max(sp); P = []
    for i in range(1, len(sp) - 1):
        if sp[i] > sp[i - 1] and sp[i] >= sp[i + 1] and sp[i] > 0.2 * vp:
            if P and min(sp[P[-1]:i + 1]) > 0.8 * min(sp[P[-1]], sp[i]):
                if sp[i] > sp[P[-1]]: P[-1] = i
                continue
            P.append(i)
    return len(P)

W = {"cab": .081, "tronco": .497, "braco": .028, "antebraco": .016, "mao": .006, "coxa": .100, "canela": .0465, "pe": .0145}
def com(p):
    up = (p["cabeca"] - p["pescoco"]).normalized()
    c = (p["cabeca"] + up * 10) * W["cab"] + (p["pelve"] + p["pescoco"]) * 0.5 * W["tronco"]
    for s in "lr":
        c += (p[f"ombro_{s}"] + p[f"cotovelo_{s}"]) * 0.5 * W["braco"] + (p[f"cotovelo_{s}"] + p[f"pulso_{s}"]) * 0.5 * W["antebraco"]
        c += (p[f"pulso_{s}"] + p[f"medio_{s}"]) * 0.5 * W["mao"] + (p[f"quadril_{s}"] + p[f"joelho_{s}"]) * 0.5 * W["coxa"]
        c += (p[f"joelho_{s}"] + p[f"tornozelo_{s}"]) * 0.5 * W["canela"] + (p[f"tornozelo_{s}"] + p[f"dedao_pe_{s}"]) * 0.5 * W["pe"]
    return c

def hull(pts):
    pts = sorted(set((round(p[0], 3), round(p[1], 3)) for p in pts))
    if len(pts) <= 2: return pts
    def cr(o, a, b): return (a[0]-o[0])*(b[1]-o[1]) - (a[1]-o[1])*(b[0]-o[0])
    lo, up = [], []
    for p in pts:
        while len(lo) >= 2 and cr(lo[-2], lo[-1], p) <= 0: lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up) >= 2 and cr(up[-2], up[-1], p) <= 0: up.pop()
        up.append(p)
    return lo[:-1] + up[:-1]

def dseg(p, a, b):
    ax, ay = b[0]-a[0], b[1]-a[1]; L = ax*ax + ay*ay
    t = 0 if L == 0 else max(0, min(1, ((p[0]-a[0])*ax + (p[1]-a[1])*ay) / L))
    return math.hypot(p[0]-a[0]-t*ax, p[1]-a[1]-t*ay)

def margem(p, H, raio=5.0):
    """distancia com sinal do ponto ao poligono de apoio (+ dentro), com 5 cm de largura do pe."""
    if len(H) == 1: return raio - math.hypot(p[0]-H[0][0], p[1]-H[0][1])
    if len(H) == 2: return raio - dseg(p, H[0], H[1])
    d = min(dseg(p, H[i], H[(i+1) % len(H)]) for i in range(len(H)))
    dentro = all((H[(i+1) % len(H)][0]-H[i][0])*(p[1]-H[i][1]) - (H[(i+1) % len(H)][1]-H[i][1])*(p[0]-H[i][0]) >= 0 for i in range(len(H)))
    return raio + d if dentro else raio - d

def angvel(dirs, dt):
    out = [0.0] * len(dirs)
    for i in range(1, len(dirs) - 1):
        a, b = dirs[i - 1].normalized(), dirs[i + 1].normalized()
        out[i] = math.degrees(a.angle(b)) / (2 * dt) if a.length > 0 and b.length > 0 else 0
    return out

def yaw_vel(vecs, dt):
    ys = [math.atan2(v.y, v.x) for v in vecs]
    for i in range(1, len(ys)):
        while ys[i] - ys[i-1] > math.pi: ys[i] -= 2*math.pi
        while ys[i] - ys[i-1] < -math.pi: ys[i] += 2*math.pi
    return [abs(math.degrees(x)) for x in dif(ys, dt)]

def medir(S, dt, marcas=None, golpe=False, lado="r"):
    n = len(S); out = {"dur_s": round(dt * (n - 1), 3)}
    # pes: cada ponto (tornozelo, dedao) apoiado se esta a 3 cm do chao da animacao (o mais baixo dos dois pes)
    chao = {t: min(min(p[f"{t}_l"].z, p[f"{t}_r"].z) for p in S) for t in ("tornozelo", "dedao_pe")}
    def apoio(p, s):
        a, b = p[f"tornozelo_{s}"], p[f"dedao_pe_{s}"]
        if not (a.z < chao["tornozelo"] + 3 or b.z < chao["dedao_pe"] + 3): return []
        d = (b - a); d.z = 0
        d = d.normalized() * 6 if d.length > 1e-3 else d
        z = min(a.z, b.z)
        return [Vector((a.x - d.x, a.y - d.y, z)), Vector((b.x + d.x, b.y + d.y, z))]
    desl = 0.0; vmax_desl = 0.0
    for s in "lr":
        for i in range(1, n):
            ds = [math.hypot(S[i][f"{t}_{s}"].x - S[i-1][f"{t}_{s}"].x, S[i][f"{t}_{s}"].y - S[i-1][f"{t}_{s}"].y)
                  for t in ("tornozelo", "dedao_pe") if S[i-1][f"{t}_{s}"].z < chao[t] + 3 and S[i][f"{t}_{s}"].z < chao[t] + 3]
            if ds:
                d = min(ds); desl += d; vmax_desl = max(vmax_desl, d / dt)   # pe girando no dedao: o dedao nao anda
    out["pe_escorrega_cm"] = round(desl, 1); out["pe_escorrega_max_cm_s"] = round(vmax_desl, 1)
    # centro de massa
    C = [com(p) for p in S]; V = dif(C, dt); A = dif(V, dt)
    mu = []; queda = []; mos = []; fora = 0; DBG = []
    for i in range(n):
        pts = apoio(S[i], "l") + apoio(S[i], "r")
        if not pts: continue
        ah = math.hypot(A[i].x, A[i].y); az = A[i].z
        mu.append(ah / max(1.0, G + az)); queda.append(az / G)
        H = hull([(q.x, q.y) for q in pts])
        l = max(30.0, C[i].z - min(q.z for q in pts)); w0 = math.sqrt(G / l)
        x = (C[i].x + V[i].x / w0, C[i].y + V[i].y / w0)
        m = margem(x, H); mos.append(m); fora += m < 0
        DBG.append((i, round(m, 1), "".join(t for t in "lr" if apoio(S[i], t)), [round(c, 0) for c in (C[i].x, C[i].y)], [round(c, 0) for c in x],
                    [[round(q.x), round(q.y)] for q in pts]))
    out["atrito_necessario_max"] = round(max(mu), 2) if mu else None
    out["quadros_atrito_acima_0.6"] = sum(1 for x in mu if x > 0.6)
    out["queda_mais_rapida_que_g"] = sum(1 for x in queda if x < -1.0)
    out["acel_vertical_min_g"] = round(min(queda), 2) if queda else None
    out["equilibrio_margem_min_cm"] = round(min(mos), 1) if mos else None
    out["equilibrio_quadros_fora_%"] = round(100.0 * fora / max(1, len(mos)), 0)
    out["com_vel_max_m_s"] = round(max(v.length for v in V) / 100, 2)
    # curvas
    rel = [p[f"pulso_{lado}"] - p["pelve"] for p in S]
    out["suavidade_mao_LDJ"] = round(ldj(rel, dt), 2) if ldj(rel, dt) else None
    out["suavidade_cabeca_LDJ"] = round(ldj([p["cabeca"] for p in S], dt), 2) if ldj([p["cabeca"] for p in S], dt) else None
    out["suavidade_pelve_LDJ"] = round(ldj([p["pelve"] for p in S], dt), 2) if ldj([p["pelve"] for p in S], dt) else None
    sp = [v.length for v in dif(rel, dt)]
    out["mao_submovimentos"] = picos(sp)
    if golpe:
        we, re_ = marcas[1], marcas[2]
        c = max(range(we, re_ + 1), key=lambda i: sp[i])
        cg = max(range(n), key=lambda i: sp[i])
        out["mao_vel_pico_m_s"] = round(sp[c] / 100, 2)
        out["pico_global_na_fase_de_golpe"] = we <= cg <= re_
        k = c
        while k < n - 1 and sp[k] > 0.5 * sp[c]: k += 1
        out["freio_ate_50%_ms"] = round((k - c) * dt * 1000)
        out["prep_ate_contato_ms"] = round((c - we) * dt * 1000)
        out["caminho_prep_ate_contato_cm"] = round(sum((rel[i + 1] - rel[i]).length for i in range(we, c)), 1)
        sinais = {
            "quadril": yaw_vel([p["quadril_r"] - p["quadril_l"] for p in S], dt),
            "tronco": yaw_vel([p["ombro_r"] - p["ombro_l"] for p in S], dt),
            "braco": angvel([p[f"cotovelo_{lado}"] - p[f"ombro_{lado}"] for p in S], dt),
            "antebraco": angvel([p[f"pulso_{lado}"] - p[f"cotovelo_{lado}"] for p in S], dt),
            "mao": angvel([p[f"medio_{lado}"] - p[f"pulso_{lado}"] for p in S], dt),
        }
        j0 = max(0, c - int(round(0.4 / dt))); j1 = min(n - 1, c + int(round(0.1 / dt)))
        cad = {}
        for nm, sg in sinais.items():
            m = max(range(j0, j1 + 1), key=lambda i: sg[i])
            cad[nm] = round((m - c) * dt * 1000)
        out["cadeia_ms_antes_do_contato"] = cad
        ordem = [cad[x] for x in ("quadril", "tronco", "braco", "antebraco", "mao")]
        out["cadeia_em_ordem"] = sum(1 for i in range(4) if ordem[i] <= ordem[i + 1])
    return out

R = {"escala_ref": round(K, 3)}
for nome, (partes, marcas, tipo) in {"Guarda": ([SPEC["guarda"][0]], [1, 60], "guarda"), **SPEC["golpes"], **SPEC["defesas"]}.items():
    if any(s == "=" or s.startswith("~") for s in partes): continue
    if not all(SPEC["p"] + s in ref.seqs for s in partes): continue
    if SO and nome not in SO: continue
    so = serie_nossa("AS_Faca_" + nome)
    if not so: continue
    S, dt = so; golpe = nome in SPEC["golpes"]
    mo = [m - 1 for m in marcas]; mo[-1] = min(mo[-1], len(S) - 1)
    Sr, dtr, mr = serie_ref(partes)
    try:
        R[nome] = {"tipo": tipo, "nosso": medir(S, dt, mo, golpe), "ref": medir(Sr, dtr, mr, golpe)}
        R[nome]["ref"]["raiz_anda_cm"] = round(max((q["raiz"] - Sr[0]["raiz"]).to_2d().length for q in Sr), 1)
        R[nome]["ref"]["pelve_anda_cm"] = round(max((q["pelve"] - Sr[0]["pelve"]).to_2d().length for q in Sr), 1)
        R[nome]["nosso"]["pelve_anda_cm"] = round(max((q["pelve"] - S[0]["pelve"]).to_2d().length for q in S), 1)
    except Exception as e:
        R[nome] = {"erro": repr(e)}
    print("FEITO", nome, flush=True)
json.dump(R, open(SAIDA, "w"), indent=1, ensure_ascii=False)
print("OK", SAIDA)
