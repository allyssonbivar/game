---
tags: [ideia, combate, fisica, multiplayer]
atualizado: 2026-11-30
---

# Reação a explosão e empurrão (direcional) — documento do usuário, 2026-11-30 — **só documentado**

> **Decisão do usuário (2026-11-30): só documentar — não implementar agora.**

Fonte: PDF do usuário `Directional Explosion Reaction & Knockback System` (cópia em `Referências/documentos/`). Resumo com as nossas palavras e como encaixa no que já temos.

## O que o sistema faz
Quando uma **granada** (ou outra explosão: obus do canhão) estoura perto, o jogo:
1. **Detecta a explosão** e onde ela aconteceu.
2. **Dano em raio:** acha os soldados dentro do raio e calcula o dano (diminui com a distância; obstáculo no meio protege).
3. **Direção do impacto:** vetor da explosão até o soldado, comparado com a frente e o lado dele (produto escalar) → frente, trás, esquerda ou direita. Cuidado com o sentido: a reação mostra **de onde veio a força** (explosão na frente → o corpo é jogado para trás).
4. **Reação direcional:** escolhe a animação do lado certo.
5. **Empurrão (knockback):** impulso físico no corpo (no `CharacterMovement`, o `LaunchCharacter`).
6. **Ragdoll:** quando a força é grande (queda ou morte), passa o corpo para a física.

## Animações que precisa (nomes nossos, padrão do projeto)
| Resultado | Nome sugerido no projeto | Quando |
|---|---|---|
| Frente | `AS_Explosao_Frente` | explosão à frente |
| Trás | `AS_Explosao_Tras` | explosão atrás |
| Esquerda | `AS_Explosao_Esq` | explosão à esquerda |
| Direita | `AS_Explosao_Dir` | explosão à direita |
| Queda | `AS_Explosao_Queda` | perde o equilíbrio e cai |
| Morte | `AS_Explosao_Morte` | a explosão mata (pelas regras de dano) |

## Força pela distância (valores a testar no jogo)
| Faixa | Reação |
|---|---|
| Muito perto | empurrão forte; pode matar (depende do dano e das regras) |
| Perto | reação forte, queda ou ragdoll |
| Média | reação do lado certo e desequilíbrio |
| Longe | reação leve ou nada |
A distância sozinha não decide a morte: contam o dano, obstáculos e proteção.

## Multiplayer
- O **servidor** decide a explosão, quem foi atingido, o dano e o resultado.
- Os clientes recebem esses dados e só **mostram** a mesma reação (animação, partículas, câmera, som).
- Ragdoll: decidir como sincronizar (hoje cada máquina simula o seu; o servidor manda a direção e a força).

## Como encaixa no nosso jogo (sugestão do Claude)
- **Já temos:** reação de 4 lados ao levar golpe e atordoado de 4 lados (2026-11-29), ragdoll com empurrão e mistura parcial de física no tronco (`SetAllBodiesBelowPhysicsBlendWeight`), e a escolha de lado por produto escalar no combate.
- **Faz par com:** [[Canhão - dados físicos]] → os 3 níveis do obus (direto < 1,5 m, próximo 1,5–6 m, distante 6–25 m) são exatamente as faixas deste documento. Fazer **um sistema só** para granada e obus.
- **Faltam:** as granadas (a imagem do nível gráfico mostra o espaço de granada no HUD), as 6 animações, o tremor de câmera/zumbido do nível distante, e levantar do chão depois da queda.
- **Quando:** junto com o canhão e as mortes por mosquete/pistola; depois das animações da prioridade de 2026-11-30.

## Fontes de impacto da época (pedido do usuário, 2026-11-30)
O sistema vale para tudo o que empurra ou derruba o soldado no campo napoleônico, não só para a granada de mão.

