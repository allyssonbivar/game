"""
Leitor PSK / PSA (formato ActorX / umodel) com relatório HTML detalhado.

Uso:
    python psk_psa_report.py                      -> abre janela para escolher pasta ou arquivos
    python psk_psa_report.py <arquivo|pasta> ...  -> gera relatório
    Opções:  -o <pasta_saida>   --json   --no-open

PSK = malha esquelética (vértices, faces, materiais, esqueleto, pesos)
PSA = animações (ossos, sequências, keyframes)
Sem dependências externas (só Python padrão).
"""
import sys, os, struct, math, json, html, time, webbrowser, argparse
from collections import Counter, defaultdict

# ----------------------------------------------------------------------------
# Leitura de chunks
# ----------------------------------------------------------------------------

def read_chunks(data):
    """Retorna lista de (id, typeflag, datasize, datacount, offset_dados)."""
    chunks, off, n = [], 0, len(data)
    while off + 32 <= n:
        cid, tf, size, count = struct.unpack_from('<20s3i', data, off)
        cid = cid.split(b'\0', 1)[0].decode('latin-1', 'replace')
        start = off + 32
        total = size * count
        if size < 0 or count < 0 or start + total > n:
            chunks.append((cid, tf, size, count, start, 'TRUNCADO'))
            break
        chunks.append((cid, tf, size, count, start, None))
        off = start + total
    return chunks


def cstr(b):
    return b.split(b'\0', 1)[0].decode('latin-1', 'replace').strip()


def quat_angle_deg(a, b):
    """Ângulo (graus) entre dois quaternions (x,y,z,w)."""
    d = abs(a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3])
    na = math.sqrt(sum(x*x for x in a)) or 1.0
    nb = math.sqrt(sum(x*x for x in b)) or 1.0
    d = min(1.0, d / (na*nb))
    return math.degrees(2.0 * math.acos(d))


def dist(a, b):
    return math.sqrt((a[0]-b[0])**2 + (a[1]-b[1])**2 + (a[2]-b[2])**2)


# ----------------------------------------------------------------------------
# PSK
# ----------------------------------------------------------------------------

