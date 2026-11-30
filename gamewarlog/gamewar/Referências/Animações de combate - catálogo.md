---
tags: [referencia, animacao, combate]
atualizado: 2026-11-28
---
# Animações de combate — catálogo das referências (só estudo)

Fontes (2026-11-28): `Desktop\Projeto\game\referencia\ModelosAnimacoes` (conjuntos PSA/PSK de um jogo medieval de outra empresa) e o relatório `referencia\relatorio\relatorio_teste\index.html` (nomes, quadros, fps e duração de cada sequência). Código de estudo: `referencia\Classes1..3`.
**Regra ([[Combinados]]):** nada de curvas, poses ou malhas deles entra no jogo; os **nomes também não** — usamos os nossos (`AS_<Arma>_<Golpe>`). Daqui só tiramos a **lista de movimentos**, a **organização em fases** e a **faixa de tempos**.

## Como as referências organizam um golpe
Cada golpe vem em **3 pedaços**, mais as **pontes** entre golpes:
| Pedaço | Função | Tempo típico (1 mão) |
|---|---|---|
| preparação | levar a arma para trás (pode fintar) | 0,30–0,63 s |
| golpe | a lâmina corta (dano ligado) | 0,24–0,30 s |
| recuperação | volta à guarda | 0,60–0,80 s |
| ponte de combo | do fim do golpe direto à preparação do próximo | 0,30–0,67 s |
| ponte para a defesa | cancela o golpe e levanta a guarda | 0,17–0,30 s |

- Todos a ~30 fps (29–36). Nenhum tem *root motion*: o deslocamento é do código.
- **Combo alterna o lado:** o 1º corte horizontal vem de um lado e o 2º (versão "de combo") do outro; o mesmo para o golpe de cima (o 2º vem na diagonal do outro lado).
- **Pontes** existem de cada golpe para cada outro golpe e de cada golpe para a defesa.
- Golpe correndo e chute/empurrão são de **corpo inteiro** (pernas também); o resto é só tronco e braços.

## Tipos de ataque (todas as armas brancas)
| Tipo na referência | Nosso nome | O que é |
|---|---|---|
| corte horizontal 1 | `Corte_Esq` | da direita para a esquerda |
| corte horizontal de combo | `Corte_Dir` | da esquerda para a direita (revés) |
| de cima 1 | `DeCima` | de cima para baixo, lado direito |
| de cima de combo | `DeCima_Esq` | diagonal de cima, vindo do lado esquerdo |
| estocada | `Estocada` | ponta para a frente |
| golpe correndo | `Correndo` | corte de cima sem parar a corrida |
| empurrão/chute | `Chute` (já temos) | quebra a guarda |
| pontes | `Combo_<A>_<B>`, `<A>_Defesa` | ver acima |
| (lança) estocada alta / baixa / pancada | `Estocada_Alta`, `Estocada` (cintura), `DeCima` | arma de haste com as duas mãos |
| (desarmado) jab, direto, ganchos, de cima | `Soco_Esq`, `Soco_Dir`, `Gancho_Esq`, `Gancho_Dir`, `DeCima`, `DeCima_Esq` | punhos fechados |

## Tipos de defesa e reação
| Tipo na referência | Nosso nome | O que é | Tempo |
|---|---|---|---|
| levantar a guarda + voltar | `Parry` (já temos) | janela de defesa | 0,17–0,44 s |
| impacto na guarda (alto, esq., dir., estocada) | `Defesa_Alta`, `Defesa_Esq`, `Defesa_Dir`, `Defesa_Estocada` | a arma do outro bate na nossa guarda; recuo curto | 0,27–0,59 s |
| golpe aparado | `Bloqueado` (já temos) | quem atacou ricocheteia | 0,63–0,80 s |
| guarda quebrada | `Defesa_Quebrada` | defendeu sem fôlego: recua aberto | 0,77–1,17 s |
| desvio | `Desvio` | joga a lâmina do outro para fora | 0,37 s |
| atordoado (frente, trás, esq., dir.) | `Atordoado_Frente/Tras/Esq/Dir` | depois do chute/empurrão | 0,77–1,17 s |
| reação a golpe (4 quadrantes) | `Reacao_Frente/Tras/Esq/Dir` | foi atingido e continua de pé | 0,27–0,80 s |
| esquiva (frente, trás, esq., dir.) | `Esquiva_Frente/Tras/Esq/Dir` | passo rápido; o código move o corpo | 0,44–0,97 s |

## Duração por família (segundos, mín–máx)
| Família da referência | prep. | golpe | recup. | combo | p/ defesa | impacto na guarda | guarda quebrada |
|---|---|---|---|---|---|---|---|
| espada 1 mão | 0,30–0,63 | 0,24–0,30 | 0,60–0,80 | 0,30–0,67 | 0,17–0,30 | 0,27–0,30 | 0,97 |
| adaga | 0,27–0,40 | 0,17–0,34 | 0,50–0,93 | 0,30–0,60 | 0,17–0,30 | 0,27–0,30 | 0,97 |
| machado 2 mãos | 0,60–0,67 | 0,27–0,40 | 0,63–0,90 | 0,27–0,63 | 0,14–0,27 | 0,50–0,59 | 0,87 |
| lança | 0,54–0,79 | 0,21–0,38 | 0,75–1,04 | 0,30–0,75 | 0,17–0,26 | 0,34–0,46 | 1,17 |
| desarmado | 0,27–0,47 | 0,07–0,34 | 0,57–0,93 | 0,20–0,30 | 0,11–0,20 | 0,27–0,30 | 0,97 |
Lição: **arma leve = preparação curta**, arma pesada = impacto na guarda mais longo (o peso empurra). Os nossos golpes continuam "só um pouco mais rápidos que hoje" ([[Combinados]]).

