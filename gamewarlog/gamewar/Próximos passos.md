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