def parse_psk(path, data):
    chunks = read_chunks(data)
    r = {'tipo': 'PSK', 'arquivo': path, 'tamanho': len(data), 'avisos': [],
         'chunks': [{'id': c[0], 'flag': c[1], 'tam_item': c[2], 'qtd': c[3],
                     'status': c[5] or 'ok'} for c in chunks]}
    by = {c[0]: c for c in chunks}
    for c in chunks:
        if c[5]:
            r['avisos'].append(f'Chunk {c[0]} truncado (arquivo incompleto?)')

    head = by.get('ACTRHEAD')
    r['versao'] = head[1] if head else None
    if not head:
        r['avisos'].append('Sem cabeçalho ACTRHEAD — talvez não seja um PSK válido.')

    # Pontos
    pts = []
    if 'PNTS0000' in by:
        _, _, sz, cnt, o, _ = by['PNTS0000']
        pts = list(struct.iter_unpack('<3f', data[o:o+sz*cnt]))
    r['num_pontos'] = len(pts)
    if pts:
        mn = [min(p[i] for p in pts) for i in range(3)]
        mx = [max(p[i] for p in pts) for i in range(3)]
        r['bbox_min'], r['bbox_max'] = mn, mx
        r['dimensoes'] = [mx[i]-mn[i] for i in range(3)]
        r['centro'] = [(mx[i]+mn[i])/2 for i in range(3)]

    # Wedges (vértices com UV)
    wedges = []
    if 'VTXW0000' in by:
        _, _, sz, cnt, o, _ = by['VTXW0000']
        big = len(pts) > 65536
        for i in range(cnt):
            b = o + i*sz
            if big:
                pi, u, v, m = struct.unpack_from('<I2fB', data, b)
            else:
                pi, _, u, v, m = struct.unpack_from('<HH2fB', data, b)
            wedges.append((pi, u, v, m))
    r['num_wedges'] = len(wedges)
    if wedges:
        us = [w[1] for w in wedges]; vs = [w[2] for w in wedges]
        r['uv_min'] = [min(us), min(vs)]; r['uv_max'] = [max(us), max(vs)]
        bad = sum(1 for w in wedges if w[0] >= len(pts))
        if bad:
            r['avisos'].append(f'{bad} wedges apontam para pontos inexistentes.')
        fora = sum(1 for w in wedges if not (-0.001 <= w[1] <= 1.001 and -0.001 <= w[2] <= 1.001))
        r['uv_fora_0_1'] = fora

    # Faces
    faces = []
    fkey = 'FACE3200' if 'FACE3200' in by else ('FACE0000' if 'FACE0000' in by else None)
    if fkey:
        _, _, sz, cnt, o, _ = by[fkey]
        fmt = '<3IBBI' if fkey == 'FACE3200' else '<3HBBI'
        for i in range(cnt):
            w0, w1, w2, mat, aux, sm = struct.unpack_from(fmt, data, o + i*sz)
            faces.append((w0, w1, w2, mat, sm))
    r['num_faces'] = len(faces)
    r['formato_faces'] = fkey
    degen = 0
    smooth_groups = Counter()
    mat_faces = Counter()
    for f in faces:
        mat_faces[f[3]] += 1
        smooth_groups[f[4]] += 1
        if wedges and max(f[:3]) < len(wedges):
            a, b, c = (wedges[f[0]][0], wedges[f[1]][0], wedges[f[2]][0])
            if a == b or b == c or a == c:
                degen += 1
    r['faces_degeneradas'] = degen
    r['grupos_suavizacao'] = len(smooth_groups)

    # Área de superfície
    if faces and wedges and pts:
        area = 0.0
        for f in faces:
            try:
                p0, p1, p2 = (pts[wedges[f[k]][0]] for k in range(3))
            except IndexError:
                continue
            ux, uy, uz = p1[0]-p0[0], p1[1]-p0[1], p1[2]-p0[2]
            vx, vy, vz = p2[0]-p0[0], p2[1]-p0[1], p2[2]-p0[2]
            cx, cy, cz = uy*vz-uz*vy, uz*vx-ux*vz, ux*vy-uy*vx
            area += 0.5*math.sqrt(cx*cx+cy*cy+cz*cz)
        r['area_superficie'] = area

    # Materiais
    mats = []
    if 'MATT0000' in by:
        _, _, sz, cnt, o, _ = by['MATT0000']
        for i in range(cnt):
            name = cstr(data[o+i*sz:o+i*sz+64])
            tex, pflags, auxm, auxf, lodb, lods = struct.unpack_from('<iIiIii', data, o+i*sz+64)
            mats.append({'indice': i, 'nome': name, 'textura': tex, 'poly_flags': pflags,
                         'faces': mat_faces.get(i, 0)})
    r['materiais'] = mats
    sem_mat = [m for m in mat_faces if m >= len(mats)]
    if sem_mat:
        r['avisos'].append(f'Faces usam índices de material inexistentes: {sem_mat}')

    # Esqueleto
    bones = []
    if 'REFSKELT' in by:
        _, _, sz, cnt, o, _ = by['REFSKELT']
        for i in range(cnt):
            b = o + i*sz
            name = cstr(data[b:b+64])
            flags, nchild, parent = struct.unpack_from('<Iii', data, b+64)
            qx, qy, qz, qw, px, py, pz, length, sx, sy, sz_ = struct.unpack_from('<11f', data, b+76)
            bones.append({'indice': i, 'nome': name, 'pai': parent, 'filhos': nchild,
                          'pos': [px, py, pz], 'rot': [qx, qy, qz, qw]})
    # profundidade
    for b in bones:
        d, p, guard = 0, b, 0
        while p['indice'] != 0 and 0 <= p['pai'] < len(bones) and guard < 512:
            p = bones[p['pai']]; d += 1; guard += 1
        b['profundidade'] = d
        b['comprimento_osso'] = math.sqrt(sum(x*x for x in b['pos']))
    r['ossos'] = bones
    r['num_ossos'] = len(bones)
    r['profundidade_max'] = max((b['profundidade'] for b in bones), default=0)

    # Pesos (malha estática .pskx não tem esqueleto nem pesos)
    r['estatica'] = (len(bones) == 0 or path.lower().endswith('.pskx')) and not by.get('RAWWEIGHTS', (0, 0, 0, 0))[3]
    if 'RAWWEIGHTS' in by and not r['estatica']:
        _, _, sz, cnt, o, _ = by['RAWWEIGHTS']
        per_point = defaultdict(list)
        bone_infl = Counter()
        bone_wsum = defaultdict(float)
        for w, pi, bi in struct.iter_unpack('<fii', data[o:o+sz*cnt]):
            per_point[pi].append(w)
            bone_infl[bi] += 1
            bone_wsum[bi] += w
        r['num_pesos'] = cnt
        infl = Counter(len(v) for v in per_point.values())
        r['influencias_hist'] = dict(sorted(infl.items()))
        r['influencias_max'] = max(infl) if infl else 0
        r['influencias_media'] = (sum(k*v for k, v in infl.items()) / max(1, sum(infl.values())))
        r['pontos_sem_peso'] = sum(1 for i in range(len(pts)) if i not in per_point)
        r['pontos_peso_nao_normalizado'] = sum(1 for v in per_point.values() if abs(sum(v)-1.0) > 0.01)
        for b in bones:
            b['vertices_influenciados'] = bone_infl.get(b['indice'], 0)
            b['peso_total'] = bone_wsum.get(b['indice'], 0.0)
        r['ossos_sem_peso'] = sum(1 for b in bones if not b.get('vertices_influenciados'))
        if r['pontos_sem_peso']:
            r['avisos'].append(f"{r['pontos_sem_peso']} pontos sem nenhum peso de osso.")
        if r['influencias_max'] > 8:
            r['avisos'].append(f"Até {r['influencias_max']} ossos por vértice (UE suporta 8 por padrão, 12 com opção).")

    # Chunks extras
    extras = {}
    for c in chunks:
        if c[0].startswith('EXTRAUV'):
            extras.setdefault('canais_uv_extras', 0)
            extras['canais_uv_extras'] += 1
        elif c[0] == 'VTXNORMS':
            extras['normais'] = c[3]
        elif c[0] == 'VERTEXCOLOR':
            extras['cores_vertice'] = c[3]
        elif c[0] == 'MRPHINFO':
            mi = by['MRPHINFO']
            extras['morph_targets'] = [cstr(data[mi[4]+i*mi[2]:mi[4]+i*mi[2]+64]) for i in range(mi[3])]
    r['extras'] = extras
    r['canais_uv'] = 1 + extras.get('canais_uv_extras', 0)
    return r


