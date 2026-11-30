---
tags: [animacao, morte, sangue, feito]
atualizado: 2026-11-30
---
# Mortes animadas, agonia e marca de ferimento (2026-11-30)

As animações que o usuário baixou do Mixamo (pasta `game/dead`, fora do Git) foram passadas para o nosso esqueleto e ligadas no jogo. Junto, o **Blood Impact Effect** pedido: marca de ferimento no corpo e **sangue escorrendo** do ferimento até o chão, com poça.

## Como chegam ao jogo
1. `Modelos/animacoes/mixamo_transferir.py` (Blender): cada osso do Mixamo dá a mesma rotação no mundo ao nosso osso (os dois esqueletos nasceram do Y Bot, mesma pose de repouso); o quadril leva o deslocamento. Ossos só nossos (`spine_04`, torção) ficam parados em relação ao pai.
   - Duas animações deitadas (Gemendo e Sem fôlego) vinham com o corpo 0,9 m acima do chão: o script encosta no chão.
   - O laço da agonia (`Contorcendo`) começa exatamente onde a queda (`QuedaOmbro`) termina — maior diferença de junta 9 cm, então o corpo não "pula" na troca.
   - Saída: `Modelos/Export/AS_Mortes.fbx` e `Modelos/animacoes/dados/Mortes.blend`.
2. `EmpiresAtWar/Scripts/import_mortes.py` → `/Game/Personagem/Mortes` (pasta própria; o `import_combate.py` apaga a pasta Combate inteira).
3. Conferência em bonecos de palito: `Referências/imagens/mortes_mixamo/` (de lado e de frente, 8 quadros cada).

## As 15 animações
| Nossa | Mixamo | Uso no jogo |
|---|---|---|
| `AS_Morte_Frente` | Standing React Death Forward | golpe/tiro **pelas costas**: cai de frente |
| `AS_Morte_Costas` | Standing React Death Backward | golpe/tiro **de frente**: cai de costas |
| `AS_Morte_Esq` / `AS_Morte_Dir` | Standing React Death Left / Right | empurrado para a esquerda / direita |
| `AS_Morte_Agachado` | Crouch Death | agachado, golpe de frente: cai para trás |
| `AS_Morte_AgachadoCabeca` | Death Crouching Headshot Front | agachado, golpe por trás: cai para a frente |
| `AS_Agonia_QuedaOmbro` | Shoulder Hit And Fall | começo da agonia (cai de costas) |
| `AS_Agonia_Contorcendo` | Writhing In Pain | agonia (laço, deitado se contorcendo) |
| `AS_Agonia_Queda`, `_Gemendo`, `_Convulsao`, `_SemFolego`, `_Morrendo` | Falling Down, Laying Moaning, Convulsing, Laying Breathless, Dying | importadas, ainda sem uso (variações) |
| `AS_Reacao_Agachado`, `AS_Reacao_AjoelhadoCostas` | Hit Reaction, Rifle Kneel Hit To Back | importadas, ainda sem uso (reação sem morrer) |

## Regras no jogo
- **Morte rápida por direção (360°):** o servidor escolhe pela direção para onde o golpe/bala **empurra**, no referencial do soldado (frente/trás/lados); agachado escolhe entre cair para trás ou para a frente. Vale para golpes e tiros no **tronco, braços e pernas**.
- **Cabeça e pescoço continuam na física** (ragdoll): degola e cabeça esfacelada precisam do corpo solto. Tiro no pescoço segue com a morte própria (artéria).
- **Agonia (membro arrancado, 10 s):** cai com `QuedaOmbro` e se contorce com `Contorcendo` no chão; o membro sai mesmo com o corpo animado (canhão e corte de sabre/machado). No fim dos 10 s ou com o **golpe final**, o corpo **fica mole** (ragdoll a partir da pose em que estava).
- Rede (**não testado com cliente**, só no jogo local): o servidor marca a morte antes do dano (chega junto com o estado). Se no cliente a bala de canhão chegar antes da marca, ele mesmo começa a agonia; se a marca chegar logo depois de ele já ter caído na física (até 0,35 s, sem corte), troca para a animação.

