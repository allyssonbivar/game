---
tags: [referencia, animacao, mixamo, morte]
atualizado: 2026-11-30
---
# Mixamo — mortes por direção e agonia no chão (lista para o usuário baixar, 2026-11-30)

Pesquisa feita no site do Mixamo (sem login, só os nomes e descrições). **Nome no Mixamo** → descrição do site. No Mixamo vários itens têm o mesmo nome ("Dying"); por isso a descrição está junto — procure pelo nome e confira a descrição.

## Morte rápida por direção (de onde vem o golpe/tiro) — conjunto principal
| Direção (cai para...) | Nome no Mixamo | Descrição |
|---|---|---|
| Golpe de trás → **cai de frente** | **Standing React Death Forward** | Death Falling Forwards |
| Golpe de frente → **cai de costas** | **Standing React Death Backward** | Death Falling Backwards |
| Golpe da direita → **cai para a esquerda** | **Standing React Death Left** | Death Falling To The Left |
| Golpe da esquerda → **cai para a direita** | **Standing React Death Right** | Death Falling To The Right |

## Mais opções por direção
- **Com mosquete/arma longa (rifle):** `Death From The Front` (Rifle Death From The Front), `Death From The Back` (Rifle Death From The Back), `Death From Right` (Rifle Death From Right Side), `Death From Front Headshot` (tiro na cabeça de frente), `Death From Back Headshot` (tiro na cabeça por trás), `Death Crouching Headshot Front` (agachado, tiro na cabeça), `Rifle Death` (morrendo em pé segurando o rifle), `Rifle Run To Dying` (levando tiro correndo).
- **Com espada:** `Two Handed Sword Death` (duas versões: Falling Back Death / Falling Forward Death), `Sword And Shield Death` (duas versões: falling forward / falling back).
- **Com arco (servem de variação):** `Standing Death Forward 01/02`, `Standing Death Backward 01`, `Standing Death Left 01/02`, `Standing Death Right 01/02`.
- **Quedas gerais:** `Falling Back Death` (Dying Falling Backward), `Falling Forward Death` (Dying Falling Forward), `Flying Back Death` (**voando para trás** — explosão/canhão), `Dying Backwards` (tiro no peito caindo de costas), `Death` (Death From Standing Idle).
- **Caindo de joelhos ("Dying"):** Dying Shot To The Chest Falling On Two Knees; Dying Shot To The Head Falling On Two Knees; Dying Shot To Back Of Head Falling On Two Knees; Dying Rear Impact Falling On Two Knees; Dying Front Head Impact To Two Knees; Dying With Front Impact/Hit To The Head And Fall On One Knee; Death Hit From The Back Falling On One Knee.
- **Explosão:** `Dying` — Explosion From Behind.
- **Agachado:** `Crouch Death` (Dying From A Crouched Position).

## Morte agachado (pedido do usuário)
> No jogo **não se atira deitado, só agachado** (usuário, 2026-11-30) — `Prone Death` fica de fora.
O Mixamo tem poucas mortes partindo de agachado (buscas: crouch death, crouching death, kneeling death, crouched dying, crouch hit, kneel):
| Nome no Mixamo | Descrição | Uso |
|---|---|---|
| **Crouch Death** | Dying From A Crouched Position | morte agachado (geral) |
| **Death Crouching Headshot Front** | Rifle Death Crouched From Headshot Front | agachado com o mosquete, tiro na cabeça de frente |
| **Hit Reaction** (rifle, agachado) | Hit Reaction From Rifle Crouched | reação ao tiro agachado (não morre) |
| **Rifle Kneel Hit To Back** | Rifle Kneeling Getting Hit To Back | ajoelhado com o rifle, atingido nas costas |
- **Não há as 4 direções agachado.** Sugestão: usar as duas acima e, para os outros lados, o corpo solto (ragdoll) partindo da pose agachada com o empurrão na direção do golpe/tiro (a física faz cair para o lado certo).

## Agonizando no chão (membro arrancado, 10 s)
| Nome no Mixamo | Descrição | Uso |
|---|---|---|
| **Writhing In Pain** | Laying On Back Writhing In Pain | **principal**: deitado de costas se contorcendo de dor |
| **Laying Moaning** | Laying Squirming And Moaning | deitado se mexendo e gemendo |
| **Dying** | Laying On The Ground Dying | morrendo deitado no chão (fim da agonia) |
| **Convulsing** | Convulsing On The Ground | convulsão no chão |
| **Laying Breathless** | Laying While Breathless Idle | sem fôlego deitado (agonia fraca, no fim) |
| **Knocked Out** | Knocked Out Falling To Back / To Stomach | queda até o chão (de costas / de bruços) |
| **Shoulder Hit And Fall** | Hit In The Shoulder And Falls To The Ground | atingido no ombro e cai (braço arrancado) |
| **Falling Down** | Knocked Over And Falling To The Ground | derrubado até o chão |
| Rastejar (vários) | Crawling Forward Reaching With Left Hand; Frantically Crawling Backwards On Stomach; Crawling Forward On Hands And Knees | rastejar ferido (ideia para depois) |
| Ferido em pé | `Injured Hurting Idle` (segurando a perna), `Injured Stumble Idle`, `Injured Walk` | ferido ainda de pé (ideia para depois) |

## Como baixar (sugestão)
- Formato **FBX Binary**, **30 fps**, **sem redução de quadros** (Keyframe Reduction: none); personagem padrão do Mixamo (Y Bot) serve.
- Marque **In Place** quando a opção aparecer.
- Guardar numa pasta fora do Git, por exemplo `Desktop\Projeto\game\referencia\mixamo\`.
- Depois o Claude **redireciona** (retarget) para o nosso esqueleto (nomes nossos + `spine_04` + ossos de torção).
- **Licença:** conferir os termos atuais do Mixamo/Adobe para uso comercial antes do lançamento (pendência já anotada no cofre).

## Por que não da referência
- As mortes com membro cortado da referência (`3p_death_L/Rarm/legdecap`) são **sobreposições** para tocar em cima do corpo solto (as pernas sobem e o corpo fica no ar; a física é que derruba). O "agonizar" dela (`dyingidle01`) é **de joelhos encurvado** — não combina com perna arrancada. Por isso a agonia no chão vem do Mixamo.

## Situação (2026-11-30)
- Baixadas pelo usuário em `game/dead`, passadas para o nosso esqueleto e ligadas no jogo → [[Mortes animadas e agonia (Mixamo)]].