# ----------------------------------------------------------------------------
# PSA
# ----------------------------------------------------------------------------

def parse_psa(path, data, detalhar=True):
    chunks = read_chunks(data)
    r = {'tipo': 'PSA', 'arquivo': path, 'tamanho': len(data), 'avisos': [],
         'chunks': [{'id': c[0], 'flag': c[1], 'tam_item': c[2], 'qtd': c[3],
                     'status': c[5] or 'ok'} for c in chunks]}
    by = {c[0]: c for c in chunks}
    for c in chunks:
        if c[5]:
            r['avisos'].append(f'Chunk {c[0]} truncado (arquivo incompleto?)')
    head = by.get('ANIMHEAD')
    r['versao'] = head[1] if head else None
    if not head:
        r['avisos'].append('Sem cabeçalho ANIMHEAD — talvez não seja um PSA válido.')

    bones = []
    if 'BONENAMES' in by:
        _, _, sz, cnt, o, _ = by['BONENAMES']
        for i in range(cnt):
            b = o + i*sz
            name = cstr(data[b:b+64])
            flags, nchild, parent = struct.unpack_from('<Iii', data, b+64)
            bones.append({'indice': i, 'nome': name, 'pai': parent})
    r['ossos'] = bones
    r['num_ossos'] = len(bones)

    seqs = []
    if 'ANIMINFO' in by:
        _, _, sz, cnt, o, _ = by['ANIMINFO']
        for i in range(cnt):
            b = o + i*sz
            name = cstr(data[b:b+64]); group = cstr(data[b+64:b+128])
            (tb, root, kcs, kq, kred, ttime, rate, sbone, first, nframes) = \
                struct.unpack_from('<4i3f3i', data, b+128)
            dur = (nframes - 1) / rate if rate > 0 and nframes > 1 else 0.0
            seqs.append({'indice': i, 'nome': name, 'grupo': group, 'ossos': tb,
                         'fps': rate, 'frames': nframes, 'primeiro_frame': first,
                         'duracao_s': dur, 'track_time': ttime})
    r['sequencias'] = seqs
    r['num_sequencias'] = len(seqs)
    r['total_frames'] = sum(s['frames'] for s in seqs)
    r['duracao_total_s'] = sum(s['duracao_s'] for s in seqs)
    r['grupos'] = dict(Counter(s['grupo'] or '(sem grupo)' for s in seqs))
    r['fps_usados'] = dict(Counter(round(s['fps'], 2) for s in seqs))

    nb = len(bones)
    keys_info = by.get('ANIMKEYS')
    r['num_keys'] = keys_info[3] if keys_info else 0
    esperado = sum(s['frames'] * (s['ossos'] or nb) for s in seqs)
    if keys_info and esperado != keys_info[3]:
        r['avisos'].append(f'ANIMKEYS tem {keys_info[3]} chaves, esperado {esperado}.')
    sk = by.get('SCALEKEYS')
    r['num_scale_keys'] = sk[3] if sk else 0

    if keys_info and detalhar and nb:
        _, _, ksz, kcnt, ko, _ = keys_info
        bone_motion_total = [0.0]*nb
        for s in seqs:
            nf, first = s['frames'], s['primeiro_frame']
            if nf <= 0 or (first + nf) * nb > kcnt:
                continue
            base = ko + first * nb * ksz
            rot_travel = [0.0]*nb
            pos_travel = [0.0]*nb
            prev = None
            frames0 = None
            last = None
            for f in range(nf):
                cur = []
                fo = base + f * nb * ksz
                for bi in range(nb):
                    px, py, pz, qx, qy, qz, qw, t = struct.unpack_from('<8f', data, fo + bi*ksz)
                    cur.append(((px, py, pz), (qx, qy, qz, qw)))
                if prev is not None:
                    for bi in range(nb):
                        rot_travel[bi] += quat_angle_deg(prev[bi][1], cur[bi][1])
                        pos_travel[bi] += dist(prev[bi][0], cur[bi][0])
                else:
                    frames0 = cur
                prev = cur
            last = prev
            animados = [bi for bi in range(nb) if rot_travel[bi] > 0.05 or pos_travel[bi] > 0.01]
            s['ossos_animados'] = len(animados)
            for bi in range(nb):
                bone_motion_total[bi] += rot_travel[bi]
            top = sorted(range(nb), key=lambda i: rot_travel[i], reverse=True)[:5]
            s['ossos_mais_ativos'] = [(bones[i]['nome'], round(rot_travel[i], 1)) for i in top if rot_travel[i] > 0.05]
            # root motion (osso 0)
            if frames0 and last:
                d = [last[0][0][k] - frames0[0][0][k] for k in range(3)]
                s['root_motion'] = d
                s['root_motion_dist'] = math.sqrt(sum(x*x for x in d))
                s['root_rot_final_deg'] = quat_angle_deg(frames0[0][1], last[0][1])
                # loop: primeiro e último frame quase iguais?
                diff = max(quat_angle_deg(frames0[bi][1], last[bi][1]) for bi in range(nb))
                s['loop_provavel'] = diff < 2.0 and nf > 2
                s['diferenca_inicio_fim_deg'] = diff
        for bi in range(nb):
            bones[bi]['rotacao_total_deg'] = bone_motion_total[bi]
        r['ossos_nunca_animados'] = [b['nome'] for b in bones if b.get('rotacao_total_deg', 0) < 0.05]
    return r