## Marca de ferimento e sangue escorrendo (Blood Impact Effect)
- **Marca no corpo**, presa ao osso (acompanha animação e ragdoll):
  - bala: furo de 2,6 cm;
  - corte: talho de 8 × 1,6 cm, deitado, ou **em pé** no golpe de cima, correndo ou no pulo;
  - estocada: furo largo.
- **Mancha na farda** em volta, comprida para baixo (decal preso ao osso). Some junto quando o osso é arrancado. No casaco vermelho a mancha aparece pouco.
- **Fio escorrendo** na morte: sai 4 cm para fora do ferimento, cai sempre para baixo (de pé, caindo ou deitado), mais forte no tronco, e enfraquece em 14 s. Deixa pingos por onde o corpo passa, e a **poça** cresce embaixo.
  - Não sai na agonia (o coto já jorra), na morte do pescoço, nem no esfacelamento.

![[imagens/testes_mortes/fio_escorrendo_costas.png]]
![[imagens/testes_mortes/fio_escorrendo_frente.png]]

## Testes (2026-11-30, fotos em `Referências/imagens/testes_mortes/`)
| Caso | Resultado |
|---|---|
| Tiro de frente | `AS_Morte_Costas` ✔ (`morte_costas.png`) |
| Tiro nas costas | `AS_Morte_Frente` ✔ |
| Tiro pela esquerda do soldado | `AS_Morte_Dir` ✔ |
| Tiro pela direita do soldado | `AS_Morte_Esq` ✔ |
| Agachado, tiro de frente | `AS_Morte_Agachado` ✔ (`morte_agachado.png`) |
| Canhão na perna | agonia animada, perna arrancada, 10 s, corpo mole ✔ (`agonia_canhao.png`) |
| Sabre no braço | agonia animada, braço arrancado, 10 s, corpo mole ✔ (`agonia_sabre.png`) |
| Fio escorrendo + poça | ✔ (fotos acima) |
| Sabre de frente / pelas costas (corpo a corpo) | `AS_Morte_Costas` / `AS_Morte_Frente` ✔ |
| Golpe final na agonia | ✔ 2,3 s depois da queda: "golpe final" e corpo mole (vale colado no corpo, até 80 cm, de qualquer lado) |

- **Não testado:** marca de ferimento **de perto** (vista só de longe: furo nas costas, talhos escuros na calça branca); mancha na farda (decal) no corpo; pistola à queima-roupa e mosquete na cabeça (a mira automática não acertou a cabeça); renascer depois do corpo mole; a morte do próprio jogador vista da câmera dele.
- **Reforço (não era erro do jogo):** nos testes com `-EAWArma=Mosquete` o soldado fica com o **sabre** na mão e o mosquete atira pelo teste, por isso a cabeça não esfacelava. Agora qualquer arma de fogo que não seja pistola conta como mosquete. Ainda falta ver `gore=2` e "cabeca esfacelada" no log.
- **Contundente** (soco, coronhada sem baioneta, chute): sem talho e sem fio de sangue.
- **Opções de teste novas:**
  - `-EAWBotGiro=graus`: bot parado e virado (0 de frente, 180 de costas, 90/−90 de lado);
  - `-EAWBotAgachado`: bot agachado;
  - `-EAWMirarOsso=osso`: tiro automático mira esse osso;
  - `-EAWCamNoBot`: câmera ao lado do bot, sem a fumaça do tiro na frente.

## Pendências
- Os ossos de torção não são aplicados nessas animações (tocam fora do nosso AnimInstance) — conferir pulso/antebraço numa foto de perto.
- Variações: sortear `Gemendo`/`Convulsao` no fim da agonia; reações agachado sem morrer.
- Morte por direção para estocada e chute (a referência tem).
- Licença do Mixamo para uso comercial: conferir antes do lançamento.
