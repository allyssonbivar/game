---
tags: [ideia, camera, multiplayer]
atualizado: 2026-11-30
---

# Replay de morte cinematográfico (pedido do usuário, 2026-11-30) — **só documentado**

> **Decisão do usuário (2026-11-30): só documentar — não implementar agora.**

## Como o usuário quer
1. O jogador morre.
2. O sistema guarda os **últimos segundos do combate**.
3. **Câmera 1:** a visão do próprio jogador.
4. **Câmera 2:** a visão do inimigo que deu o tiro (ou o golpe).
5. **Câmera 3:** de lado, mostrando o impacto.
6. **Câmera 4:** cinematográfica, em **câmera lenta**.
7. Termina e mostra a **tela de renascer** (respawn).

## Sugestões do Claude (para decidir quando for fazer)
- **Gravação:** no Unreal 4.27 dá para usar o sistema de replay da própria engine (`DemoNetDriver` com gravação em memória, o mesmo que faz "killcam" em jogos de tiro): ele grava o que o servidor replica e toca de novo. Alternativa mais leve: um **buffer circular próprio** de ~5–8 s por soldado próximo (posição, rotação, mira, estado do combate, animação e tempo), tocado num "mundo fantasma" só no cliente.
- **Quanto gravar:** só os soldados num raio de ~30–40 m do morto e o atirador (150 × 150 jogadores não cabem inteiros na memória de cada cliente).
- **Câmeras:**
  - 1 = olho do morto (a câmera da cabeça que já existe);
  - 2 = olho do atirador, apontando como ele mirou (com a fumaça do tiro);
  - 3 = lateral fixa no meio do caminho da bala, com o rastro da bala;
  - 4 = câmera que orbita devagar o corpo caindo, em **câmera lenta** (dilatação de tempo só no replay, ~0,25×), com o ragdoll e o sangue.
- **Duração:** cada câmera 1,5–2,5 s; total ~8 s, com **botão para pular** direto ao renascer.
- **Corpo a corpo:** a câmera 2 vira a do inimigo que golpeou, e a 3 mostra o golpe e a defesa de lado.
- **Justiça (multiplayer):** o replay mostra o que o **servidor** decidiu (quem acertou e onde), não o que cada cliente viu — evita discussão de "eu não tomei aquele tiro".
- **Depende de:** mortes por direção e ragdoll (já temos ragdoll), câmera da cabeça (já existe), o rastro e a fumaça do tiro, a tela de renascer, e o servidor dedicado (fim da lista).
- **Quando:** depois das animações e da morte por mosquete/pistola; antes do polimento final.