# ----------------------------------------------------------------------------
# Relatório HTML
# ----------------------------------------------------------------------------

CSS = """
:root{--bg:#f6f7f9;--card:#fff;--fg:#1d2230;--mut:#667085;--line:#e3e6ec;--acc:#2f6fdf;--warn:#b54708;--warnbg:#fef0e6;--ok:#067647}
@media (prefers-color-scheme:dark){:root{--bg:#12151c;--card:#1b1f29;--fg:#e6e9ef;--mut:#98a2b3;--line:#2c3240;--acc:#6ea0ff;--warn:#fdb022;--warnbg:#3a2a12;--ok:#47cd89}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.5 system-ui,Segoe UI,sans-serif}
main{max-width:1200px;margin:0 auto;padding:24px 16px}
h1{font-size:22px;margin:0 0 4px}h2{font-size:17px;margin:28px 0 10px}h3{font-size:15px;margin:18px 0 8px}
.mut{color:var(--mut)}a{color:var(--acc)}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:16px;margin:12px 0}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(170px,1fr));gap:10px}
.stat{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px 12px}
.stat b{display:block;font-size:20px}.stat span{color:var(--mut);font-size:12px}
table{width:100%;border-collapse:collapse;font-size:13px}th,td{text-align:left;padding:5px 8px;border-bottom:1px solid var(--line);vertical-align:top}
th{color:var(--mut);font-weight:600;position:sticky;top:0;background:var(--card);cursor:pointer}
td.n,th.n{text-align:right;font-variant-numeric:tabular-nums}
.wrap{overflow-x:auto;max-height:600px;overflow-y:auto}
.warn{background:var(--warnbg);color:var(--warn);border-radius:8px;padding:8px 12px;margin:6px 0}
.tag{display:inline-block;padding:1px 7px;border-radius:10px;font-size:11px;border:1px solid var(--line)}
.ok{color:var(--ok)}details summary{cursor:pointer;font-weight:600;margin:6px 0}
.tree{font-family:Consolas,monospace;font-size:12px;white-space:pre;overflow-x:auto}
input.f{width:100%;padding:8px;border:1px solid var(--line);border-radius:6px;background:var(--card);color:var(--fg);margin-bottom:8px}
"""

JS = """
document.querySelectorAll('table.sort').forEach(t=>{t.querySelectorAll('th').forEach((th,i)=>{th.onclick=()=>{
 const tb=t.tBodies[0],rows=[...tb.rows],asc=th.dataset.a!=='1';th.dataset.a=asc?'1':'0';
 rows.sort((a,b)=>{let x=a.cells[i].dataset.v??a.cells[i].innerText,y=b.cells[i].dataset.v??b.cells[i].innerText;
 const nx=parseFloat(x),ny=parseFloat(y);if(!isNaN(nx)&&!isNaN(ny))return asc?nx-ny:ny-nx;return asc?x.localeCompare(y):y.localeCompare(x)});
 rows.forEach(r=>tb.appendChild(r))}})});
document.querySelectorAll('input.f').forEach(inp=>{const t=document.getElementById(inp.dataset.t);inp.oninput=()=>{
 const q=inp.value.toLowerCase();[...t.tBodies[0].rows].forEach(r=>r.style.display=r.innerText.toLowerCase().includes(q)?'':'none')}});
"""

e = html.escape


def fnum(x, d=2):
    if isinstance(x, float):
        return f'{x:,.{d}f}'.replace(',', ' ')
    if isinstance(x, int):
        return f'{x:,}'.replace(',', ' ')
    return e(str(x))


def fsize(n):
    for u in ['B', 'KB', 'MB', 'GB']:
        if n < 1024:
            return f'{n:.1f} {u}' if u != 'B' else f'{n} B'
        n /= 1024
    return f'{n:.1f} TB'


def vec(v, d=2):
    return '(' + ', '.join(f'{x:.{d}f}' for x in v) + ')'


def stats(items):
    return '<div class="grid">' + ''.join(
        f'<div class="stat"><b>{v}</b><span>{e(k)}</span></div>' for k, v in items) + '</div>'


def table(tid, headers, rows, filtro=True):
    h = ''
    if filtro and len(rows) > 15:
        h += f'<input class="f" data-t="{tid}" placeholder="Filtrar...">'
    h += f'<div class="wrap"><table class="sort" id="{tid}"><thead><tr>'
    h += ''.join(f'<th class="{"n" if n else ""}">{e(t)}</th>' for t, n in headers)
    h += '</tr></thead><tbody>'
    for row in rows:
        h += '<tr>' + ''.join(
            f'<td class="{"n" if headers[i][1] else ""}"' +
            (f' data-v="{c[1]}"' if isinstance(c, tuple) else '') + '>' +
            (c[0] if isinstance(c, tuple) else str(c)) + '</td>' for i, c in enumerate(row)) + '</tr>'
    return h + '</tbody></table></div>'


