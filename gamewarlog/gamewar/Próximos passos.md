---
tags: [planejamento]
atualizado: 2026-11-30
---
# Próximos passos

## Prioridade do usuário (2026-11-30) — vale antes das listas abaixo
**Erros vistos pelo usuário jogando:**
- [x] **Chute dobrando a perna** (2026-11-30: chute novo pela referência, joelho para em 158°, pernas entram rápido no jogo) — conferir jogando.
- [x] **Sequência de golpes travando** (2026-11-30: transições na proporção do 1º golpe + clique guardado quando não pode encadear) — conferir jogando.
- [ ] Ombro da farda: placas em degrau (gola, lapela, alça) e axila amassada — forma da malha; uniforme modular (ou arredondar se o usuário pedir).

**Ordem:**
1. [x] **Ossos novos no esqueleto:** `spine_04` e os ossos de torção do braço e do antebraço (`upperarm_twist_l/r`, `lowerarm_twist_l/r`). Corrigem a torção do antebraço de 130–178° que ainda aparece em todas as armas. (2026-11-30: feitos sem mover juntas antigas; giro calculado no jogo — ver [[2026-11-30]].)
   - [ ] **Decidir:** mover as juntas antigas para as frações da referência (coluna 17/35/53/72%, cotovelo 64%) — muda alcance, 1ª pessoa e mosquete.
   - [ ] Usar o `spine_04` nas animações (hoje parado): curvas da coluna da referência em 4 segmentos.
2. [x] **Malha do personagem cheia de quinas/arestas:** (2026-11-30: faces chapadas suavizadas, quina só acima de 60°, nos 4 LODs; lapelas em degrau ficam para o uniforme modular) normais e suavização (smoothing) no corpo em T-pose.
3. [~] **1ª pessoa ainda na câmera antiga:** (2026-11-30: chute, golpe correndo e golpe no pulo refeitos pela referência; especial **congelado** — sem especial, como a referência, código comentado) golpe especial, golpe correndo, golpe no pulo e chute (faca, sabre, machado e punhos). Com a câmera na cabeça podem sair fora do quadro.
4. [x] **Baioneta (mosquete no corpo a corpo):** (2026-11-30: golpes, reações, bloqueado e guarda quebrada pela lança; pegada pelo ombro girado, cotovelos da referência e mão livre no cano) golpes e defesas ainda no gerador antigo; passar pela referência (lança).
5. [x] **Correr em outras direções** (2026-11-30: andar 8 dir, correr com diagonais, agachado com todas as armas e pulo em 4 partes, tudo pela referência — conferir jogando) (diagonal, para trás), **agachar** e **pular** pela referência. Hoje só correr para a frente está feito.
6. [x] **Manga do sabre** (2026-11-30: braço nunca a menos de 14 cm da câmera; era 0,9 cm no golpe de cima pela esquerda) aparecendo num quadro da preparação em 1ª pessoa.
7. [x] **Sombra do corpo em 1ª pessoa:** (2026-11-30: confirmada em foto — corpo inteiro, sabre e mão livre na sombra) conferir; na referência a mão livre aparece na sombra.

**EM ANDAMENTO (2026-11-30): Fase 1 "Grande impacto"** — sangue mais real, bala de canhão arrancando braços/pernas, cabeça que esfacela (canhão, pistola à queima-roupa, mosquete, machado, espada), tiros fatais em cabeça/pescoço/peito/abdômen → [[Grande impacto - fase 1 (sangue, canhão, cabeça)]]. Fases 2 e 3: o usuário ainda planeja.

**Feito (2026-11-30):** mortes do Mixamo por direção, agachado e agonia animada + marca de ferimento e fio de sangue escorrendo com poça → [[Mortes animadas e agonia (Mixamo)]]. Falta testar o golpe final na agonia animada e a cabeça esfacelada por tiro.

**Próxima prioridade a definir (usuário, 2026-11-30): efeitos de sangue no impacto** (explosão da cabeça, pescoço jorrando, fio escorrendo em 3 níveis com poça, estocada que atravessa) → [[Efeitos de sangue - impacto (referência visual)]]. Como fazer: decidir junto (Niagara do zero ou pacote com licença).