| Tipo | Explode? | Como empurra | Níveis |
|---|---|---|---|
| **Bala de canhão (bala rasa, maciça)** | **Não** | pela **linha da trajetória**: quem está na linha leva a bala; ao lado, o vento da bala e a terra jogada; ricocheteia no chão e segue | direto (na linha) → desmembra/destrói; próximo (~1 m da linha) → jogado, ferido, sem equilíbrio; distante → susto, poeira, som |
| **Granada de obus (bala oca do obus)** | Sim (espoleta de tempo) | em **círculo** em volta do ponto da explosão, com estilhaços de ferro | direto < 1,5 m; próximo 1,5–6 m; distante 6–25 m (a testar) |
| **Granada de mão da época** | Sim (pavio) | em círculo, menor que a do obus | mesmas faixas, raios menores (a testar) |
| **Metralha (lata de balas do canhão, de perto)** | Não | cone de bolinhas: usa os ferimentos de bala que já temos | sem empurrão grande; reação de bala |

### Bala de canhão
- Dados já medidos: [[Canhão - dados físicos]] (Gribeauval 12 libras: 5,88 kg, ~390 m/s, ricochete) e [[Canhão britânico - dados físicos]] (6, 9 e 12 libras).
- A direção da reação vem do **lado da trajetória** em relação ao soldado (não de um ponto de explosão): bala passando pela direita → reação/queda para a esquerda.
- Bala quase parada rolando ainda quebra pé e canela (perna arrancada, soldado cai vivo).
- Efeitos: terra e grama voando no quique, marca no chão, a bala fica no chão.

### Granada de mão da época
- **Como era:** esfera **oca de ferro fundido** cheia de **pólvora negra**, com um **pavio/espoleta** de madeira acesa por uma mecha antes de jogar. No período napoleônico era usada sobretudo em **cerco e defesa de muros e trincheiras** (os "granadeiros" já tinham quase só o nome).
- **No jogo (sugestão):** acender o pavio leva um instante e o **tempo do pavio varia** um pouco (pode estourar antes ou depois); a granada **quica e rola** no chão; dá para fugir ou chutar para longe; estoura com **estilhaços de ferro** e muita **fumaça branca** da pólvora negra.
- **Peso, diâmetro, alcance do arremesso e tempo do pavio:** valores ainda **a conferir em fonte histórica** antes de pôr no jogo (como foi feito para mosquetes e canhões).
- Espaço no HUD da imagem de alvo: "granada 1".

### Granada de obus
- Bala **oca** atirada pelo **obus** (canhão curto, tiro curvo), com espoleta de tempo cortada antes do tiro; explode no ar ou no chão.
- Dados a levantar junto com o canhão (obus francês e britânico da época).

### Para todas
- **Um sistema só** no código: a origem diz se é **ponto** (granada de mão, obus) ou **linha** (bala rasa), e o resto (dano, direção, reação, empurrão, ragdoll, câmera, som) é o mesmo.
- Nível distante: tremor de câmera, zumbido e som abafado por 2–4 s, poeira caindo (já anotado nas ideias do canhão).

## Onde procurar animações prontas (dica do usuário, 2026-11-30)
- "Você também pode procurar conjuntos de animações no **Mixamo** e **ActorCore**."
- Termos de busca do documento: *Directional Explosion Hit Reaction*, *4 Directional Hit Reaction*, *Explosion Knockback Animation*, *Military Soldier Blast Reaction*, *Explosion Death Animation*, *Ragdoll Physics Transition*, *Directional Damage Animation*.
- **Antes de usar (combinados):**
  - conferir a **licença** de cada pacote para uso comercial num jogo vendido por acesso (o cofre já tem "licença do Mixamo: confirmar antes do lançamento");
  - o nosso esqueleto tem nomes do padrão Unreal + `spine_04` e ossos de torção (2026-11-30): animações do Mixamo/ActorCore precisam ser **redirecionadas** (retarget) para ele;
  - a regra da referência continua: do Chivalry só estudo; o que vier de Mixamo/ActorCore só entra com licença conferida.