def bone_tree(bones):
    children = defaultdict(list)
    roots = []
    for b in bones:
        if b['indice'] == 0 or b['pai'] < 0 or b['pai'] >= len(bones) or b['pai'] == b['indice']:
            roots.append(b['indice'])
        else:
            children[b['pai']].append(b['indice'])
    out = []

    def walk(i, pre, last, top):
        b = bones[i]
        extra = ''
        if 'vertices_influenciados' in b:
            extra = f"  [{b['vertices_influenciados']} vért.]" if b['vertices_influenciados'] else '  [sem peso]'
        if 'rotacao_total_deg' in b:
            extra = f"  [rot. total {b['rotacao_total_deg']:.0f}°]"
        out.append(pre + ('' if top else ('└─ ' if last else '├─ ')) + e(b['nome']) + f'  #{i}' + extra)
        np = pre + ('' if top else ('   ' if last else '│  '))
        ch = children[i]
        for k, c in enumerate(ch):
            walk(c, np, k == len(ch)-1, False)
    for r_ in roots:
        walk(r_, '', True, True)
    return '<div class="tree">' + '\n'.join(out) + '</div>'


def warnings_html(r):
    if not r['avisos']:
        return '<p class="ok">✔ Nenhum problema encontrado.</p>'
    return ''.join(f'<div class="warn">⚠ {e(a)}</div>' for a in r['avisos'])


def chunks_html(r):
    rows = [[e(c['id']), (fnum(c['flag']), c['flag']), (fnum(c['tam_item']), c['tam_item']),
             (fnum(c['qtd']), c['qtd']), (fsize(c['tam_item']*c['qtd']), c['tam_item']*c['qtd']),
             e(c['status'])] for c in r['chunks']]
    return table('chunks', [('Chunk', 0), ('Flag', 1), ('Bytes/item', 1), ('Itens', 1), ('Total', 1), ('Status', 0)], rows, False)


def render_psk(r):
    tipo = 'Malha estática' if r.get('estatica') else 'Malha esquelética'
    h = f"<h1>{e(os.path.basename(r['arquivo']))} <span class='tag'>PSK · {tipo}</span></h1>"
    h += f"<p class='mut'>{e(r['arquivo'])} · {fsize(r['tamanho'])} · versão {r['versao']}</p>"
    h += stats([('Pontos (posições)', fnum(r['num_pontos'])), ('Vértices (wedges)', fnum(r['num_wedges'])),
                ('Triângulos', fnum(r['num_faces'])), ('Materiais', len(r['materiais'])),
                ('Ossos', r['num_ossos']), ('Profundidade máx.', r['profundidade_max']),
                ('Canais UV', r['canais_uv']), ('Influências máx./vért.', r.get('influencias_max', '-'))])
    h += '<h2>Diagnóstico</h2>' + warnings_html(r)
    if 'dimensoes' in r:
        d = r['dimensoes']
        h += '<h2>Geometria</h2><div class="card"><table>'
        h += f"<tr><th>Dimensões (X × Y × Z)</th><td>{d[0]:.2f} × {d[1]:.2f} × {d[2]:.2f} unidades  <span class='mut'>(≈ {d[0]/100:.2f} × {d[1]/100:.2f} × {d[2]/100:.2f} m em UE)</span></td></tr>"
        h += f"<tr><th>Bounding box mín.</th><td>{vec(r['bbox_min'])}</td></tr><tr><th>Bounding box máx.</th><td>{vec(r['bbox_max'])}</td></tr>"
        h += f"<tr><th>Centro</th><td>{vec(r['centro'])}</td></tr>"
        if 'area_superficie' in r:
            h += f"<tr><th>Área de superfície</th><td>{fnum(r['area_superficie'])} u² <span class='mut'>({r['area_superficie']/10000:.3f} m²)</span></td></tr>"
        h += f"<tr><th>Formato das faces</th><td>{e(str(r['formato_faces']))} {'(índices 32-bit)' if r['formato_faces']=='FACE3200' else '(índices 16-bit)'}</td></tr>"
        h += f"<tr><th>Faces degeneradas</th><td>{fnum(r['faces_degeneradas'])}</td></tr>"
        h += f"<tr><th>Grupos de suavização</th><td>{fnum(r['grupos_suavizacao'])}</td></tr>"
        if 'uv_min' in r:
            h += f"<tr><th>Faixa UV</th><td>U {r['uv_min'][0]:.3f} → {r['uv_max'][0]:.3f} · V {r['uv_min'][1]:.3f} → {r['uv_max'][1]:.3f} · {fnum(r['uv_fora_0_1'])} wedges fora de 0–1</td></tr>"
        if r['num_pontos']:
            h += f"<tr><th>Razão wedges/pontos</th><td>{r['num_wedges']/r['num_pontos']:.2f} <span class='mut'>(costuras de UV/normais duplicam vértices)</span></td></tr>"
        ex = r['extras']
        if ex.get('normais'):
            h += f"<tr><th>Normais</th><td>{fnum(ex['normais'])}</td></tr>"
        if ex.get('cores_vertice'):
            h += f"<tr><th>Cores de vértice</th><td>{fnum(ex['cores_vertice'])}</td></tr>"
        if ex.get('morph_targets'):
            h += f"<tr><th>Morph targets</th><td>{len(ex['morph_targets'])}: {e(', '.join(ex['morph_targets']))}</td></tr>"
        h += '</table></div>'
    if r['materiais']:
        tot = max(1, r['num_faces'])
        rows = [[m['indice'], e(m['nome']), (fnum(m['faces']), m['faces']),
                 (f"{100*m['faces']/tot:.1f}%", m['faces']), m['textura'], m['poly_flags']] for m in r['materiais']]
        h += '<h2>Materiais</h2>' + table('mats', [('#', 1), ('Nome', 0), ('Triângulos', 1), ('% malha', 1), ('Tex idx', 1), ('Poly flags', 1)], rows)
    if 'num_pesos' in r:
        h += '<h2>Skinning (pesos)</h2>'
        h += stats([('Registros de peso', fnum(r['num_pesos'])), ('Média ossos/vértice', f"{r['influencias_media']:.2f}"),
                    ('Pontos sem peso', fnum(r['pontos_sem_peso'])), ('Pesos não normalizados', fnum(r['pontos_peso_nao_normalizado'])),
                    ('Ossos sem peso', fnum(r['ossos_sem_peso']))])
        mx = max(r['influencias_hist'].values(), default=1) or 1
        h += '<div class="card"><b>Ossos por vértice</b><table>'
        for k, v in r['influencias_hist'].items():
            h += f"<tr><td style='width:60px'>{k} osso(s)</td><td><div style='background:var(--acc);height:12px;width:{max(1,int(400*v/mx))}px;border-radius:3px;display:inline-block'></div> {fnum(v)}</td></tr>"
        h += '</table></div>'
    if r['ossos']:
        h += '<h2>Esqueleto</h2>'
        rows = [[b['indice'], e(b['nome']), b['pai'], b['filhos'], b['profundidade'],
                 (fnum(b.get('vertices_influenciados', 0)), b.get('vertices_influenciados', 0)),
                 vec(b['pos']), (f"{b['comprimento_osso']:.2f}", b['comprimento_osso']), vec(b['rot'], 3)] for b in r['ossos']]
        h += table('bones', [('#', 1), ('Nome', 0), ('Pai', 1), ('Filhos', 1), ('Prof.', 1), ('Vért. influenciados', 1),
                             ('Posição local', 0), ('Dist. ao pai', 1), ('Rotação (quat)', 0)], rows)
        h += '<details><summary>Hierarquia (árvore)</summary>' + bone_tree(r['ossos']) + '</details>'
    h += '<h2>Estrutura do arquivo (chunks)</h2>' + chunks_html(r)
    return h