**Uniformes (decisão do usuário, 2026-11-30):** congelados nos 2 atuais (FR, GB) até animações/física/combate prontos; depois uniforme **modular** e só então outros países. Ver [[Combinados]].

**Ideia documentada (2026-11-30):** reação a explosão e empurrão por direção (granada/obus, 4 lados, queda, morte, ragdoll; animações podem vir do Mixamo/ActorCore com licença conferida) → [[Reação a explosão e empurrão]]. Só documentado.

**Ideia documentada (2026-11-30):** replay de morte cinematográfico (4 câmeras: própria, do atirador, lateral no impacto, câmera lenta) → [[Replay de morte cinematográfico]]. Só documentado.

**Nível gráfico do personagem:** o usuário mandou a imagem do alvo (só o personagem; cenário e HUD da imagem não são tarefa agora) — ver [[Nível gráfico - alvo]].

## Ordem geral (decidida pelo Claude a pedido do usuário, 2026-11-27)
O usuário pediu: "você decide a priorização". Critério: primeiro o que é rápido e já está pronto; depois o que outras tarefas precisam (dependências); por último as novidades grandes.

0. [ ] **Ganhos rápidos** (1 sessão curta): golpes ~15% mais rápidos (receita pronta, ver "Golpes um pouco mais rápidos") + conferir a janela de parry contra os 150 ms da especificação.
1. [ ] **Corpo humano novo a partir do T-pose do usuário (2026-11-28, decisão do usuário — substitui modelar do zero):** passo 1 feito (malha leve, braços esticados, UV, normal map, pesos, poses de teste). Passo 2 feito (dedos separados, polegar, olhos). Passo 3 feito (pele, cabelo rente, sobrancelhas, olhos com íris). Falta: fundo das frestas arredondado, variações por soldado, levar ao Soldado.blend/fardas/Unreal. Ver [[Estado atual]] → "corpo humano novo".
1. [ ] **Cabeça e pescoço humanos** + **chapéus separados** do corpo (FR e GB) + cabeça modelada já em pedaços para **esfacelar** (ver prioridade 1 abaixo). Vem antes porque o esfacelamento, a decapitação melhor e o canhão dependem disso.
2. [ ] **Mãos humanas** + ossos de torção do braço (a especificação pede; hoje é restrição de 50%).
3. [ ] **Movimento não robótico** + teste da **inercialização** com um AnimBP fino (ver "Inercialização com Animation Blueprint"). Junto porque os dois atacam o mesmo problema (trocas duras de animação).
4. [ ] **Desmembramento melhor:** cortar por velocidade da arma (> 850 cm/s) e ângulo (±35°), corte do **antebraço**, e o **esfacelamento** da cabeça com os pedaços do item 1.
5. [ ] **Armas de cada nação** e **tabela única de armas**: Brown Bess (GB) × Charleville (FR), pistola britânica, diâmetros/massas corretos das balas, bala por material (madeira, pedra, metal, água). Ver [[Mosquetes e pistolas - dados físicos]].
6. [ ] **Canhão** (grande): peça e equipe, balística com ricochete (varredura de esfera), dano por região, os 3 níveis (direto, próximo, distante), bala rasa × granada, `-EAWTesteCanhao`. Usa a tabela do item 5 e o gore dos itens 1 e 4. Ver [[Canhão - dados físicos]] e [[Canhão britânico - dados físicos]]; falta a velocidade dos britânicos.
7. [ ] **Polimento:** armas guardadas no corpo (bainha, coldre), decals de sangue melhores (Fab grátis, se a licença permitir), grama amassada por onde as tropas passam, build final com os mapas de grama.