## Câmera (o que o código de estudo mostra)
- **1ª pessoa:** a câmera fica num **socket da cabeça de um corpo inteiro de 1ª pessoa** (não em braços soltos). Ela segue a cabeça da animação, mas a **rolagem é zerada** (o horizonte não tomba).
- As animações de 1ª pessoa são **outro conjunto**, com os mesmos nomes das de 3ª pessoa, feitas para aparecer na tela.
- Cada golpe tem **animação de câmera** própria (um tranco na preparação e outro no golpe, inclusive nos combos).
- **3ª pessoa:** câmera atrás, à direita e acima, ~222 / 41 / 40 unidades, com teste de parede.
- Ao morrer, a câmera fica parada e **olha para a cabeça** do corpo caído.
- **O nosso hoje:** câmera fixa no corpo (158 cm, 6 cm à frente; braços de 1ª pessoa com X −14, Y +10, Z +14, 14° para baixo, FOV 95). As `_FP` são feitas para essa câmera (`to_cam`/`measure_fp` na `eaw_lib`). Seguir a cabeça (como a referência) daria mais peso, mas pode enjoar e mexer na mira — **fica como sugestão** em [[Próximos passos]].

## O que fica de fora (pedido do usuário, 2026-11-28)
Escudos (pequeno, médio, grande, pavês), arco, besta, funda, armas de arremesso (faca, machado, dardo, potes), máquinas de cerco, execuções, bandeira e grito de guerra.
Famílias que **não existem** no nosso jogo (espada de 2 mãos, machado de 2 mãos, alabarda, bastão, mangual) servem só como estudo de tempo: os **tipos** de golpe e defesa delas são os mesmos e entram nas nossas armas.

## Nossas armas × família da referência
| Nossa arma | Estuda a família |
|---|---|
| Sabre / espada | espada 1 mão |
| Faca | adaga |
| Machado (1 mão) | espada 1 mão + machado (peso, arco largo) |
| Mosquete com baioneta | lança (estocadas com as 2 mãos) |
| Desarmado | desarmado |

Resultado das animações feitas: [[Testes de animação]] e sessão [[2026-11-28]].

## Quedas e atordoamento (referência, só estudo — pedido do usuário, 2026-11-29)
Ficam como referência de estudo. **Não são copiadas**: o que fizermos é com o nosso rig e nomes próprios.
- `3p_common_knockdown` (0,73 s): queda para trás. Deslocamento de raiz -65,6 (unidades da referência, provavelmente cm): o corpo é empurrado para trás e cai.
- `3p_common_fallidle` (0,80 s): pose caído no chão, o que o corpo mostra depois da queda.
- `3p_1hsharp_dazed*` (0,8 a 1 s): cambalear depois de um golpe, uma animação por lado (frente, trás, esquerda, direita).
- Não tratadas aqui: `3p_common_kickfire` (2,83 s), que não é chute de combate; `3p_1hsharp_kick` tem duração zero (só pose).

## Cabeça que explode (referência, só estudo — pedido do usuário, 2026-11-29)
Flag `bCanHeadExplode` (em `AOCDamageType`). Na referência (`Classes1\AOCPawn.uc`, `HandleBluntHit`):
- Vale só para o tipo de dano com `bCanHeadExplode` ligado (golpe de pancada, não corte). A lista exata dos tipos não veio na cópia.
- **Golpe que mata e atinge o pescoço:** solta a junta do pescoço, esconde o osso do pescoço, cria a partícula de explosão da cabeça no crânio e toca o som de explosão.
- **Golpe que não mata:** só o capacete sai.
- Projétil na cabeça: só conta como pontuação (headshot), sem explosão.
- Efeito de partícula e sem animação própria: a cabeça some e o corpo fica.
- **Quem chama a função** (`AOCPawn.uc`): (a) em todo golpe que atinge e não é aparado (linha ~4341), com `bKillingBlow` = morreu e sem capacete; (b) na morte por decapitação (linha ~8038, `bKillingBlow = true`), quando o golpe deixou a string de dano `&`.
- **Quais golpes têm a flag:** o código só checa `DamageType.default.bCanHeadExplode`. Os valores ficam nas propriedades padrão dos tipos de dano (`AOCDmgType_*`), e a cópia da referência não traz essas propriedades. Por isso não consigo listar os golpes daqui.
- Pela ordem do código, a decapitação com `&` vem de golpe de corte no pescoço (sem estocada, de tipo com `bCanDecap`), não de projétil.