def render_psa(r, compat=None):
    h = f"<h1>{e(os.path.basename(r['arquivo']))} <span class='tag'>PSA · Animações</span></h1>"
    h += f"<p class='mut'>{e(r['arquivo'])} · {fsize(r['tamanho'])} · versão {r['versao']}</p>"
    h += stats([('Sequências', r['num_sequencias']), ('Ossos', r['num_ossos']), ('Frames totais', fnum(r['total_frames'])),
                ('Duração total', f"{r['duracao_total_s']:.1f} s"), ('Keyframes', fnum(r['num_keys'])),
                ('Scale keys', fnum(r['num_scale_keys'])), ('Grupos', len(r['grupos'])),
                ('FPS (mín–máx)', (f"{min(r['fps_usados']):g}–{max(r['fps_usados']):g}" if len(r['fps_usados']) > 1
                                   else (f"{next(iter(r['fps_usados'])):g}" if r['fps_usados'] else '-')))])
    h += '<h2>Diagnóstico</h2>' + warnings_html(r)
    if compat is not None:
        h += '<h2>Malhas compatíveis (PSK com todos os ossos)</h2>'
        h += ('<p>' + ', '.join(f"<a href='{e(link)}'>{e(n)}</a>" for n, link in compat[:30]) + (' …' if len(compat) > 30 else '') + '</p>') if compat else '<p class="mut">Nenhuma PSK analisada tem todos os ossos deste PSA.</p>'
    if r['sequencias']:
        h += '<h2>Sequências</h2>'
        rows = []
        for s in r['sequencias']:
            rm = s.get('root_motion_dist')
            top = ', '.join(f'{n} ({v}°)' for n, v in s.get('ossos_mais_ativos', [])[:3])
            loop = s.get('loop_provavel')
            rows.append([s['indice'], e(s['nome']), e(s['grupo']), (fnum(s['frames']), s['frames']),
                         (f"{s['fps']:.1f}", s['fps']), (f"{s['duracao_s']:.2f}", s['duracao_s']),
                         (str(s.get('ossos_animados', '-')), s.get('ossos_animados', 0)),
                         (f"{rm:.1f}" if rm is not None else '-', rm or 0),
                         vec(s['root_motion'], 1) if 'root_motion' in s else '-',
                         ('sim' if loop else 'não') if loop is not None else '-',
                         e(top)])
        h += table('seqs', [('#', 1), ('Nome', 0), ('Grupo', 0), ('Frames', 1), ('FPS', 1), ('Duração (s)', 1),
                            ('Ossos animados', 1), ('Root motion (u)', 1), ('Deslocamento raiz XYZ', 0),
                            ('Loop?', 0), ('Ossos mais ativos', 0)], rows)
        h += "<p class='mut'>Root motion = deslocamento do osso raiz entre o primeiro e o último frame. Loop provável = primeiro e último frame com menos de 2° de diferença em todos os ossos.</p>"
    if r['grupos']:
        h += '<h3>Grupos</h3>' + table('grp', [('Grupo', 0), ('Sequências', 1)],
                                       [[e(k), (str(v), v)] for k, v in sorted(r['grupos'].items(), key=lambda x: -x[1])], False)
    if r['ossos']:
        h += '<h2>Ossos</h2>'
        rows = [[b['indice'], e(b['nome']), b['pai'],
                 (f"{b.get('rotacao_total_deg', 0):.0f}", b.get('rotacao_total_deg', 0))] for b in r['ossos']]
        h += table('bones', [('#', 1), ('Nome', 0), ('Pai', 1), ('Rotação acumulada em todas as seq. (°)', 1)], rows)
        if r.get('ossos_nunca_animados'):
            h += f"<p class='mut'>Ossos que nunca giram: {len(r['ossos_nunca_animados'])} — {e(', '.join(r['ossos_nunca_animados'][:40]))}</p>"
        h += '<details><summary>Hierarquia (árvore)</summary>' + bone_tree(r['ossos']) + '</details>'
    h += '<h2>Estrutura do arquivo (chunks)</h2>' + chunks_html(r)
    return h