## Ligar as animações novas de combate ao jogo (2026-11-28) — animações prontas, falta o código
As 524 animações estão em `/Game/Personagem/Combate` ([[Estado atual]] → "Todas as animações de ataque e defesa"). O jogo ainda toca as antigas.
- [x] **Faca e machado** com animações próprias (2026-11-29) (hoje usam as do sabre): trocar `AnimCorteEsq`… pela família da arma em `EAWCharacter` (mesmas marcas de tempo, só trocar a sequência).
- [x] **Desarmado** como arma de verdade (2026-11-29: tecla 3) (não existe no `EEAWWeapon`): soltar a arma branca ou perder a arma → punhos; dano de soco baixo, empurrão quebra a guarda.
- [x] **De cima pela esquerda** (`DeCima_Esq`) no combo: o 2º golpe de cima vem do outro lado (como na referência).
- [x] **Impacto na guarda por direção** (`Defesa_Alta/Esq/Dir/Estocada`) quando a defesa segura um golpe; **guarda quebrada** quando a stamina acaba; **desvio** no parry perfeito.
- [x] **Atordoado** de 4 lados depois do chute/empurrão (hoje usa `Bloqueado`), **reação** de 4 lados ao ser atingido de pé (junto com a física que já temos).
- [x] **Esquiva** (Alt; mecânica nova: tecla + direção; a animação não anda, o código move o corpo).
- [x] **Pontes de combo** e **cancelar para a defesa** (`Combo_A_B`, `A_ParaDefesa`) no lugar da mistura de 0,1 s.
- [x] Conferir o golpe especial depois de ligar (150/160, igual) (bug #70: ele não pode mudar).
- [ ] Ver em jogo, jogando: desvio, guarda quebrada, 1ª pessoa da faca/machado/desarmado; decidir as teclas (Alt = esquiva, 3 = desarmado).
- [ ] Mosquete: **mãos presas à arma num ângulo fixo** torcem o pulso nas poses com a arma em pé ou de lado (antigas e novas: até ~179°). Deixar o giro da mão em volta da arma livre (como o `best_hand_c`) e refazer as animações do mosquete.
- [ ] Machado: o impacto do "de cima pela esquerda" sai com o cabo quase deitado (parece estocada) — ajustar com o usuário olhando a vitrine.
- [ ] Faca: pegada invertida (picador de gelo) para a estocada de cima, como a especificação pede — precisa girar o osso `weapon_r` na mão.
- [ ] **Sugestão (câmera):** na referência a câmera de 1ª pessoa segue a cabeça da animação (sem rolar). Testar seguir a cabeça só um pouco (ex.: 30%) nos golpes, para dar peso; hoje é fixa no corpo. O usuário decide.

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

## Golpes um pouco mais rápidos (decisão do usuário, 2026-11-27) — **só documentado, fazer depois**
- [ ] Encurtar os tempos do combate corpo a corpo **um pouco** (~15%). Sabre: preparação 0,45 → **0,38 s**, golpe 0,30 → **0,26 s**, recuperação 0,55 → **0,47 s**; faca, machado, baioneta, combos e contra-ataque na mesma proporção. **O golpe especial não muda.**
- **Como fazer (já testado que compila, depois desfeito a pedido do usuário):**
  - `Combat/MeleeTypes.h`, em `FMeleeWeaponConfig`: `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tempo") float AttackTimeScale = 0.85f;`
  - `Combat/MeleeCombatComponent.cpp`, no começo de `EnterState`: se o estado for `Windup`, `Release` ou `Recovery` **e** a direção não for `Special` → `Duration *= GetConfig().AttackTimeScale;`
  - Um lugar só: vale para todas as armas, combos e contra-ataque; parry, bloqueio, atordoado e o especial ficam iguais. As animações já se ajustam ao tempo do código.
- [ ] Depois de aplicar: conferir o golpe especial (`-EAWAutoEspecial`, 150/160) e os combos (bug #70), e um duelo `-EAWDuelo`.

## Inercialização com Animation Blueprint (ideia, 2026-11-27) — **só documentado**
Pergunta do usuário: usar AnimBP para ter a inercialização do Unreal ("ficar mais perfeito"). Opinião do Claude:
- **O que ganha:** a inercialização (nó *Inertialization* do 4.27) troca de uma animação para outra continuando o movimento que o corpo já tinha, sem o "salto" e sem misturar as duas por 0,1 s. Melhora: golpe que vira defesa, levar golpe correndo, arrancar/frear, finta. É o que a [[Referência - rig, locomoção e combate (especificação)]] recomenda.
- **O que custa:** o nosso animador é todo em C++ (`EAWAnimInstance`: camadas, giro do corpo, agachado, 1ª pessoa, mosquete preso ao quadril). No 4.27 o nó só funciona dentro de um AnimBP (e o pedido de inercialização sai do grafo/C++ por `RequestInertialization`). Passar tudo para AnimBP é trabalho grande e arrisca quebrar o que já está bom.
- **Sugestão:** caminho do meio — criar um **AnimBP fino** cujo pai é o `EAWAnimInstance` (toda a lógica continua em C++) com só o grafo final: pose do C++ → nó *Inertialization* → saída; o C++ pede a inercialização nas trocas de estado (com ~0,15–0,2 s). Testar primeiro só nos golpes do sabre e comparar em vídeo com o atual. Se não valer, volta sem perda.
- Fazer **depois** das prioridades 1–3 (ou junto da 3, "movimento não robótico"). O usuário decide.

- [ ] **Braços de 1ª pessoa altos demais na tela** (visto no multiplayer, 2026-11-29): no combate com baioneta os braços tapam a imagem nas duas laterais e escondem o adversário. Rever a posição dos braços de 1ª pessoa (`FPOffset`/`FPPitch` e os `fp_shift` das animações `_FP`) e conferir com `-EAWVitrine` e no multiplayer.

## Prioridade (pedido do usuário, 2026-11-29)
1. [ ] **Braços de 1ª pessoa altos demais na tela** (visto no multiplayer): ajustar posição e câmera.
2. [ ] **Rigs a fazer (confirmado pelo usuário, 2026-11-29; sem rosto):**
   - [ ] **Coluna:** 1 osso a mais, `spine_04`, entre `spine_03` e `neck_01` (a referência tem 4 segmentos, nós 3).
   - [ ] **Torção do braço:** `upperarm_twist_l` e `upperarm_twist_r`, a 33% do úmero (do ombro para o cotovelo).
   - [ ] **Torção do antebraço:** `lowerarm_twist_l` e `lowerarm_twist_r`, a 33% do antebraço (do cotovelo para o pulso).
   - **Correção (2026-11-29):** lendo a hierarquia da referência, os 2 ossos extras de cada braço **não são juntas novas** de ombro e cotovelo (essas a referência tem iguais às nossas). São **ossos de torção** no meio do braço e do antebraço. Eles também resolvem a torção de pulso das animações medidas da referência (a rotação da mão lá é dividida com o antebraço).
   - Total: **5 ossos**. Os ossos de rosto e de dedos da referência ficam de fora. Os nomes são nossos (padrão `nome_lado`).
   - **Decisão (usuário, 2026-11-29): deixar como a referência.** As juntas ficam nas mesmas frações do comprimento que a referência usa:
     - Coluna (pelve → pescoço): referência em 17%, 35%, 53% e 72%; nosso hoje em 20%, 43% e 70%. Com 4 segmentos, o `spine_04` entra e as juntas vão para essas frações.
     - Braço (clavícula → pulso): referência com ombro em 19% e cotovelo em 64%; nosso hoje tem cotovelo em 59%. Ombro e cotovelo novos vão para essas frações.
     - Efeito: as juntas existentes da coluna e do cotovelo **também se movem** (não só as novas). Isso muda os pesos e as animações, então precisa de nova medição depois (ver [[Testes de animação]]).
   - Pesos: pintados de novo nas regiões afetadas (coluna e braço), porque as juntas existentes também se movem. Depois: reimportar no Unreal, refazer a física e medir as animações de movimento e combate.
3. [ ] **Chute novo** com o rig pronto. Pendente: o usuário decide se copia a queda e os tempos da referência (o cofre proíbe copiar animações).
4. [ ] **Queda e atordoamento** com o nosso rig (referência só estudo: `3p_common_knockdown`, `3p_common_fallidle`, `3p_1hsharp_dazed*`, ver o catálogo).
5. [ ] **Testar no multiplayer**: desvio, guarda quebrada e 1ª pessoa das armas novas.
6. [ ] **Cabeça que explode** (`bCanHeadExplode`, referência anotada): precisa do pacote de tipos de dano para listar os golpes.
7. [ ] **Desmembramento, laceração e força** (por último, pedido do usuário): precisa da lista de golpes da referência e dos números de força.

## Sintetizador de golpes (2026-11-29) — faca feita, falta o resto
- [x] **Decidir a câmera de 1ª pessoa no corpo a corpo** (2026-11-29: seguir a cabeça, feito para a faca): acompanhar a cabeça (como a referência, sem rolar e amortecida) ou parada. Ligado ao item 1 da prioridade (braços altos na tela).
- [ ] 1ª pessoa da faca depois da decisão da câmera.
- [ ] Sabre e machado pelo conjunto de 1 mão da referência; desarmado pelos punhos; mosquete pela lança (mãos presas à arma).
- [x] Exportar e importar no Unreal (faca); golpe especial da faca corrigido (#107, alcance até ~2,5 m); sabre 150 / baioneta 160 iguais.
- [ ] Depois das outras famílias: reimportar e repetir `-EAWAutoEspecial` (faca, sabre, baioneta) e um duelo.
- [ ] Comprimento da lâmina por variante de arma (`C:\gameteste\01_Armas_Brancas`): mesma animação, `AnimBladeLength` diferente.

## Física das animações (2026-11-29, fork)
- [ ] Gerar tudo de novo + exportar + importar no Unreal, para os passos novos dos pés entrarem no jogo (faca, sabre e machado usam o sintetizador).
- [ ] `DeCima_Esq`: equilíbrio no passo para trás (31% fora, referência 15%).
- [ ] Decidir se o golpe de cima e a estocada devem ficar mais rápidos (pico 4,5–8,4 m/s, referência 8,7–13,7): o contato precisaria ficar mais cedo na janela do golpe.

## Modelo de negócio (decisão do usuário, 2026-11-29)
- O jogo não será vendido: será vendido **acesso** (servidor / assinatura). Para direitos autorais isso continua sendo uso comercial — a referência do Chivalry segue só como estudo; tudo que entra no jogo é nosso.
- [ ] Servidor dedicado (hoje testamos com servidor local).
- [ ] Anti-trapaça: manter o servidor decidindo dano, acerto e estado (já é assim no combate).
- [ ] Contas e login de jogador.

## Crítica do usuário com vídeo da referência (2026-11-29) — PRIORIDADE
O vídeo (`game\video.mp4`) serve só para ver o problema; os dados vêm das referências (`ModelosAnimacoes`).
1. **1ª pessoa mal enquadrada:** na referência a arma fica no canto de baixo à direita, em pé, e o braço quase não aparece. No nosso, a manga ocupa a tela nos golpes e a guarda fica no meio. Referências de 1ª pessoa: `ANIM_Dagger\1p_Dagger` (faca), `ANIM_1p_longsword` (sabre), `ANIM_fist\ANIM_1p_fist` (desarmado), `ANIM_spear\ANIM_1p_spear` (mosquete).
2. **Idle sem vida:** a referência balança o tempo todo (`idle01` 101 quadros, `idle02` 160). O nosso usa só o quadro 0 + respiração. Usar a curva inteira do idle.
3. **Troca de arma:** a referência tem `equipdown` / `equipup` (abaixa uma, levanta a outra). O nosso só abaixa a câmera.
4. **Defesa com progresso:** `parryup` → segura enquanto defende → `parryhitH/L/R/S` quando apara → `parryrecover`. O nosso é fixo e curto (20 quadros).
5. **Sequências com progresso:** a referência tem as transições `slash01toslash011` etc. (o golpe seguinte nasce de onde o anterior terminou). As nossas pontes são uma linha reta entre duas poses.
6. **Mãos malfeitas:** dedos fechando no cabo pela curva dos dedos da referência; a malha da mão (bonecão) precisa ser melhor.
7. **Personagem cheio de arestas:** conferir normais/suavização na exportação FBX → Unreal (grupos de suavização) e a malha nova do corpo (T-Pose do usuário).

## Ordem decidida pelo usuário (2026-11-29)
- **Mãos:** sem luvas (mão nua mesmo).
- **Espadas:** modelos ainda vão ser feitos; as referências estão em outra pasta.
- **Cenário completo:** só depois de todas as animações.
