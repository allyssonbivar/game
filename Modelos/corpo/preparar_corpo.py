"""Prepara o corpo humano novo do soldado a partir do T-pose do usuario (referencia\\chagecharacter\\T-Pose.obj).
Rodar em segundo plano (nao mexe no Soldado.blend), nesta ordem: alto, leve 10000, bake, pesos calor
  blender -b --python Modelos/corpo/preparar_corpo.py -- <etapa> [args]
Etapas:
  alto                  importa o OBJ, escala para a altura do SK_Soldado, pes em Z=0, centro em X=0
                        -> dados/corpo_alto.blend (objeto "Corpo_Alto", ~1,5 M triangulos, so para bake)
  leve [faces]          voxel 4 mm + reducao por regiao (cabeca 6 mil, maos 4 mil, resto 10 mil triangulos
                        com faces=10000) + limpeza de lascas + cola no alto -> dados/corpo_leve.blend ("Corpo_Leve")
  bake [res]            UV por partes do corpo + normal map assado do alto -> dados/T_Corpo_N.png
  pesos [calor]         (com o Soldado.blend aberto) pesos copiados do corpo antigo; com "calor", pesos
                        automaticos do Blender no corpo (maos e pes continuam copiados) + poses de teste
                        -> dados/corpo_pesos.blend e dados/pose_*.png
  preview <leve|alto>   renders frente/lado/rosto/mao em dados/preview_*.png
Frente do soldado = -Y, esquerda = +X, pes em Z=0, metros.
"""
import bpy, sys, os, math, time
import numpy as np
from mathutils import Vector, Quaternion, Matrix

AQUI = os.path.dirname(os.path.abspath(__file__))
DADOS = os.path.join(AQUI, "dados")
os.makedirs(DADOS, exist_ok=True)
OBJ = os.path.join(AQUI, "..", "..", "referencia", "chagecharacter", "T-Pose.obj")
ALTURA = 1.8046   # altura do corpo atual do SK_Soldado em repouso (m)

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ETAPA = ARGS[0] if ARGS else "alto"


def coords(ob):
    a = np.empty(len(ob.data.vertices) * 3, dtype=np.float64)
    ob.data.vertices.foreach_get("co", a)
    a = a.reshape(-1, 3)
    mw = np.array(ob.matrix_world)
    return a @ mw[:3, :3].T + mw[:3, 3]


# Braços: o humano tem cotovelo em |x|=0,43 e pulso em 0,665; os ossos do SK_Soldado estão em 0,461 e 0,738.
# Decisão do usuário (2026-11-28): esticar a malha até os ossos (nenhuma animação muda).
# Mapa por trechos em |x| (a partir de 0,20 o braço começa a esticar; a mão só desliza, não muda de tamanho).
BRACO_X = ((0.20, 0.20), (0.43, 0.461), (0.665, 0.738))
# Linha dos ossos do braço no SK_Soldado em repouso (|x| -> y, z): ombro, cotovelo, pulso, meio dos dedos.
OSSO_X = (0.188, 0.461, 0.738, 0.90, 1.0)
OSSO_Y = (0.062, 0.082, 0.062, 0.070, 0.070)
OSSO_Z = (1.436, 1.436, 1.436, 1.435, 1.435)


def mapa_braco(ax):
    (x0, y0), (x1, y1), (x2, y2) = BRACO_X
    out = ax.copy()
    m = (ax > x0) & (ax <= x1)
    out[m] = y0 + (ax[m] - x0) * (y1 - y0) / (x1 - x0)
    m = (ax > x1) & (ax <= x2)
    out[m] = y1 + (ax[m] - x1) * (y2 - y1) / (x2 - x1)
    m = ax > x2
    out[m] = ax[m] + (y2 - x2)
    return out


def esticar_bracos(ob):
    me = ob.data
    a = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", a); a = a.reshape(-1, 3)
    # só a altura dos braços (abaixo disso, quadril e pernas não passam de |x| 0,20)
    braco = a[:, 2] > 1.25
    ax = np.abs(a[:, 0])
    nx = mapa_braco(ax)
    a[braco, 0] = np.sign(a[braco, 0]) * nx[braco]
    # Centra o braço na linha dos ossos (o humano tem o braço ~3-4 cm à frente e ~1-2 cm acima dela).
    # Desvio medido por fatia em |x| (centro da fatia x linha dos ossos), suavizado; entra aos poucos entre 0,20 e 0,32.
    ax = np.abs(a[:, 0])
    xs = np.arange(0.20, 1.0, 0.02)
    dy = np.zeros_like(xs); dz = np.zeros_like(xs)
    for i, x in enumerate(xs):
        m = braco & (ax >= x - 0.02) & (ax < x + 0.02)
        if m.sum() < 30:
            dy[i] = dy[i - 1]; dz[i] = dz[i - 1]; continue
        cy = (a[m, 1].min() + a[m, 1].max()) / 2   # centro da caixa (o polegar puxa a média)
        cz = (a[m, 2].min() + a[m, 2].max()) / 2
        if x > 0.80:   # dedos: o polegar fica fora da fatia a partir daqui
            cy = a[m, 1].mean()
        dy[i] = np.interp(x, OSSO_X, OSSO_Y) - cy
        dz[i] = np.interp(x, OSSO_X, OSSO_Z) - cz
    k = np.ones(5) / 5
    dy = np.convolve(np.pad(dy, 2, mode='edge'), k, mode='valid')
    dz = np.convolve(np.pad(dz, 2, mode='edge'), k, mode='valid')
    entra = np.clip((ax - 0.20) / 0.12, 0, 1)
    entra = entra * entra * (3 - 2 * entra)
    a[braco, 1] += (np.interp(ax, xs, dy) * entra)[braco]
    a[braco, 2] += (np.interp(ax, xs, dz) * entra)[braco]
    for x, y, z in zip(xs[::5], dy[::5], dz[::5]):
        print("EAW braço |x|=%.2f  dy=%+.3f  dz=%+.3f" % (x, y, z))
    me.vertices.foreach_set("co", a.ravel()); me.update()
    print("EAW braços esticados: ponta da mão agora em |x| = %.3f" % np.abs(a[:, 0]).max())


# ---------------------------------------------------------------- mãos
# Medido no alto (2026-11-28): sulcos entre os dedos em y 0,062 / 0,086 / 0,106 a partir de |x| 0,875 (onde os dedos
# se separam da palma); centros dos dedos 0,050 / 0,074 / 0,096 / 0,114; fileiras de ossos 0,033 / 0,062 / 0,084 / 0,109.
MAO_DY = -0.012                      # a mão inteira vai 1,2 cm para a frente (até as fileiras de ossos)
DEDO_X0 = 0.875                      # começo dos dedos (|x|)
SULCOS = (0.050, 0.074, 0.094)       # depois do MAO_DY: indicador|médio, médio|anelar, anelar|mínimo
DEDO_C = (0.038, 0.062, 0.084, 0.102)
DEDO_ALVO = (0.033, 0.062, 0.084, 0.109)
FRESTA = 0.003                       # largura do recorte entre os dedos (m)
DEDO_APERTO = 0.85                   # cada dedo afina 15% em volta do próprio centro (abre a fresta entre eles)
# polegar: no humano sai reto para a frente; os ossos do polegar descem ~27°. Gira em volta da base.
POLEGAR_BASE = Vector((0.795, 0.030, 1.430))
POLEGAR_DIR_MALHA = Vector((0.0855, -0.0335, 0.0)).normalized()
POLEGAR_DIR_OSSO = Vector((0.097, -0.057, -0.056)).normalized()