def page(title, body, back=None):
    nav = f"<p><a href='{e(back)}'>← Voltar ao índice</a></p>" if back else ''
    return (f"<!doctype html><html lang='pt-BR'><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
            f"<title>{e(title)}</title><style>{CSS}</style></head><body><main>{nav}{body}"
            f"<p class='mut' style='margin-top:40px'>Gerado em {time.strftime('%d/%m/%Y %H:%M')} · Leitor PSK/PSA</p></main><script>{JS}</script></body></html>")


# ----------------------------------------------------------------------------
# Execução
# ----------------------------------------------------------------------------

def collect(paths):
    files = []
    for p in paths:
        if os.path.isdir(p):
            for root, _, fs in os.walk(p):
                for f in fs:
                    if f.lower().endswith(('.psk', '.pskx', '.psa')):
                        files.append(os.path.join(root, f))
        elif os.path.isfile(p):
            files.append(p)
    return sorted(files)


def safe_name(path, used):
    base = os.path.splitext(os.path.basename(path))[0]
    ext = os.path.splitext(path)[1].lower().lstrip('.')
    n = ''.join(c if c.isalnum() or c in '-_' else '_' for c in base) + '_' + ext
    k, i = n, 2
    while k in used:
        k = f'{n}_{i}'; i += 1
    used.add(k)
    return k + '.html'


