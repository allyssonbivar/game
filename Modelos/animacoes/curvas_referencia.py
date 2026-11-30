"""Leitura das curvas da referencia (ESTUDO; pedido do usuario, 2026-11-29): mede poses e tempos de cada sequencia.

Le os .psa/.psk da pasta referencia (fora do Git) e devolve, para cada amostra de tempo, posicoes e rotacoes por
FUNCAO do osso (pelve, coluna, ombro, cotovelo, pulso, dedos, quadril, joelho, tornozelo...). Os nomes dos ossos da
referencia aparecem so aqui, para ler o arquivo; o jogo recebe as nossas poses-chave geradas pelo combate_completo.py.
Python puro (roda dentro e fora do Blender).

Formato ActorX: o .psa exportado nao traz a hierarquia (vem do .psk de 94 ossos com os mesmos nomes); o quaternion dos
ossos que nao sao a raiz vem conjugado. Eixos iguais aos nossos: frente -Y, esquerda +X, cima +Z. Escala ~1,94.
"""
import os, struct, math

PASTA_REF = r"C:\Users\allys\Desktop\Projeto\game\referencia\ref\ModelosAnimacoes"   # pasta movida pelo usuario (2026-11-29)
ESQUELETO_REF = os.path.join(PASTA_REF, r"CH_Skeletons_PKG\SkeletalMesh3\Sk_NPC_Skeleton_01.psk")

# funcao -> osso da referencia (so para ler o arquivo)
FUNCAO = {
    "raiz": "b_Root", "pelve": "b_pelvis", "coluna1": "b_spine_A", "coluna2": "b_spine_C", "coluna3": "b_spine_D",
    "pescoco": "b_Neck", "cabeca": "b_head",
    # arma na mao direita e olhos (camera de 1a pessoa da referencia, para comparar o enquadramento)
    "arma_r": "B_R_WEAPON", "olho_r": "b_r_eye", "olho_l": "b_l_eye",
}
for s, r in (("l", "l"), ("r", "r")):
    FUNCAO.update({
        f"clavicula_{s}": f"b_{r}_clavicle", f"ombro_{s}": f"b_{r}_shoulder", f"cotovelo_{s}": f"b_{r}_elbow",
        # nos dos dedos (_B, ~12,6 cm do pulso como os nossos middle/index/pinky_01); os _A ficam na base da mao (~3 cm)
        f"pulso_{s}": f"b_{r}_wrist", f"medio_{s}": f"b_{r}_middle_B", f"indicador_{s}": f"b_{r}_index_B",
        f"minimo_{s}": f"b_{r}_pinky_B", f"quadril_{s}": f"b_{r}_leg", f"joelho_{s}": f"b_{r}_knee",
        f"tornozelo_{s}": f"b_{r}_ankle", f"dedao_pe_{s}": f"b_{r}_toe",
    })


def _chunks(d):
    off = 0
    while off + 32 <= len(d):
        cid = d[off:off + 20].split(bytes(1))[0].decode("latin1")
        _, dsz, dcnt = struct.unpack_from("<iii", d, off + 20)
        yield cid, dsz, dcnt, off + 32
        off = off + 32 + dsz * dcnt


def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw*bx + ax*bw + ay*bz - az*by, aw*by - ax*bz + ay*bw + az*bx,
            aw*bz + ax*by - ay*bx + az*bw, aw*bw - ax*bx - ay*by - az*bz)


def qrot(q, v):
    x, y, z, w = q; vx, vy, vz = v
    tx, ty, tz = 2*(y*vz - z*vy), 2*(z*vx - x*vz), 2*(x*vy - y*vx)
    return (vx + w*tx + (y*tz - z*ty), vy + w*ty + (z*tx - x*tz), vz + w*tz + (x*ty - y*tx))


def qinv(q): return (-q[0], -q[1], -q[2], q[3])


# As animacoes da referencia olham para +X (convencao do Unreal); a pose de repouso e o nosso personagem olham para -Y.
# Giro de -90 graus no eixo vertical leva as animacoes para o nosso espaco.
GIRO = (0.0, 0.0, -math.sqrt(0.5), math.sqrt(0.5))


def qslerp(a, b, t):
    d = sum(x*y for x, y in zip(a, b))
    if d < 0: b = tuple(-x for x in b); d = -d
    if d > 0.9995:
        r = tuple(x + (y - x)*t for x, y in zip(a, b))
    else:
        th = math.acos(d); s = math.sin(th)
        r = tuple(x*math.sin((1-t)*th)/s + y*math.sin(t*th)/s for x, y in zip(a, b))
    n = math.sqrt(sum(x*x for x in r)); return tuple(x/n for x in r)