def _suave(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def ajustar_mao(ob):
    """Gira o polegar até a direção dos ossos e desloca a mão até as fileiras de ossos (antes do voxel)."""
    me = ob.data
    a = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", a); a = a.reshape(-1, 3)
    for s in (1.0, -1.0):
        base = Vector((POLEGAR_BASE.x * s, POLEGAR_BASE.y, POLEGAR_BASE.z))
        dm = Vector((POLEGAR_DIR_MALHA.x * s, POLEGAR_DIR_MALHA.y, POLEGAR_DIR_MALHA.z))
        do = Vector((POLEGAR_DIR_OSSO.x * s, POLEGAR_DIR_OSSO.y, POLEGAR_DIR_OSSO.z))
        q = dm.rotation_difference(do)
        # peso: cilindro em volta do eixo do polegar (raio ~1,4 cm, borda suave) x entrada suave a partir da base
        # (um corte reto em y levava junto a lateral do indicador e rasgava a base do polegar)
        rel = a - np.array(base)
        ao_longo = rel @ np.array(dm)
        radial = np.linalg.norm(rel - np.outer(ao_longo, np.array(dm)), axis=1)
        # o polegar inteiro (y < 0,036: entre ele e o indicador há uma fresta) gira junto; o comprimento é limitado
        # para não pegar a lateral do indicador; perto da base (onde o polegar se junta à palma) a entrada é suave
        lado = (a[:, 0] * s > 0.74) & (a[:, 2] > 1.36) & (a[:, 2] < 1.50) & (ao_longo < 0.10) & (radial < 0.03) \
            & (a[:, 1] < 0.036)
        perto_base = 1.0 - _suave((ao_longo - 0.03) / 0.02)
        cai_y = 1.0 - _suave((a[:, 1] - 0.022) / 0.014)
        w = _suave((ao_longo + 0.005) / 0.035) * (1.0 - perto_base * (1.0 - cai_y))
        w = np.where(lado, w, 0.0)
        for i in np.nonzero(w > 0)[0]:
            qi = Quaternion().slerp(q, float(w[i]))
            p = Vector(a[i]) - base
            a[i] = np.array(base + qi @ p)
        # mão inteira para a frente (o polegar já foi posto no lugar: fica fora)
        mao = (a[:, 0] * s > 0.70) & (a[:, 2] > 1.25)
        f = _suave((a[:, 0] * s - 0.70) / 0.06) * (1.0 - w)
        a[mao, 1] += MAO_DY * f[mao]
        print("EAW mão %s: polegar girado %.1f° (%d vértices)" % ("esq" if s > 0 else "dir", math.degrees(q.angle), int((w > 0).sum())))
    me.vertices.foreach_set("co", a.ravel()); me.update()


def dedo_de(y):
    """0 indicador, 1 médio, 2 anelar, 3 mínimo (pelo y, na região dos dedos)."""
    return np.searchsorted(np.array(SULCOS), y)


def mover_dedos(ob):
    """Leva cada dedo até a fileira do seu osso e afina em volta do centro (vale para o alto e o leve)."""
    me = ob.data
    a = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", a); a = a.reshape(-1, 3)
    ax = np.abs(a[:, 0])
    reg = (ax > DEDO_X0 - 0.03) & (a[:, 2] > 1.38) & (a[:, 2] < 1.49) & (a[:, 1] > 0.026)
    k = dedo_de(a[:, 1])
    c = np.array(DEDO_C)[k]; alvo = np.array(DEDO_ALVO)[k]
    f_mov = _suave((ax - (DEDO_X0 - 0.03)) / 0.04)      # entra aos poucos desde a palma
    f_ap = _suave((ax - DEDO_X0) / 0.02)                  # afinar só depois da separação
    novo_y = alvo + (a[:, 1] - c) * (1 - (1 - DEDO_APERTO) * f_ap)
    a[reg, 1] = (a[:, 1] + (novo_y - a[:, 1]) * f_mov)[reg]
    me.vertices.foreach_set("co", a.ravel()); me.update()


def separar_dedos(ob):
    """Abre a fresta entre os dedos com um recorte booleano (fatia fina em cada sulco, do começo dos dedos
    até depois da ponta). O booleano exato já devolve a malha fechada. Depois move/afina os dedos."""
    import bmesh
    cortadores = []
    for s in (1.0, -1.0):
        for yc in SULCOS:
            me = bpy.data.meshes.new("corte")
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0)
            bm.to_mesh(me); bm.free()
            c = bpy.data.objects.new("Corte", me)
            bpy.context.scene.collection.objects.link(c)
            x0, x1 = DEDO_X0, 1.02
            c.location = (s * (x0 + x1) / 2, yc, 1.435)
            c.scale = (x1 - x0, FRESTA, 0.16)
            cortadores.append(c)
    for c in cortadores:
        m = ob.modifiers.new("fresta", 'BOOLEAN')
        m.operation = 'DIFFERENCE'; m.solver = 'EXACT'; m.object = c
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.modifier_apply(modifier=m.name)
    for c in cortadores:
        bpy.data.objects.remove(c)
    me = ob.data
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='BEAUTY')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    ruins = sum(1 for e in bm.edges if not e.is_manifold)
    bm.to_mesh(me); bm.free(); me.update()
    print("EAW dedos: 6 frestas recortadas, arestas nao-manifold %d" % ruins)
    mover_dedos(ob)


# ---------------------------------------------------------------- olhos
# Medido no alto: centro das pálpebras em |x| 0,0325, z 1,678; a pálpebra fechada fica funda, em y ≈ -0,100
# (a pálpebra de cima e a sobrancelha vêm para a frente, até -0,111).
OLHO_R = 0.0118                      # globo de ~24 mm
OLHO_C = (0.0325, -0.1005 + OLHO_R, 1.678)   # a frente do globo fica 0,5 mm à frente da pálpebra fechada
OLHO_ABERTURA = (0.0140, 0.0046)     # semi-eixos da abertura das pálpebras (x, z)


def abrir_olhos(ob):
    """Sem furar a pele: adensa a região do olho, afunda a pele dentro da abertura (o globo aparece na frente)
    e assenta as pálpebras por cima do globo (pele nunca a menos de 0,9 mm da superfície do globo)."""
    import bmesh
    me = ob.data
    bm = bmesh.new(); bm.from_mesh(me)
    for s in (1.0, -1.0):
        cx, cy, cz = OLHO_C[0] * s, OLHO_C[1], OLHO_C[2]
        ax, az = OLHO_ABERTURA
        def r2(p):
            return ((p.x - cx) / ax) ** 2 + ((p.z - cz) / az) ** 2
        for _ in range(2):
            reg = [f for f in bm.faces if f.calc_center_median().y < -0.07
                   and ((f.calc_center_median().x - cx) / (ax * 1.8)) ** 2 + ((f.calc_center_median().z - cz) / (az * 3.0)) ** 2 < 1.0]
            arestas = list({e for f in reg for e in f.edges})
            bmesh.ops.subdivide_edges(bm, edges=arestas, cuts=1, use_grid_fill=True)
            bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3])
        c = Vector((cx, cy, cz))
        n_abre = n_assenta = 0
        for v in bm.verts:
            if v.co.y > -0.07 or abs(v.co.x - cx) > 0.03 or abs(v.co.z - cz) > 0.025:
                continue
            d = v.co - c
            if r2(v.co) < 1.0:
                # dentro da abertura: a pele vai para trás do globo
                alvo = OLHO_R - 0.0025
                if d.length > alvo:
                    v.co = c + d.normalized() * alvo
                    n_abre += 1
            elif d.length < OLHO_R + 0.0009:
                v.co = c + d.normalized() * (OLHO_R + 0.0009)
                n_assenta += 1
        print("EAW olho %s: %d vertices afundados, %d assentados sobre o globo" % ("esq" if s > 0 else "dir", n_abre, n_assenta))
    bm.normal_update()
    bm.to_mesh(me); bm.free(); me.update()


def criar_olhos(arm, corpo):
    """Globos oculares (material próprio M_Olho, 100% no osso head) juntados ao corpo."""
    mat = material_olho()
    olhos = []
    for s in (1.0, -1.0):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=12, radius=OLHO_R,
                                             location=(OLHO_C[0] * s, OLHO_C[1], OLHO_C[2]),
                                             rotation=(math.radians(90), 0, 0))
        o = bpy.context.active_object
        o.name = "Olho_" + ("E" if s > 0 else "D")
        o.data.materials.append(mat)
        bpy.ops.object.shade_smooth()
        g = o.vertex_groups.new(name="head")
        g.add(list(range(len(o.data.vertices))), 1.0, 'REPLACE')
        olhos.append(o)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for o in olhos:
        o.select_set(True)
    corpo.select_set(True)
    bpy.context.view_layer.objects.active = corpo
    bpy.ops.object.join()
    print("EAW olhos: 2 globos juntados (material M_Olho)")