def run(paths, outdir=None, want_json=False, open_browser=True):
    files = collect(paths)
    if not files:
        print('Nenhum arquivo .psk/.psa encontrado.')
        return None
    if outdir is None:
        first = paths[0] if os.path.isdir(paths[0]) else os.path.dirname(paths[0])
        outdir = os.path.join(first, 'relatorio_psk_psa')
    os.makedirs(outdir, exist_ok=True)
    os.makedirs(os.path.join(outdir, 'arquivos'), exist_ok=True)

    results, used = [], set()
    t0 = time.time()
    for i, f in enumerate(files, 1):
        print(f'[{i}/{len(files)}] {f}')
        try:
            with open(f, 'rb') as fh:
                data = fh.read()
            r = parse_psa(f, data) if f.lower().endswith('.psa') else parse_psk(f, data)
        except Exception as ex:
            r = {'tipo': 'ERRO', 'arquivo': f, 'tamanho': os.path.getsize(f), 'avisos': [f'Falha ao ler: {ex}'], 'chunks': []}
        r['_pagina'] = 'arquivos/' + safe_name(f, used)
        results.append(r)

    psks = [r for r in results if r['tipo'] == 'PSK']
    psas = [r for r in results if r['tipo'] == 'PSA']
    psk_bonesets = [(r, {b['nome'].lower() for b in r['ossos']}) for r in psks]

    for r in results:
        try:
            if r['tipo'] == 'PSK':
                body = render_psk(r)
            elif r['tipo'] == 'PSA':
                need = {b['nome'].lower() for b in r['ossos']}
                compat = [(os.path.basename(p['arquivo']), '../' + p['_pagina']) for p, s in psk_bonesets if need and need <= s]
                r['compativel_com'] = [c[0] for c in compat]
                body = render_psa(r, compat)
            else:
                body = f"<h1>{e(os.path.basename(r['arquivo']))}</h1>" + warnings_html(r)
        except Exception as ex:
            r['avisos'].append(f'Falha ao montar relatório: {ex}')
            body = f"<h1>{e(os.path.basename(r['arquivo']))}</h1>" + warnings_html(r)
        with open(os.path.join(outdir, r['_pagina']), 'w', encoding='utf-8') as fh:
            fh.write(page(os.path.basename(r['arquivo']), body, '../index.html'))

    # Índice
    base = os.path.commonpath([os.path.dirname(r['arquivo']) for r in results]) if len(results) > 1 else os.path.dirname(results[0]['arquivo'])
    total_av = sum(len(r['avisos']) for r in results)
    h = '<h1>Relatório PSK / PSA</h1>'
    h += f"<p class='mut'>{e(base)} · {len(results)} arquivo(s) · {time.time()-t0:.1f}s</p>"
    h += stats([('Malhas (PSK)', len(psks)), ('Animações (PSA)', len(psas)),
                ('Triângulos totais', fnum(sum(r['num_faces'] for r in psks))),
                ('Sequências totais', fnum(sum(r['num_sequencias'] for r in psas))),
                ('Duração total anim.', f"{sum(r['duracao_total_s'] for r in psas)/60:.1f} min"),
                ('Arquivos com avisos', sum(1 for r in results if r['avisos'])),
                ('Tamanho total', fsize(sum(r['tamanho'] for r in results)))])

    def rel(r):
        return e(os.path.relpath(r['arquivo'], base))
    if psks:
        rows = [[f"<a href='{e(r['_pagina'])}'>{rel(r)}</a>", 'estática' if r.get('estatica') else 'esquelética',
                 (fnum(r['num_pontos']), r['num_pontos']),
                 (fnum(r['num_faces']), r['num_faces']), (str(len(r['materiais'])), len(r['materiais'])),
                 (str(r['num_ossos']), r['num_ossos']),
                 (vec(r['dimensoes'], 0) if 'dimensoes' in r else '-', max(r.get('dimensoes', [0]))),
                 (str(r.get('influencias_max', '-')), r.get('influencias_max', 0)),
                 (str(len(r['avisos'])), len(r['avisos'])), (fsize(r['tamanho']), r['tamanho'])] for r in psks]
        h += '<h2>Malhas (PSK)</h2>' + table('ipsk', [('Arquivo', 0), ('Tipo', 0), ('Pontos', 1), ('Triângulos', 1), ('Mat.', 1), ('Ossos', 1),
                                                     ('Dimensões', 0), ('Infl. máx', 1), ('Avisos', 1), ('Tamanho', 1)], rows)
    if psas:
        rows = [[f"<a href='{e(r['_pagina'])}'>{rel(r)}</a>", (str(r['num_sequencias']), r['num_sequencias']),
                 (str(r['num_ossos']), r['num_ossos']), (fnum(r['total_frames']), r['total_frames']),
                 (f"{r['duracao_total_s']:.1f}", r['duracao_total_s']),
                 (str(len(r.get('compativel_com', []))), len(r.get('compativel_com', []))),
                 (str(len(r['avisos'])), len(r['avisos'])), (fsize(r['tamanho']), r['tamanho'])] for r in psas]
        h += '<h2>Animações (PSA)</h2>' + table('ipsa', [('Arquivo', 0), ('Sequências', 1), ('Ossos', 1), ('Frames', 1),
                                                        ('Duração (s)', 1), ('PSKs compatíveis', 1), ('Avisos', 1), ('Tamanho', 1)], rows)
        allseq = [[f"<a href='{e(r['_pagina'])}'>{e(os.path.basename(r['arquivo']))}</a>", e(s['nome']), e(s['grupo']),
                   (str(s['frames']), s['frames']), (f"{s['duracao_s']:.2f}", s['duracao_s']),
                   (f"{s.get('root_motion_dist', 0):.1f}", s.get('root_motion_dist', 0))]
                  for r in psas for s in r['sequencias']]
        h += '<h2>Todas as sequências</h2>' + table('iseq', [('Arquivo', 0), ('Sequência', 0), ('Grupo', 0), ('Frames', 1),
                                                             ('Duração (s)', 1), ('Root motion (u)', 1)], allseq)
    erros = [r for r in results if r['tipo'] == 'ERRO']
    if erros:
        h += '<h2>Erros</h2>' + ''.join(f"<div class='warn'>{rel(r)}: {e(r['avisos'][0])}</div>" for r in erros)

    idx = os.path.join(outdir, 'index.html')
    with open(idx, 'w', encoding='utf-8') as fh:
        fh.write(page('Relatório PSK/PSA', h))
    if want_json:
        with open(os.path.join(outdir, 'relatorio.json'), 'w', encoding='utf-8') as fh:
            json.dump(results, fh, ensure_ascii=False, indent=1)
    print(f'\nPronto: {len(results)} arquivo(s), {total_av} aviso(s). Relatório: {idx}')
    if open_browser:
        webbrowser.open('file:///' + os.path.abspath(idx).replace('\\', '/'))
    return idx


def gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox
    root = tk.Tk(); root.withdraw()
    escolha = messagebox.askyesnocancel('Leitor PSK/PSA',
                                        'Analisar uma PASTA inteira (inclui subpastas)?\n\nSim = escolher pasta\nNão = escolher arquivos')
    if escolha is None:
        return
    if escolha:
        p = filedialog.askdirectory(title='Pasta com arquivos PSK/PSA')
        paths = [p] if p else []
    else:
        paths = list(filedialog.askopenfilenames(title='Arquivos PSK/PSA',
                                                 filetypes=[('PSK/PSA', '*.psk *.pskx *.psa'), ('Todos', '*.*')]))
    if not paths:
        return
    idx = run(paths)
    if idx:
        messagebox.showinfo('Leitor PSK/PSA', f'Relatório gerado:\n{idx}')


if __name__ == '__main__':
    if len(sys.argv) == 1:
        gui()
    else:
        ap = argparse.ArgumentParser(description='Relatório detalhado de arquivos PSK/PSA')
        ap.add_argument('caminhos', nargs='+')
        ap.add_argument('-o', '--saida')
        ap.add_argument('--json', action='store_true', help='também salva relatorio.json')
        ap.add_argument('--no-open', action='store_true', help='não abre o navegador')
        a = ap.parse_args()
        run(a.caminhos, a.saida, a.json, not a.no_open)
