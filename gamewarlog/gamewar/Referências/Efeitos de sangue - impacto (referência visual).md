---
tags: [referencia, efeitos, sangue]
atualizado: 2026-11-30
---
# Efeitos de sangue no impacto (Blood Impact Effect) — referência visual do usuário, 2026-11-30

> **Decisão do usuário:** só documentar agora; **como fazer** fica para a próxima prioridade (a definir junto).
>
> **Atualização (2026-11-30, pedido do usuário):** feito o **fio escorrendo** do ferimento até o chão com poça, a **marca de ferimento** no corpo e a **mancha na farda** nas mortes → [[Mortes animadas e agonia (Mixamo)]]. O resto da lista abaixo continua para depois.

Imagens em `Desktop\Projeto\game\splater` (cópia em `Referências/imagens/sangue/01–04.png`). São **referência visual** (estilo, quantidade, forma), feitas num boneco de teste; não copiar arquivos, texturas ou malhas de pacote nenhum — o nosso é feito do zero (ou um pacote com licença conferida, se o usuário decidir).

![[imagens/sangue/01.png]]
![[imagens/sangue/02.png]]
![[imagens/sangue/03.png]]
![[imagens/sangue/04.png]]

## O que cada imagem mostra
| Imagem | Efeito | Como é |
|---|---|---|
| 01 esquerda | **Explosão da cabeça** ("Brain Burst") | Jato grande para cima e para os lados saindo do pescoço: **filetes longos** (fios de sangue esticados), gotas grossas e névoa; respingos caem no peito e nos ombros. |
| 01 direita | **Pescoço jorrando** ("Head Drip") | Coluna de sangue mais vertical e estreita saindo do coto, fios finos que sobem e se abrem; o peito fica manchado. |
| 02 | **Sangramento em fio** ("Drip") em 3 níveis: **forte / médio / fraco** | Um fio contínuo escorrendo do ferimento (peito) até o chão, mais grosso no forte; **poça** no chão que cresce (grande, média, pequena); respingos no corpo e nas pernas. Soldado ajoelhado. |
| 03 | **Estocada** ("Stab") | Golpe que atravessa o tronco: **borrifo em leque** saindo pelo lado oposto ao golpe (filetes longos na direção da lâmina), respingos no atacante e no chão (gotas espalhadas). |
| 04 cima | **Tiro/golpe na cabeça** com o soldado de joelhos | Explosão de filetes para trás e para cima a partir da cabeça. |
| 04 baixo | **Impacto no tronco caindo para trás** | Borrifo lateral em leque saindo do peito para as costas e para o lado, o corpo caindo com os braços abertos. |

## O que já temos hoje (`Effects/EAWBloodFX`)
- `Burst`: gotas na direção do golpe (mais na cabeça/pescoço), com manchas onde caem.
- `Jet`: jato pulsante do coto (desmembramento) por 1,6 s e da peça solta por 0,7 s.
- `Pool`: poça que cresce embaixo do corpo.
- Manchas (decals) no chão e no corpo; véu vermelho na tela; `-EAWSemSangue` desliga tudo.
- Tipos de partícula: risco (`Streak`), gota (`Drop`), névoa (`Mist`).

## O que falta para chegar no nível das imagens (para decidir na próxima prioridade)
- **Filetes longos e grossos** (fios de sangue esticados, como fluido): hoje são riscos curtos. Precisa de partículas em fita (ribbon) ou malhas de "fio" que esticam com a velocidade.
- **Fio contínuo escorrendo** do ferimento até o chão (Drip), com 3 intensidades pela gravidade do ferimento, ligado à vida que falta.
- **Saída pelas costas** na estocada que atravessa (o borrifo sai do lado oposto, na direção da lâmina).
- **Respingos no atacante** e no próprio corpo (manchas na farda nos pontos atingidos).
- **Explosão da cabeça** completa (junto com a "cabeça que esfacela" e o golpe contundente da referência — `bCanHeadExplode`).
- Volume por tipo de golpe/arma (corte, estocada, contundente, bala, canhão) e por região (cabeça/pescoço mais forte).
- Opções: **Niagara** feito do zero (partículas com colisão no chão gerando manchas) ou **pacote pronto** com licença conferida para uso comercial. Decidir com o usuário.