def etapa_alto():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.obj_import(filepath=OBJ)
    ob = bpy.context.selected_objects[0]
    ob.name = ob.data.name = "Corpo_Alto"
    a = coords(ob)
    s = ALTURA / (a[:, 2].max() - a[:, 2].min())
    ob.scale = (s, s, s)
    bpy.context.view_layer.update()
    a = coords(ob)
    ob.location = (-(a[:, 0].max() + a[:, 0].min()) / 2, 0, -a[:, 2].min())
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    esticar_bracos(ob)
    ajustar_mao(ob)
    # a textura que veio no OBJ e cinza com sombra embutida (nao e pele): fica so a malha
    ob.data.materials.clear()
    for img in list(bpy.data.images):
        bpy.data.images.remove(img)
    a = coords(ob)
    print("EAW alto: escala %.4f  min %s  max %s  verts %d" % (s, a.min(0).round(4), a.max(0).round(4), len(a)))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(DADOS, "corpo_alto.blend"))


def contar_problemas(me):
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me)
    ne = sum(1 for e in bm.edges if not e.is_manifold)
    nv = sum(1 for v in bm.verts if not v.is_manifold)
    partes = 0
    vistos = set()
    for v in bm.verts:
        if v.index in vistos:
            continue
        partes += 1
        pilha = [v]
        while pilha:
            x = pilha.pop()
            if x.index in vistos:
                continue
            vistos.add(x.index)
            pilha.extend(e.other_vert(x) for e in x.link_edges)
    bm.free()
    return ne, nv, partes


def limpar_manifold(ob):
    """Dedos encostados geram vertices/arestas 'gravata' no voxel: apaga, fecha os furos e fica so com a maior parte."""
    import bmesh
    me = ob.data
    for i in range(4):
        ne, nv, partes = contar_problemas(me)
        print("EAW manifold: arestas ruins %d, vertices ruins %d, partes %d" % (ne, nv, partes))
        if ne == 0 and nv == 0 and partes == 1:
            return
        bm = bmesh.new(); bm.from_mesh(me)
        ruins = [v for v in bm.verts if not v.is_manifold]
        bmesh.ops.delete(bm, geom=ruins, context='VERTS')
        # so a maior ilha
        bm.verts.ensure_lookup_table()
        ilha = {}
        n = 0
        for v in bm.verts:
            if v in ilha:
                continue
            pilha = [v]
            while pilha:
                x = pilha.pop()
                if x in ilha:
                    continue
                ilha[x] = n
                pilha.extend(e.other_vert(x) for e in x.link_edges)
            n += 1
        tam = [0] * n
        for v, k in ilha.items():
            tam[k] += 1
        maior = max(range(n), key=lambda k: tam[k])
        bmesh.ops.delete(bm, geom=[v for v, k in ilha.items() if k != maior], context='VERTS')
        bordas = [e for e in bm.edges if e.is_boundary]
        bmesh.ops.holes_fill(bm, edges=bordas, sides=0)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(me); bm.free()
        me.update()


def regiao(co, nome):
    cabeca = (co[:, 2] > 1.47) & (np.abs(co[:, 0]) < 0.17)
    maos = np.abs(co[:, 0]) > 0.70   # pulso do esqueleto em 0,738
    return {"cabeca": cabeca, "maos": maos, "corpo": ~cabeca & ~maos}[nome]


def reduzir_regiao(ob, nome, alvo_tri):
    """Seleciona as faces da regiao (todos os vertices dentro) e colapsa so elas ate ~alvo_tri."""
    for _ in range(3):
        bpy.ops.object.mode_set(mode='OBJECT')
        co = coords(ob)
        dentro = regiao(co, nome)
        me = ob.data
        sel_v = dentro.tolist()
        me.vertices.foreach_set("select", sel_v)
        nt = 0
        fs = []
        for p in me.polygons:
            s = all(sel_v[i] for i in p.vertices)
            fs.append(s)
            if s:
                nt += len(p.vertices) - 2
        me.polygons.foreach_set("select", fs)
        print("EAW regiao %s: %d triangulos (alvo %d)" % (nome, nt, alvo_tri))
        if nt <= alvo_tri * 1.05:
            return
        # arestas tambem (senao ficam marcadas da regiao anterior e o colapso pega o que nao devia)
        es = [sel_v[e.vertices[0]] and sel_v[e.vertices[1]] for e in me.edges]
        me.edges.foreach_set("select", es)
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_mode(type='FACE')
        bpy.ops.mesh.decimate(ratio=max(0.005, alvo_tri / nt), use_symmetry=True, symmetry_axis='X')
    bpy.ops.object.mode_set(mode='OBJECT')


def limpar_lascas(ob, qual_min=0.08, passes=6):
    """Triângulos 'lasca' (quase sem área) estragam a UV e o sombreamento: colapsa a aresta mais curta de cada um."""
    import bmesh
    me = ob.data
    bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    for _ in range(passes):
        bmesh.ops.dissolve_degenerate(bm, dist=0.0002, edges=bm.edges[:])
        ruins = []
        for f in bm.faces:
            per = f.calc_perimeter()
            if per <= 0:
                continue
            q = 4 * math.sqrt(3) * f.calc_area() / (per * per)
            if q < qual_min:
                ruins.append(min(f.edges, key=lambda e: e.calc_length()))
        ruins = list({e for e in ruins if e.is_valid})
        if not ruins:
            break
        # uma aresta por face e sem vizinhas repetidas (colapsos independentes)
        usados, lista = set(), []
        for e in ruins:
            if e.verts[0] in usados or e.verts[1] in usados:
                continue
            # condição de ligação: só colapsa se as pontas tiverem exatamente 2 vizinhos em comum
            # (senão o colapso cria arestas com 3+ faces)
            n0 = {x.other_vert(e.verts[0]) for x in e.verts[0].link_edges}
            n1 = {x.other_vert(e.verts[1]) for x in e.verts[1].link_edges}
            if len(n0 & n1) != 2 or not e.is_manifold:
                continue
            usados.update(e.verts); lista.append(e)
        bmesh.ops.collapse(bm, edges=lista, uvs=False)
        print("EAW lascas: %d arestas colapsadas" % len(lista))
    # faces duplicadas (mesmos vértices) e "bolsos" deixados pelos colapsos: apaga e fecha o furo
    vistos, dup = {}, []
    for f in bm.faces:
        k = frozenset(v.index for v in f.verts)
        if k in vistos:
            dup += [f, vistos[k]]
        else:
            vistos[k] = f
    dup = list({f for f in dup if f.is_valid})
    if dup:
        bmesh.ops.delete(bm, geom=dup, context='FACES_ONLY')
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-6)
    soltas = [e for e in bm.edges if not e.link_faces]
    bmesh.ops.delete(bm, geom=soltas, context='EDGES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=0)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    ruins = sum(1 for e in bm.edges if not e.is_manifold)
    print("EAW lascas: %d faces duplicadas removidas, arestas nao-manifold restantes %d" % (len(dup), ruins))
    bm.to_mesh(me); bm.free(); me.validate(); me.update()


def etapa_leve():
    faces = int(ARGS[1]) if len(ARGS) > 1 else 9000
    bpy.ops.wm.open_mainfile(filepath=os.path.join(DADOS, "corpo_alto.blend"))
    alto = bpy.data.objects["Corpo_Alto"]
    t = time.time()
    leve = alto.copy(); leve.data = alto.data.copy(); leve.name = leve.data.name = "Corpo_Leve"
    bpy.context.collection.objects.link(leve)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = leve
    leve.select_set(True)
    # 1) voxel: malha fechada e limpa (o QuadriFlow precisa de malha "manifold")
    leve.data.remesh_voxel_size = 0.004
    leve.data.use_remesh_preserve_volume = True
    bpy.ops.object.voxel_remesh()
    print("EAW voxel: %d faces em %.1fs" % (len(leve.data.polygons), time.time() - t))
    limpar_manifold(leve)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=0.0001)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.mesh.select_all(action='DESELECT')
    bpy.ops.mesh.select_non_manifold()
    bpy.ops.object.mode_set(mode='OBJECT')
    print("EAW nao-manifold no editor:", sum(v.select for v in leve.data.vertices), "valido:", not leve.data.validate(verbose=True))
    t = time.time()
    # 2) QuadriFlow: quads com fluxo de bordas regular
    # 2) reduz por colapso, regiao por regiao (o QuadriFlow do Blender 5.3 recusa esta malha mesmo limpa).
    # A pele que aparece (cabeca/pescoco e maos) fica com mais triangulos; o resto vai para baixo da farda.
    escala = faces / 10000.0
    for nome, alvo in (("cabeca", 6000), ("maos", 4000), ("corpo", 10000)):
        reduzir_regiao(leve, nome, int(alvo * escala))
    print("EAW reducao em %.1fs" % (time.time() - t))
    limpar_lascas(leve)
    # 3) cola a superficie de volta no alto (o quadriflow alisa um pouco)
    m = leve.modifiers.new("cola", 'SHRINKWRAP')
    m.target = alto; m.wrap_method = 'NEAREST_SURFACEPOINT'
    bpy.ops.object.modifier_apply(modifier="cola")
    bpy.ops.object.shade_smooth()
    separar_dedos(leve)
    abrir_olhos(leve)
    leve.data.calc_loop_triangles()
    print("EAW leve: %d verts, %d faces, %d triangulos" % (len(leve.data.vertices), len(leve.data.polygons), len(leve.data.loop_triangles)))
    bpy.data.objects.remove(alto)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(DADOS, "corpo_leve.blend"))