class Referencia:
    """Um conjunto de animacoes (.psa) da referencia com a hierarquia do esqueleto de 94 ossos."""
    def __init__(self, psa_rel):
        d = open(os.path.join(PASTA_REF, psa_rel), "rb").read()
        self.ossos = []; self.seqs = {}; self._k = None
        for cid, dsz, dcnt, body in _chunks(d):
            if cid == "BONENAMES":
                for i in range(dcnt):
                    o = body + i*dsz
                    self.ossos.append({"n": d[o:o+64].split(bytes(1))[0].decode("latin1"), "p": -1})
            elif cid == "ANIMINFO":
                for i in range(dcnt):
                    o = body + i*dsz
                    nm = d[o:o+64].split(bytes(1))[0].decode("latin1")
                    vals = struct.unpack_from("<iiiiiffiii", d, o + 128)
                    self.seqs[nm] = {"rate": vals[6], "first": vals[8], "num": vals[9]}
            elif cid == "ANIMKEYS":
                self._k = (d, body, dsz)
        self.idx = {b["n"]: i for i, b in enumerate(self.ossos)}
        dk = open(ESQUELETO_REF, "rb").read()
        for cid, dsz, dcnt, body in _chunks(dk):
            if cid.startswith("REFSKEL"):
                nomes_psk = [dk[body + i*dsz: body + i*dsz + 64].split(bytes(1))[0].decode("latin1") for i in range(dcnt)]
                for i in range(dcnt):
                    o = body + i*dsz
                    nm = nomes_psk[i]
                    _, _, par = struct.unpack_from("<iii", dk, o + 64)
                    q = struct.unpack_from("<4f", dk, o + 76); p = struct.unpack_from("<3f", dk, o + 92)
                    if nm in self.idx:
                        # pai pelo NOME (alguns .psa tem outra lista/ordem de ossos que o esqueleto base)
                        j = self.idx[nm]; pn = nomes_psk[par] if 0 <= par < dcnt else nm
                        self.ossos[j].update({"p": self.idx.get(pn, j) if pn != nm else j, "bq": q, "bp": p})
        for b in self.ossos:   # osso que nao existe no esqueleto base: fica na raiz, sem rotacao de repouso
            b.setdefault("bq", (0.0, 0.0, 0.0, 1.0)); b.setdefault("bp", (0.0, 0.0, 0.0))
            if b["p"] == -1: b["p"] = 0
        self._bind = self._mundo(None)

    def _local(self, quadro, i):
        d, body, dsz = self._k
        o = body + (quadro * len(self.ossos) + i) * dsz
        return struct.unpack_from("<3f", d, o), struct.unpack_from("<4f", d, o + 12)

    def _ordem(self):
        """Pais antes dos filhos (em alguns .psa um pai vem depois do filho na lista)."""
        if getattr(self, "_ord", None) is None:
            feito, ordem = set(), []
            def vis(i, pilha=()):
                if i in feito or i in pilha: return
                par = self.ossos[i]["p"]
                if 0 <= par < len(self.ossos) and par != i: vis(par, pilha + (i,))
                feito.add(i); ordem.append(i)
            for i in range(len(self.ossos)): vis(i)
            self._ord = ordem
        return self._ord

    def _mundo(self, quadro):
        n = len(self.ossos); W = [None]*n; R = [None]*n
        for i in self._ordem():
            b = self.ossos[i]
            p, q = (b["bp"], b["bq"]) if quadro is None else self._local(quadro, i)
            par = b["p"]
            if i == 0 or par < 0 or par == i:
                W[i] = p; R[i] = q
            else:
                R[i] = qmul(R[par], qinv(q))
                rp = qrot(R[par], p); W[i] = tuple(W[par][k] + rp[k] for k in range(3))
        return W, R

    def quadros(self, seq):
        return self.seqs[seq]["num"]

    def pose(self, seq, t):
        """Pose no quadro t (pode ser fracionario) da sequencia: {funcao: (posicao, rotacao)} + a mesma coisa na pose de repouso."""
        s = self.seqs[seq]; t = max(0.0, min(s["num"] - 1.0, t))
        f0 = int(math.floor(t)); f1 = min(s["num"] - 1, f0 + 1); a = t - f0
        W0, R0 = self._mundo(s["first"] + f0); W1, R1 = self._mundo(s["first"] + f1)
        out = {}
        for fn, nome in FUNCAO.items():
            i = self.idx[nome]
            p = tuple(x + (y - x)*a for x, y in zip(W0[i], W1[i]))
            out[fn] = (qrot(GIRO, p), qmul(GIRO, qslerp(R0[i], R1[i], a)))
        return out

    def repouso(self):
        W, R = self._bind
        return {fn: (W[self.idx[n]], R[self.idx[n]]) for fn, n in FUNCAO.items()}


def tempo_por_fase(partes, marcas, quadro):
    """Converte um quadro nosso em (sequencia, quadro da referencia).
    partes = [seq_preparacao, seq_golpe, seq_recuperacao]; marcas = [1, fim_prep, fim_golpe, ultimo] (quadros nossos)."""
    for k in range(len(partes)):
        a, b = marcas[k], marcas[k + 1]
        if quadro <= b or k == len(partes) - 1:
            return partes[k], (quadro - a) / float(b - a)
    return partes[-1], 1.0
