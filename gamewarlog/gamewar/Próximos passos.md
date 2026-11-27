---
tags: [planejamento]
atualizado: 2026-11-26
---
# Próximos passos

## Prioridades (2026-11-26) — o personagem parecer humano
Ordem combinada com o usuário. Os itens de rosto, mãos e movimento abaixo apontam para cá.

1. [ ] **Cabeça e pescoço humanos** (é o que mais chama atenção): hoje o rosto é uma caixa achatada, sem nariz, boca, órbitas nem queixo; o pescoço é um cilindro reto. Modelar do zero: crânio com volume, órbitas com olhos e pálpebras, nariz, lábios, queixo, mandíbula afinando, orelhas, pescoço que abre para os trapézios; pesos no pescoço e na mandíbula; pele com sombreamento. Depois, expressões simples (esforço, dor) como blend shapes. Sem malha do Holdfast ou do Chivalry (combinados).
   - [ ] **Cabeça que esfacela** (pedido do usuário, 2026-11-27 — fazer junto com a cabeça nova): golpe especial, golpe muito forte na cabeça ou **bala de canhão direto na cabeça** → a cabeça se despedaça (não só a decapitação de hoje). Referência: `Modelos\ex\esfacela.mp4` (estudar no começo da tarefa). Ver [[Combinados]].
     - Modelar a cabeça já pensando nisso: **pedaços pré-cortados** (crânio, mandíbula, rosto) + **interior** (tampa do pescoço/coto) para trocar na hora do impacto, com sangue e névoa (sprites que já temos).
     - **Chapéus/barretinas separados do corpo** (malha e ator próprios, presos ao osso `head`): no esfacelamento, e também na decapitação, o chapéu voa com física e fica no chão. Hoje o chapéu está na malha da farda → separar nas fardas FR e GB.
     - Corpo sem cabeça cai com ragdoll ou com a animação `Modelos\ex\DyingWithouthead.fbx` (já está na pasta, fora do Git — conferir licença/origem antes de usar).
     - Gatilhos no código: especial que acerta a cabeça; golpe na cabeça acima de um limite de dano; canhão (quando existir). Respeitar `-EAWSemSangue`.

## Canhão — efeitos no soldado (pedido do usuário, 2026-11-27; regras em [[Combinados]])
Dados físicos da bala (Gribeauval 12 lb, 5,88 kg, 390 m/s, 447 kJ, ricochete, dano por região, 3 sistemas separados): [[Canhão - dados físicos]].
Britânicos (6/9/12 lb, Blomefield): [[Canhão britânico - dados físicos]]. **Pendente:** velocidade inicial dos britânicos (a referência não traz; provisório 390 m/s).
Base do usuário: só cabeça → esfacela; corpo direto → 1) direto: desmembramento/destruição; 2) próximo: arremessado, ferido, sem equilíbrio; 3) distante: susto, poeira, som, pressão.

**Melhorias sugeridas pelo Claude (aguardando o usuário):**
- **Dois tipos de munição, como na época:**
  - **Bala rasa (sólida, 6 ou 12 libras, ~9–12 cm, ~450 m/s):** não explode. Atravessa uma fileira e **quica no chão** (ricochete), indo mais longe e ferindo quem está na linha. Os níveis valem **ao longo da trajetória**: na linha = direto, a ~1 m da linha = próximo (vento da bala, terra jogada), mais longe = distante. Bala quase parada rolando ainda quebra pé/canela (desmembra a perna).
  - **Granada (obus, explode):** os 3 níveis em **círculo** em volta da explosão. Sugestão de raios: direto < 1,5 m, próximo 1,5–6 m, distante 6–25 m.
  - (Depois) **Metralha** de perto: cone de bolinhas, usa os ferimentos de bala que já temos.
- **Direto no corpo — variar o resultado pelo ponto do impacto:** tronco → corpo partido em dois (a partida de tronco que ficou para o canhão); perna → perna arrancada e o soldado cai vivo (incapacitado, sangrando); braço → braço arrancado. A bala perde pouca força a cada corpo e segue.
- **Próximo — arremesso pelo que já existe:** ragdoll com empurrão para fora do impacto (proporcional à distância), ferimento aleatório leve/médio (`WoundComponent`), e quem sobrevive levanta **devagar** (animação de levantar) e fica tonto alguns segundos (mira treme, anda mais devagar). Arma pode cair da mão (já temos arma no chão).
- **Distante — sem dano:** tremor de câmera pela distância, **zumbido** e som abafado por 2–4 s (filtro), poeira/terra caindo, tela um pouco mais escura nas bordas; o soldado se abaixa ou se encolhe (reação curta no tronco).
- **Chão:** cratera rasa/marca de terra (decal) e terra/grama voando; a bala fica no chão.
- **Multiplayer:** o servidor decide quem foi atingido e em que nível; cada máquina desenha poeira, som e câmera.
- **Opção do jogador:** `-EAWSemSangue` troca desmembramento/esfacelamento por queda simples.
- **Teste:** modo `-EAWTesteCanhao` (tiro em linha nos bots parados) para conferir os 3 níveis.
- **Depende de:** canhão no jogo (peça, equipe, tiro) — ainda não existe; e da cabeça nova (esfacelar) e chapéus separados (prioridade 1).

## Armas de fogo portáteis — dados históricos (2026-11-27)
Referência: [[Mosquetes e pistolas - dados físicos]].
- [ ] Mosquete próprio de cada nação: **Brown Bess** (GB: 35,3 g ou 32,4 g, 17,6 mm, 3 tiros/min) e **Charleville 1777** (FR: 27 g, 16,5 mm, 2–3 tiros/min). Hoje é um só para as duas.
- [ ] Corrigir o diâmetro da bala do mosquete (17,5 mm é o calibre do cano → 16,5 mm) e a massa da bala da pistola An IX (22 g não bate com 16,5 mm).
- [ ] Pistola britânica (13 mm, 13,34 g).
- [ ] Velocidade de cada arma dentro da faixa histórica (Brown Bess 213–457 m/s); hoje o mosquete usa 420 m/s.
- [ ] Bala por material: madeira atravessa, pedra ricocheteia, metal desvia, água freia; efeitos de lascas e poeira.
- [ ] **Tabela única de armas** (canhões, mosquetes, pistolas, rifles; britânicas e francesas) num só lugar.

## Golpes um pouco mais rápidos (decisão do usuário, 2026-11-27)
- [ ] Encurtar os tempos do combate corpo a corpo **um pouco** (sugestão do Claude: ~15%). Sabre hoje → sugerido: preparação 0,45 → **0,38 s**, golpe 0,30 → **0,26 s**, recuperação 0,55 → **0,47 s**; faca, machado e baioneta na mesma proporção. As animações já se ajustam ao tempo do código.
- [ ] Depois: conferir o golpe especial (`-EAWAutoEspecial`, 150/160) e os combos, que não podem mudar ([[Combinados]]).