# Partes do corpo para a UV: segmentos dos ossos do SK_Soldado em repouso (lado esquerdo; o direito é o espelho em X).
# (parte, a, b, eixo do corte, direção oposta ao corte)
PARTES = [
    ("tronco", (0, 0.0, 0.998), (0, 0.043, 1.471)),
    ("tronco", (0.061, 0.036, 1.438), (0.188, 0.062, 1.436)),   # clavícula
    ("cabeca", (0, 0.035, 1.498), (0, 0.003, 1.797)),
    ("braco", (0.188, 0.062, 1.436), (0.738, 0.062, 1.436)),
    ("mao", (0.738, 0.062, 1.436), (1.0, 0.07, 1.435)),
    ("perna", (0.091, 0.001, 0.931), (0.091, 0.026, 0.105)),
    ("pe", (0.091, 0.026, 0.105), (0.094, -0.213, 0.031)),
]
# densidade de textura relativa por parte (o rosto e as mãos aparecem mais)
DENSIDADE = {"cabeca": 2.2, "mao": 1.6, "tronco": 1.0, "braco": 1.0, "perna": 0.8, "pe": 0.6}


def _dist_seg(p, a, b):
    a = np.asarray(a); b = np.asarray(b)
    ab = b - a
    t = np.clip(((p - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)


def parte_de(pts):
    """Nome da parte (com _e/_d) mais próxima para cada ponto."""
    nomes, dists = [], []
    for nome, a, b in PARTES:
        for lado, sx in (("_e", 1), ("_d", -1)):
            if a[0] == 0 and b[0] == 0 and lado == "_d":
                continue
            aa = (a[0] * sx, a[1], a[2]); bb = (b[0] * sx, b[1], b[2])
            nomes.append(nome + ("" if a[0] == 0 and b[0] == 0 else lado))
            dists.append(_dist_seg(pts, aa, bb))
    return np.array(nomes)[np.argmin(np.vstack(dists), axis=0)]


def angulo_corte(nome, p):
    """Ângulo em volta do eixo da parte, com o corte (costura) em ±pi."""
    lado = -1.0 if nome.endswith("_d") else 1.0
    base = nome.split("_")[0]
    if base in ("tronco", "cabeca"):          # corte nas costas (+Y)
        return math.atan2(p[0], -p[1])
    if base == "braco":                       # corte embaixo do braço (-Z)
        return math.atan2(p[1] - 0.07, p[2] - 1.436)
    if base == "mao":                         # corte na lateral do dedo mínimo (+Y)
        return math.atan2(p[2] - 1.435, -(p[1] - 0.07))
    if base == "perna":                       # corte no lado de dentro (para x=0)
        return math.atan2(p[1] - 0.01, lado * p[0] - 0.091)
    if base == "pe":                          # corte no lado de dentro
        return math.atan2(p[2] - 0.05, lado * p[0] - 0.093)
    return 0.0


def uv_por_partes(ob):
    import bmesh
    me = ob.data
    bm = bmesh.new(); bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    cen = np.array([tuple(f.calc_center_median()) for f in bm.faces])
    parte = parte_de(cen)
    parte = np.array([("tronco" if p.startswith("tronco") else p) for p in parte])   # clavícula faz parte do tronco
    # limpa a borda entre partes (faces soltas viram ilhas de 1 face): voto dos vizinhos, 3 passes
    for _ in range(3):
        nova = parte.copy()
        for f in bm.faces:
            viz = [parte[g.index] for e in f.edges for g in e.link_faces if g is not f]
            if viz:
                maior = max(set(viz), key=viz.count)
                if viz.count(maior) > len(viz) / 2 and maior != parte[f.index]:
                    nova[f.index] = maior
        parte = nova
    for e in bm.edges:
        e.seam = False
        fs = e.link_faces
        if len(fs) != 2:
            continue
        p1, p2 = parte[fs[0].index], parte[fs[1].index]
        if p1 != p2:
            e.seam = True
            continue
        c1, c2 = cen[fs[0].index], cen[fs[1].index]
        if p1 in ("tronco", "cabeca"):
            # costura no meio das costas, subindo pela nuca e passando por cima do crânio
            # (se parasse no topo, o "polo" do crânio explodia na UV)
            if (c1[0] > 0) != (c2[0] > 0) and (c1[1] + c2[1]) / 2 > -0.03:
                e.seam = True
            continue
        # costura entre as faces que ficam de um lado e do outro da linha de corte (perto de ±pi)
        a1 = angulo_corte(p1, c1); a2 = angulo_corte(p1, c2)
        if abs(a1) > math.pi / 2 and abs(a2) > math.pi / 2 and (a1 > 0) != (a2 > 0):
            e.seam = True
    # triângulo cercado de costuras vira ilha de 1 face (mancha no bake): religa ao vizinho da mesma parte
    for _ in range(3):
        n = 0
        for f in bm.faces:
            if sum(e.seam for e in f.edges) < 3:
                continue
            cand = [e for e in f.edges if e.seam and len(e.link_faces) == 2]
            mesma = [e for e in cand if parte[e.link_faces[0].index] == parte[e.link_faces[1].index]]
            e = max(mesma or cand, key=lambda x: x.calc_length(), default=None)
            if e is not None:
                e.seam = False; n += 1
        if n == 0:
            break
    bm.to_mesh(me); bm.free()
    cont = {}
    for p in parte:
        cont[p] = cont.get(p, 0) + 1
    print("EAW partes UV:", cont)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.unwrap(method='ANGLE_BASED', margin=0.003)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')
    # mais resolução para rosto e mãos: escala cada ilha pela densidade da parte
    uv = me.uv_layers.active.data
    for i, poly in enumerate(me.polygons):
        k = DENSIDADE[parte[i].split("_")[0]]
        for l in poly.loop_indices:
            uv[l].uv *= k
    encolher_ilhas_pequenas(me)


def empacotar_uv(ob):
    """Empacota as ilhas em 0..1. No Blender 5.3, logo depois do unwrap no mesmo processo, o empacotamento
    deixava ~60% da textura vazia; por isso a etapa salva e reabre o arquivo antes de chamar isto."""
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.context.scene.tool_settings.use_uv_select_sync = True
    r = bpy.ops.uv.pack_islands(udim_source='CLOSEST_UDIM', rotate=True, scale=True, margin=0.004, shape_method='CONCAVE')
    bpy.ops.object.mode_set(mode='OBJECT')
    d = ob.data.uv_layers.active.data
    xs = [x.uv.x for x in d]; ys = [x.uv.y for x in d]
    print("EAW empacotamento", r, "uv x %.3f..%.3f y %.3f..%.3f" % (min(xs), max(xs), min(ys), max(ys)))


def ilhas_uv(me):
    """Lista de ilhas (listas de índices de polígonos) pela continuidade da UV."""
    import bmesh
    bm = bmesh.new(); bm.from_mesh(me)
    lay = bm.loops.layers.uv.active
    par = list(range(len(bm.faces)))
    def raiz(x):
        while par[x] != x:
            par[x] = par[par[x]]; x = par[x]
        return x
    for e in bm.edges:
        if len(e.link_faces) != 2:
            continue
        f1, f2 = e.link_faces
        u1 = {l.vert: l[lay].uv.copy() for l in f1.loops}
        u2 = {l.vert: l[lay].uv.copy() for l in f2.loops}
        if all((u1[v] - u2[v]).length < 1e-6 for v in e.verts):
            a, b = raiz(f1.index), raiz(f2.index)
            if a != b:
                par[a] = b
    grupos = {}
    for f in bm.faces:
        grupos.setdefault(raiz(f.index), []).append(f.index)
    bm.free()
    return list(grupos.values())


def encolher_ilhas_pequenas(me, min_faces=12):
    """Ilhas de poucas faces (lascas) podem sair compridas e atrapalhar o empacotamento: vira um pontinho."""
    uv = me.uv_layers.active.data
    n = 0
    for ilha in ilhas_uv(me):
        if len(ilha) >= min_faces:
            continue
        loops = [l for i in ilha for l in me.polygons[i].loop_indices]
        cx = sum(uv[l].uv.x for l in loops) / len(loops); cy = sum(uv[l].uv.y for l in loops) / len(loops)
        larg = max(max(abs(uv[l].uv.x - cx), abs(uv[l].uv.y - cy)) for l in loops) or 1.0
        k = min(1.0, 0.002 / larg)
        for l in loops:
            uv[l].uv.x = cx + (uv[l].uv.x - cx) * k
            uv[l].uv.y = cy + (uv[l].uv.y - cy) * k
        n += 1
    print("EAW ilhas pequenas encolhidas: %d" % n)


def etapa_bake():
    """UV automática no Corpo_Leve + normal map (tangente) assado do Corpo_Alto -> dados/T_Corpo_N.png."""
    res = int(ARGS[1]) if len(ARGS) > 1 else 2048
    arq = os.path.join(DADOS, "corpo_leve.blend")
    bpy.ops.wm.open_mainfile(filepath=arq)
    leve = bpy.data.objects["Corpo_Leve"]
    t = time.time()
    # UV: cortes por parte do corpo + unwrap; salva e reabre antes de empacotar (ver empacotar_uv)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = leve
    leve.select_set(True)
    while leve.data.uv_layers:
        leve.data.uv_layers.remove(leve.data.uv_layers[0])
    leve.data.uv_layers.new(name="UVMap")
    uv_por_partes(leve)
    bpy.ops.wm.save_as_mainfile(filepath=arq)
    bpy.ops.wm.open_mainfile(filepath=arq)
    leve = bpy.data.objects["Corpo_Leve"]
    empacotar_uv(leve)
    print("EAW UV em %.1fs" % (time.time() - t))
    with bpy.data.libraries.load(os.path.join(DADOS, "corpo_alto.blend"), link=False) as (src, dst):
        dst.objects = ["Corpo_Alto"]
    alto = dst.objects[0]
    bpy.context.scene.collection.objects.link(alto)
    mover_dedos(alto)   # o alto não é cortado, mas os dedos vão para o mesmo lugar dos dedos do leve
    # material com a imagem de destino
    img = bpy.data.images.new("T_Corpo_N", res, res, alpha=False, float_buffer=False)
    img.colorspace_settings.name = 'Non-Color'
    mat = bpy.data.materials.new("M_Corpo_Pele")
    mat.use_nodes = True
    nt = mat.node_tree
    no = nt.nodes.new("ShaderNodeTexImage"); no.image = img
    nt.nodes.active = no
    leve.data.materials.clear(); leve.data.materials.append(mat)
    # bake
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'CPU'
    sc.cycles.samples = 1
    sc.render.bake.use_selected_to_active = True
    sc.render.bake.cage_extrusion = 0.012
    sc.render.bake.max_ray_distance = 0.03
    sc.render.bake.margin = 8
    sc.render.bake.normal_space = 'TANGENT'
    alto.select_set(True); leve.select_set(True)
    bpy.context.view_layer.objects.active = leve
    t = time.time()
    bpy.ops.object.bake(type='NORMAL')
    print("EAW bake em %.1fs" % (time.time() - t))
    # Raio que errou (entre dedos colados, axila, entre os dedos do pé) sai com inclinação impossível para pele:
    # normal com Z < 0,55 vira normal lisa. Ilhas pequenas da borda também.
    px = np.empty(res * res * 4, dtype=np.float32); img.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    nz = px[:, 2] * 2 - 1
    ruim = nz < 0.55
    px[ruim, 0] = 0.5; px[ruim, 1] = 0.5; px[ruim, 2] = 1.0
    img.pixels.foreach_set(px.ravel())
    print("EAW bake: %d pixels corrigidos (%.2f%%)" % (ruim.sum(), 100.0 * ruim.sum() / len(px)))
    img.filepath_raw = os.path.join(DADOS, "T_Corpo_N.png")
    img.file_format = 'PNG'
    img.save()
    bpy.data.objects.remove(alto)
    img.filepath = img.filepath_raw
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(DADOS, "corpo_leve.blend"))


# ---------------------------------------------------------------- pele e olho
# Pontos do rosto medidos no Corpo_Leve (2026-11-28)
ROSTO = {
    "nariz": (0.0, -0.140, 1.640), "boca_z": 1.605, "labios_z": (1.594, 1.619), "labios_x": 0.025,
    "olho": (0.0325, -0.100, 1.678), "sobrancelha_z": 1.703, "orelha": (0.099, 0.025, 1.686),
    "queixo": (0.0, -0.114, 1.570), "testa_cabelo_z": 1.752, "topo_z": 1.805,
}
PELE_BASE = np.array([0.80, 0.63, 0.53])      # sRGB, pele clara/morena média (soldado europeu)
CABELO = np.array([0.16, 0.11, 0.08])          # castanho escuro, cortado curto
LABIO = np.array([0.66, 0.40, 0.37])


def _ruido(p, escala, n=12, semente=1):
    """Ruído suave 3D barato (soma de ondas em direções aleatórias), média 0, ~[-1, 1]."""
    rng = np.random.default_rng(semente)
    acc = np.zeros(len(p))
    for _ in range(n):
        d = rng.normal(size=3); d /= np.linalg.norm(d)
        f = (1.0 / escala) * rng.uniform(0.6, 1.6) * 2 * np.pi
        acc += np.sin(p @ d * f + rng.uniform(0, 2 * np.pi))
    return acc / np.sqrt(n / 2)


def _elipse(p, c, r):
    """1 no centro, 0 fora: falloff suave de um elipsoide (c, r em metros)."""
    d = np.sqrt((((p - np.array(c)) / np.array(r)) ** 2).sum(1))
    return 1.0 - _suave(d)


def assar_imagem(ob, nome, tipo, res, alto=None, float_buf=False, amostras=1):
    """Assa um mapa no Corpo_Leve: 'POS' (posição no objeto, por emissão) ou 'AO' (oclusão, do alto)."""
    img = bpy.data.images.new(nome, res, res, alpha=False, float_buffer=float_buf)
    img.colorspace_settings.name = 'Non-Color'
    mat = bpy.data.materials.new("M_tmp_" + nome)
    nt = mat.node_tree
    # (apagar todos os nós e criar de novo faz o bake dizer "No active image found" no Blender 5.3)
    out = next(n for n in nt.nodes if n.bl_idname == "ShaderNodeOutputMaterial")
    if tipo == 'POS':
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        em = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(geo.outputs["Position"], em.inputs["Color"])
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    else:
        bs = nt.nodes.new("ShaderNodeBsdfDiffuse")
        nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
    tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = img
    for nn in nt.nodes:
        nn.select = False
    tex.select = True; nt.nodes.active = tex
    antigos = list(ob.data.materials)
    ob.data.materials.clear(); ob.data.materials.append(mat)
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = amostras
    sc.render.bake.margin = 8
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    if tipo == 'AO':
        sc.render.bake.use_selected_to_active = True
        sc.render.bake.cage_extrusion = 0.012; sc.render.bake.max_ray_distance = 0.03
        alto.select_set(True)
        bpy.context.view_layer.objects.active = ob
        sc.world.light_settings.distance = 0.05
        bpy.ops.object.bake(type='AO')
    else:
        sc.render.bake.use_selected_to_active = False
        bpy.ops.object.bake(type='EMIT')
    ob.data.materials.clear()
    for m in antigos:
        ob.data.materials.append(m)
    px = np.empty(res * res * 4, dtype=np.float32); img.pixels.foreach_get(px)
    return px.reshape(res, res, 4)


def etapa_pele():
    """Texturas da pele (cor, ORM) a partir da posição de cada texel + oclusão do alto; textura do olho.
    -> dados/T_Corpo_C.png, T_Corpo_ORM.png, T_Olho_C.png; material M_Corpo_Pele montado no corpo_leve.blend."""
    res = int(ARGS[1]) if len(ARGS) > 1 else 2048
    arq = os.path.join(DADOS, "corpo_leve.blend")
    bpy.ops.wm.open_mainfile(filepath=arq)
    leve = bpy.data.objects["Corpo_Leve"]
    if bpy.context.scene.world is None:
        bpy.context.scene.world = bpy.data.worlds.new("Mundo")
    t = time.time()
    # posição antes de trazer o alto (com o alto na cena o bake por emissão diz "No active image found")
    pos = assar_imagem(leve, "POS", 'POS', res, float_buf=True)
    with bpy.data.libraries.load(os.path.join(DADOS, "corpo_alto.blend"), link=False) as (src, dst):
        dst.objects = ["Corpo_Alto"]
    alto = dst.objects[0]
    bpy.context.scene.collection.objects.link(alto)
    mover_dedos(alto)
    ao = assar_imagem(leve, "AO", 'AO', res, alto=alto, amostras=48)
    print("EAW pele: posição e AO assados em %.1fs" % (time.time() - t))
    bpy.data.objects.remove(alto)
    valido = np.abs(pos[..., :3]).sum(-1) > 1e-6     # texel fora das ilhas fica (0,0,0)
    P = pos[..., :3].reshape(-1, 3).astype(np.float64)
    ax = np.abs(P[:, 0])
    # --- cor
    cor = np.tile(PELE_BASE, (len(P), 1))
    var = 0.035 * _ruido(P, 0.12, semente=1) + 0.02 * _ruido(P, 0.03, semente=2) + 0.012 * _ruido(P, 0.004, n=16, semente=3)
    cor *= (1.0 + var)[:, None]
    # vermelhidão: nariz, bochechas, orelhas, nós dos dedos, cotovelos, joelhos
    PS = P.copy(); PS[:, 0] = ax                      # simétrico
    R = ROSTO
    verm = (0.55 * _elipse(PS, (0.0, -0.13, 1.638), (0.018, 0.03, 0.02))
            + 0.40 * _elipse(PS, (0.045, -0.10, 1.645), (0.025, 0.04, 0.022))
            + 0.55 * _elipse(PS, R["orelha"], (0.02, 0.03, 0.035))
            + 0.45 * _elipse(PS, (0.90, 0.07, 1.445), (0.06, 0.05, 0.012)) * (PS[:, 2] > 1.43)
            + 0.30 * _elipse(PS, (0.461, 0.11, 1.436), (0.03, 0.03, 0.04))
            + 0.30 * _elipse(PS, (0.094, -0.05, 0.525), (0.05, 0.03, 0.05)))
    verm = np.clip(verm, 0, 1) * (0.7 + 0.3 * _ruido(P, 0.02, semente=4))
    cor = cor * (1 - 0.18 * verm[:, None]) + np.array([0.78, 0.42, 0.38]) * 0.18 * verm[:, None]
    # lábios
    lab = _elipse(PS, (0.0, -0.12, (R["labios_z"][0] + R["labios_z"][1]) / 2), (R["labios_x"], 0.02, 0.0125))
    cor = cor * (1 - 0.75 * lab[:, None]) + LABIO * 0.75 * lab[:, None]
    # olheiras (leve, arroxeado) e barba feita (sombra azulada no queixo/maxilar/buço)
    olh = _elipse(PS, (R["olho"][0], -0.10, R["olho"][2] - 0.012), (0.018, 0.02, 0.008))
    cor *= (1 - 0.10 * olh[:, None] * np.array([1.0, 1.25, 0.9]))
    barba = (_elipse(PS, (0.0, -0.07, 1.585), (0.075, 0.08, 0.04)) + _elipse(PS, (0.0, -0.125, 1.623), (0.022, 0.02, 0.006)))
    barba = np.clip(barba, 0, 1) * (P[:, 2] < 1.64) * (1 - lab)
    barba *= 0.75 + 0.25 * _ruido(P, 0.002, n=16, semente=5)
    cor *= (1 - 0.16 * barba[:, None] * np.array([1.0, 0.95, 0.85]))
    # cabelo curto (rente): linha do cabelo alta na frente, acima das orelhas, baixa na nuca
    c = np.array([0.0, -0.005, 1.70])
    d = P - c
    rh = np.maximum(np.sqrt(d[:, 0] ** 2 + d[:, 1] ** 2), 1e-6)
    frente = np.clip(-d[:, 1] / rh, 0, 1); tras = np.clip(d[:, 1] / rh, 0, 1)
    linha = 1.712 + (R["testa_cabelo_z"] - 1.712) * frente ** 1.5 - 0.07 * tras ** 1.2
    linha += 0.0018 * _ruido(P, 0.015, semente=8)                       # borda levemente irregular (não é touca)
    cab = _suave((P[:, 2] - linha) / 0.012) * (P[:, 2] > 1.55) * (ax < 0.13)
    # costeletas: descem na frente da orelha
    cost = _elipse(PS, (R["orelha"][0] - 0.012, R["orelha"][1] - 0.035, 1.69), (0.012, 0.012, 0.028))
    cab = np.maximum(cab, 0.8 * cost * (PS[:, 0] > 0.07))
    cab *= 1 - _elipse(PS, R["orelha"], (0.012, 0.025, 0.03))          # orelha sem cabelo
    # rente: o couro aparece entre os fios (cobertura ~55-80%)
    # granulado por texel (ondas finas davam um padrão de rede / moiré)
    grao = np.random.default_rng(6).random(len(P))
    fios = np.clip(0.62 + 0.30 * grao + 0.08 * _ruido(P, 0.02, semente=9), 0.3, 0.95)
    k_cab = (cab * fios)[:, None]
    cor = cor * (1 - k_cab) + CABELO * k_cab
    # sobrancelhas: faixa contínua em arco, grossa perto do nariz e afinando para fora
    so = np.zeros(len(P))
    for k in range(24):
        f = k / 23.0
        xk = 0.013 + 0.040 * f
        zk = R["sobrancelha_z"] - 0.002 + 0.006 * np.sin(np.pi * min(1.0, f * 1.25)) - 0.004 * f
        esp = 0.0060 * (1 - 0.50 * f)
        so = np.maximum(so, _elipse(PS, (xk, -0.11, zk), (0.0055, 0.03, esp)))
    so *= (PS[:, 1] < -0.09) * np.clip(0.80 + 0.25 * np.random.default_rng(10).random(len(P)), 0, 1)
    cor = cor * (1 - 0.85 * so[:, None]) + CABELO * 0.85 * so[:, None]
    # oclusão (do alto) escurece dobras e cavidades
    A = ao[..., 0].reshape(-1)
    A = np.where(valido.reshape(-1), A, 1.0)
    cor *= (0.55 + 0.45 * A)[:, None]
    cor = np.clip(cor, 0, 1)
    # --- ORM: R = oclusão, G = aspereza, B = metal (0)
    rough = 0.52 + 0.05 * _ruido(P, 0.05, semente=7)
    rough -= 0.10 * _elipse(PS, (0.0, -0.13, 1.64), (0.02, 0.03, 0.02))     # nariz mais oleoso
    rough -= 0.08 * _elipse(PS, (0.0, -0.11, 1.73), (0.05, 0.03, 0.025))    # testa
    rough -= 0.12 * lab
    rough = rough * (1 - cab) + 0.75 * cab
    orm = np.stack([A, np.clip(rough, 0.2, 0.95), np.zeros(len(P))], 1)
    salvar_png(cor.reshape(res, res, 3), os.path.join(DADOS, "T_Corpo_C.png"))
    salvar_png(orm.reshape(res, res, 3), os.path.join(DADOS, "T_Corpo_ORM.png"))
    gerar_textura_olho(os.path.join(DADOS, "T_Olho_C.png"))
    montar_material_pele(leve)
    bpy.ops.wm.save_as_mainfile(filepath=arq)
    print("EAW pele: T_Corpo_C, T_Corpo_ORM, T_Olho_C salvos; M_Corpo_Pele montado")


def gerar_textura_olho(arq, res=512):
    """Globo (UV da esfera do Blender: u em volta, v de polo a polo). A esfera é girada para o polo de cima (v=1)
    olhar para a frente. Íris ~12 mm, pupila ~4 mm, anel escuro na borda da íris, esclera com leve tom."""
    v = np.linspace(0, 1, res)[:, None] * np.ones((1, res))
    u = np.ones((res, 1)) * np.linspace(0, 1, res)[None, :]
    lat = (v - 0.5) * 180.0                     # 90 = frente
    ang = 90.0 - lat                            # ângulo a partir do centro da pupila (graus)
    rng = np.random.default_rng(3)
    cor = np.ones((res, res, 3)) * np.array([0.93, 0.91, 0.88])
    # veias leves para o fundo
    veia = sum(np.sin(u * 2 * np.pi * k + rng.uniform(0, 6)) for k in (7, 13, 23)) / 3
    cor *= (1 - 0.06 * np.clip((ang - 35) / 50, 0, 1) * (0.5 + 0.5 * veia))[..., None]
    cor[..., 0] += 0.03 * np.clip((ang - 40) / 50, 0, 1)
    IRIS, PUP = 30.5, 10.0
    raios = 0.5 + 0.5 * sum(np.sin(u * 2 * np.pi * k + rng.uniform(0, 6)) for k in (31, 47, 73, 101)) / 4
    t = np.clip((ang - PUP) / (IRIS - PUP), 0, 1)
    iris = np.array([0.36, 0.24, 0.13])[None, None, :] * (0.75 + 0.5 * raios[..., None]) * (1.15 - 0.35 * t[..., None])
    dentro = (ang < IRIS)[..., None]
    cor = np.where(dentro, iris, cor)
    anel = np.exp(-((ang - IRIS + 1.0) / 1.6) ** 2)[..., None]
    cor = cor * (1 - 0.6 * anel)
    cor = np.where((ang < PUP)[..., None], np.array([0.02, 0.02, 0.02]), cor)
    salvar_png(cor, arq)


def salvar_png(arr, arq):
    """arr: (linhas, colunas, 3) em 0..1, linha 0 = embaixo (como os pixels do Blender)."""
    h, w = arr.shape[:2]
    im = bpy.data.images.new("tmp_salvar", w, h, alpha=True)
    px = np.ones((h, w, 4), dtype=np.float32); px[..., :3] = np.clip(arr, 0, 1)
    im.pixels.foreach_set(px.ravel())
    im.filepath_raw = arq; im.file_format = 'PNG'; im.save()
    bpy.data.images.remove(im)


def _img(nome, arq, cor=True):
    im = bpy.data.images.get(nome) or bpy.data.images.load(arq, check_existing=True)
    im.name = nome
    im.colorspace_settings.name = 'sRGB' if cor else 'Non-Color'
    return im


def montar_material_pele(ob):
    mat = bpy.data.materials.get("M_Corpo_Pele") or bpy.data.materials.new("M_Corpo_Pele")
    mat.use_nodes = True
    nt = mat.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
    c = nt.nodes.new("ShaderNodeTexImage"); c.image = _img("T_Corpo_C", os.path.join(DADOS, "T_Corpo_C.png"))
    n = nt.nodes.new("ShaderNodeTexImage"); n.image = _img("T_Corpo_N", os.path.join(DADOS, "T_Corpo_N.png"), False)
    r = nt.nodes.new("ShaderNodeTexImage"); r.image = _img("T_Corpo_ORM", os.path.join(DADOS, "T_Corpo_ORM.png"), False)
    nm = nt.nodes.new("ShaderNodeNormalMap")
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(c.outputs["Color"], bs.inputs["Base Color"])
    nt.links.new(n.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bs.inputs["Normal"])
    nt.links.new(r.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bs.inputs["Roughness"])
    bs.inputs["Subsurface Weight"].default_value = 0.15
    bs.inputs["Subsurface Radius"].default_value = (1.0, 0.35, 0.2)
    nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
    mat.diffuse_color = tuple(PELE_BASE) + (1,)
    ob.data.materials.clear(); ob.data.materials.append(mat)


def material_olho():
    mat = bpy.data.materials.get("M_Olho") or bpy.data.materials.new("M_Olho")
    mat.use_nodes = True
    nt = mat.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
    c = nt.nodes.new("ShaderNodeTexImage"); c.image = _img("T_Olho_C", os.path.join(DADOS, "T_Olho_C.png"))
    nt.links.new(c.outputs["Color"], bs.inputs["Base Color"])
    bs.inputs["Roughness"].default_value = 0.08
    nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
    mat.diffuse_color = (0.92, 0.9, 0.88, 1)
    return mat


ACOES_TESTE = ["AS_Sabre_Guarda", "AS_Sabre_Corte_Dir", "AS_Sabre_DeCima", "AS_Sabre_Correndo",
               "AS_Mosquete_Recarga", "AS_Mosquete_Mira", "AS_Agachado_Frente", "AS_Mosquete_Estocada"]


def etapa_pesos():
    """Roda COM o Soldado.blend aberto (não salva o Soldado.blend):
      blender -b Modelos/Soldado.blend --python Modelos/corpo/preparar_corpo.py -- pesos
    Copia os pesos do corpo antigo (Alpha_Surface + Alpha_Joints) para o Corpo_Leve pelo ponto mais próximo,
    suaviza, limita a 4 ossos por vértice -> dados/corpo_pesos.blend; e renderiza poses de teste."""
    arm = bpy.data.objects["SK_Soldado"]
    arm.data.pose_position = 'REST'
    bpy.context.view_layer.update()
    with bpy.data.libraries.load(os.path.join(DADOS, "corpo_leve.blend"), link=False) as (src, dst):
        dst.objects = ["Corpo_Leve"]
    leve = dst.objects[0]
    bpy.context.scene.collection.objects.link(leve)
    # fonte: cópia do corpo antigo (superfície + juntas) numa malha só, em repouso
    fontes = []
    for n in ("Alpha_Surface", "Alpha_Joints"):
        o = bpy.data.objects[n]
        c = o.copy(); c.data = o.data.copy(); c.modifiers.clear(); c.parent = None
        c.matrix_world = o.matrix_world.copy()
        bpy.context.scene.collection.objects.link(c)
        fontes.append(c)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    for c in fontes:
        c.select_set(True)
    bpy.context.view_layer.objects.active = fontes[0]
    bpy.ops.object.join()
    fonte = fontes[0]; fonte.name = "Fonte_Pesos"
    # grupos de destino = ossos que deformam
    leve.vertex_groups.clear()
    for b in arm.data.bones:
        if b.use_deform:
            leve.vertex_groups.new(name=b.name)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = leve; leve.select_set(True)
    dt = leve.modifiers.new("pesos", 'DATA_TRANSFER')
    dt.object = fonte
    dt.use_vert_data = True
    dt.data_types_verts = {'VGROUP_WEIGHTS'}
    dt.vert_mapping = 'POLYINTERP_NEAREST'
    dt.layers_vgroup_select_src = 'ALL'
    dt.layers_vgroup_select_dst = 'NAME'
    bpy.ops.object.modifier_apply(modifier="pesos")
    bpy.data.objects.remove(fonte)
    if "calor" in ARGS:
        pesos_calor(arm, leve)
        for o in bpy.context.view_layer.objects:
            o.select_set(False)
        bpy.context.view_layer.objects.active = leve; leve.select_set(True)
    # suaviza (a malha nova é mais densa no rosto e nas mãos), 4 ossos por vértice, soma 1
    bpy.ops.object.mode_set(mode='WEIGHT_PAINT')
    bpy.ops.object.vertex_group_smooth(group_select_mode='ALL', factor=0.5, repeat=3, expand=0.0)
    bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
    bpy.ops.object.vertex_group_clean(group_select_mode='ALL', limit=0.01)
    bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    sem = sum(1 for v in leve.data.vertices if not v.groups)
    usados = sorted({leve.vertex_groups[g.group].name for v in leve.data.vertices for g in v.groups})
    print("EAW pesos: %d vértices sem peso, %d ossos usados" % (sem, len(usados)))
    criar_olhos(arm, leve)
    # liga ao esqueleto
    leve.parent = arm
    leve.matrix_parent_inverse = arm.matrix_world.inverted()
    m = leve.modifiers.new("Armature", 'ARMATURE'); m.object = arm
    bpy.data.libraries.write(os.path.join(DADOS, "corpo_pesos.blend"), {leve}, fake_user=True)
    print("EAW salvo dados/corpo_pesos.blend")
    renderizar_poses(arm, leve)
    renderizar_mao_fechada(arm, leve)


def renderizar_mao_fechada(arm, corpo):
    """Dobra os 3 ossos de cada dedo (e o polegar) e renderiza a mão esquerda e o rosto de perto."""
    sc = bpy.context.scene
    arm.animation_data.action = None
    arm.data.pose_position = 'POSE'
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    for lado, s in (("l", 1.0), ("r", -1.0)):
        for dedo, ang in (("index", 75), ("middle", 80), ("ring", 80), ("pinky", 80), ("thumb", 35)):
            for k in ("01", "02", "03"):
                pb = arm.pose.bones.get("%s_%s_%s" % (dedo, k, lado))
                if pb is None:
                    continue
                # dobra em volta do eixo Y do mundo (dedo para +X na mão esquerda, ponta desce)
                eixo = Vector((0, 1, 0)) if dedo != "thumb" else Vector((0.6, 0.8, 0)).normalized()
                eixo = Vector((eixo.x, eixo.y * s, eixo.z)) if s > 0 else Vector((-eixo.x, -eixo.y, eixo.z))
                R = Quaternion(eixo, math.radians(ang * (0.8 if k == "01" else 1.0))).to_matrix().to_4x4()
                M = pb.matrix.copy()
                h = M.translation.copy()
                T = Matrix.Translation(h)
                pb.matrix = T @ R @ Matrix.Translation(-h) @ M
                bpy.context.view_layer.update()
    for o in sc.objects:
        o.hide_render = o is not corpo
    sc.display.shading.color_type = 'MATERIAL'
    cam = sc.camera
    cam.data.type = 'PERSP'; cam.data.lens = 85
    for nome, loc, alvo in (("mao_fechada_cima", (0.83, 0.05, 1.85), (0.85, 0.06, 1.40)),
                            ("mao_fechada_frente", (0.84, -0.40, 1.42), (0.85, 0.06, 1.40)),
                            ("mao_fechada_baixo", (0.83, -0.05, 1.00), (0.85, 0.06, 1.40)),
                            ("rosto_olhos", (0.12, -0.55, 1.70), (0.0, -0.08, 1.68))):
        cam.location = loc
        cam.rotation_euler = (Vector(alvo) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(DADOS, "teste_%s.png" % nome)
        bpy.ops.render.render(write_still=True)
    print("EAW mão fechada e rosto renderizados")


def pesos_calor(arm, leve):
    """Pesos automáticos do Blender (difusão de calor) no corpo, braços e pernas; nas mãos (dedos colados)
    e nos pés ficam os pesos copiados do corpo antigo. Transição suave no pulso e no tornozelo."""
    def ler(ob):
        nomes = {g.index: g.name for g in ob.vertex_groups}
        out = {n: np.zeros(len(ob.data.vertices)) for n in nomes.values()}
        for v in ob.data.vertices:
            for g in v.groups:
                out[nomes[g.group]][v.index] = g.weight
        return out
    copiados = ler(leve)
    # no calor, dedos colados viram bagunça: dedos, arma e pontas ficam de fora
    fora = ("thumb", "index", "middle", "ring", "pinky", "weapon", "arma", "pistola", "vareta", "ball", "root")
    salvo = {b.name: b.use_deform for b in arm.data.bones}
    for b in arm.data.bones:
        if b.name.startswith(fora):
            b.use_deform = False
    leve.vertex_groups.clear()
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    leve.select_set(True); arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    # O calor do Blender falha em malhas pequenas com detalhe fino (frestas dos dedos, olhos): resolve em escala x10
    # (corpo e esqueleto juntos) e volta depois.
    arm.scale = (10, 10, 10); leve.scale = (10, 10, 10)
    bpy.context.view_layer.update()
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    leve.parent = None
    arm.scale = (1, 1, 1); leve.scale = (1, 1, 1)
    leve.matrix_world = Matrix.Identity(4)
    bpy.context.view_layer.update()
    for b in arm.data.bones:
        b.use_deform = salvo[b.name]
    for mod in [m for m in leve.modifiers if m.type == 'ARMATURE']:
        leve.modifiers.remove(mod)
    leve.parent = None
    calor = ler(leve)
    vazio = sum(1 for v in leve.data.vertices if not v.groups)
    print("EAW calor: %d grupos, %d vértices sem peso" % (len(calor), vazio))
    # mistura: mão/pé = copiado; resto = calor (onde o calor falhou, copiado)
    co = coords(leve)
    t_mao = np.clip((np.abs(co[:, 0]) - 0.70) / 0.05, 0, 1)   # pulso em 0,738
    t_pe = np.clip((0.16 - co[:, 2]) / 0.06, 0, 1)             # tornozelo em 0,105
    t = np.maximum(t_mao, t_pe)
    soma_calor = sum(calor.values()) if calor else np.zeros(len(co))
    t[soma_calor < 1e-4] = 1.0
    leve.vertex_groups.clear()
    n = len(co)
    for nome in sorted(set(copiados) | set(calor)):
        w = (1 - t) * calor.get(nome, np.zeros(n)) + t * copiados.get(nome, np.zeros(n))
        idx = np.nonzero(w > 1e-4)[0]
        if len(idx) == 0:
            continue
        g = leve.vertex_groups.new(name=nome)
        for i in idx:
            g.add([int(i)], float(w[i]), 'REPLACE')


def renderizar_poses(arm, corpo):
    sc = bpy.context.scene
    for o in sc.objects:
        o.hide_render = o is not corpo
    arm.data.pose_position = 'POSE'
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'SINGLE'
    sc.display.shading.single_color = (0.75, 0.62, 0.55)
    sc.render.resolution_x = 500; sc.render.resolution_y = 700
    sc.render.film_transparent = False
    cam = bpy.data.objects.new("cam_teste", bpy.data.cameras.new("cam_teste"))
    sc.collection.objects.link(cam); sc.camera = cam
    cam.data.lens = 50
    arquivos = []
    for nome in ACOES_TESTE:
        ac = bpy.data.actions.get(nome)
        if ac is None:
            continue
        arm.animation_data.action = ac
        if hasattr(arm.animation_data, "action_slot") and ac.slots:
            arm.animation_data.action_slot = ac.slots[0]
        f0, f1 = ac.frame_range
        sc.frame_set(int(f0 + (f1 - f0) * 0.5))
        raiz = arm.matrix_world @ arm.pose.bones["pelvis"].head
        cam.location = (raiz.x - 1.5, raiz.y - 2.0, 1.45)
        d = Vector((raiz.x, raiz.y, 1.1)) - cam.location
        cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
        fn = os.path.join(DADOS, "pose_%s.png" % nome)
        sc.render.filepath = fn
        bpy.ops.render.render(write_still=True)
        arquivos.append(fn)
    print("EAW poses:", len(arquivos))


def etapa_preview():
    qual = ARGS[1] if len(ARGS) > 1 else "leve"
    bpy.ops.wm.open_mainfile(filepath=os.path.join(DADOS, "corpo_%s.blend" % qual))
    ob = bpy.data.objects["Corpo_Leve" if qual == "leve" else "Corpo_Alto"]
    sc = bpy.context.scene
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'SINGLE'
    sc.display.shading.show_object_outline = False
    if qual == "leve":
        mod = ob.modifiers.new("fio", 'WIREFRAME'); mod.thickness = 0.0006; mod.use_replace = False
    sc.render.resolution_x = 900; sc.render.resolution_y = 1100
    if sc.world is None:
        sc.world = bpy.data.worlds.new("w")
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'
    def shot(fn, loc, rot, scl):
        cam.location = loc; cam.rotation_euler = rot; cam.data.ortho_scale = scl
        sc.render.filepath = os.path.join(DADOS, "preview_%s_%s.png" % (qual, fn)); bpy.ops.render.render(write_still=True)
    r90 = math.radians(90)
    shot("frente", (0, -5, 0.9), (r90, 0, 0), 2.0)
    shot("lado", (5, 0, 0.9), (r90, 0, r90), 2.0)
    shot("rosto", (0, -5, 1.66), (r90, 0, 0), 0.3)
    shot("rosto_lado", (5, 0, 1.66), (r90, 0, r90), 0.3)
    shot("mao", (0.78, -5, 1.45), (r90, 0, 0), 0.3)


{"alto": etapa_alto, "leve": etapa_leve, "bake": etapa_bake, "pele": etapa_pele, "pesos": etapa_pesos,
 "preview": etapa_preview}[ETAPA]()
