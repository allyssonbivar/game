---
tags: [planejamento, gore, sangue, canhao]
atualizado: 2026-11-30
---
# Desmembramento, laceração e força — dividido em 3 fases (decisão do usuário, 2026-11-30)

1. **Fase 1 — "Grande impacto"** (começa agora).
2. **Fase 2** — ainda em planejamento pelo usuário.
3. **Fase 3** — ainda em planejamento pelo usuário.

## Fase 1 — Grande impacto (pedido do usuário)
1. **Melhorar o sangue, o mais real possível.**
2. **Bala de canhão arranca o membro**, e o coto fica **derramando e jorrando bastante sangue**:
   - perna esquerda; perna direita; braço esquerdo; braço direito.
3. **Bala de canhão na cabeça → a cabeça esfacela**, derramando e jorrando bastante sangue.
3b. **Bala de canhão da cintura para cima e do pescoço para baixo (tronco) → o corpo se parte em pedaços:** cabeça para um lado, pernas para outro, braços soltos, e o **tronco esfacela** com muito sangue e pedaços.
4. **Cabeça: dano crítico/fatal imediato e esfacela** com:
   - tiro de **pistola à curta distância (1 a 2 m; devastador à queima-roupa)**;
   - tiro de **mosquete**;
   - **machadada** e **espadada** na cabeça.
4b. **Sangue e pedaços na tela de quem está perto** (pedido do usuário, 2026-11-30): quando a **cabeça explode**, os jogadores dentro de um **raio pequeno** recebem pedaços e sangue **na câmera**, que ficam **3 segundos**; no **esfacelamento do tronco**, o mesmo com um **raio um pouco maior**.
5. **Pontos fatais para tiros** (imagem `Referências/imagens/zonas_fatais_tiro.png`): **cabeça, pescoço, peito e abdômen**.

![[Referências/imagens/zonas_fatais_tiro.png]]

## Como encaixa no que já existe
- Sangue hoje (`Effects/EAWBloodFX`, C++ sem Niagara): borrifo (filetes, gotas, névoa), jato arterial pulsando preso ao osso, poça que cresce, manchas no chão.
- Desmembramento hoje: só no golpe que derruba, **um membro por corpo**, peças prontas (cabeça no pescoço, braço inteiro, perna na canela).
- Canhão ainda não existe no jogo (só os dados físicos: [[Canhão - dados físicos]], Gribeauval 12 lb, 5,88 kg, ~390 m/s). Para a fase 1 entra uma **bala de canhão de teste** (projétil com a física da bala) para acertar perna, braço e cabeça.
- Referência (estudo): cabeça explode só com dano contundente no golpe que mata (osso do pescoço escondido + partícula); membro cai no ombro ou no joelho.
- Ideias do canhão e dos efeitos já anotadas: [[Próximos passos]] (canhão: direto/próximo/distante), [[Efeitos de sangue - impacto (referência visual)]], [[Reação a explosão e empurrão]].

## Testes (decisão do usuário)
- **Não criar canhão para os testes:** uma **esfera** (a bala) saindo de um **cubo**.

## Plano de execução (Claude)
1. **Peças:** pernas inteiras (coxa) além das canelas; **cabeça em pedaços** a partir da cabeça de verdade da farda (pele + barretina separada) com **interior vermelho**; **pedaços do tronco**. Gerado no `gerar_fardas.py`, importado no Unreal (sem a importação longa das animações).
2. **O servidor decide** o resultado (nada / cortar membro / esfacelar a cabeça / partir o corpo) e manda no aviso de impacto; cada máquina só desenha (a distância da pistola só existe no servidor).
3. **Cabeça que esfacela** num caminho próprio (esconde o osso `head`, mantém o pescoço com coto jorrando; pedaços e chapéu voam com física).
4. **Bala de teste:** esfera de 12 libras (~12 cm) saindo de um cubo (`-EAWTesteCanhao=PernaE|PernaD|BracoE|BracoD|Cabeca|Tronco`); o corte sai do **osso atingido** (coxa → perna inteira; canela → só a canela).
5. **Sangue:** coto despejando (fio contínuo pela gravidade) + jorro pulsando por mais tempo, poça grande que não some, chão medido de novo enquanto o corpo cai; esfacelamento do tronco com muito sangue e pedaços soltando sangue.
6. **Regras novas (a confirmar com o usuário):** tiro em cabeça, pescoço, peito e abdômen sempre mata; machadada/espadada na cabeça sempre mata e esfacela; bala de canhão em membro mata; faca, baioneta, estocadas e socos não esfacelam.
7. **Fica fora da fase 1:** ricochete da bala, equipe do canhão, os níveis próximo/distante.

## Feito (2026-11-30) — primeira versão no jogo
- **Peças novas (`gerar_fardas.py`):** perna inteira (`SK_Peca_<NAC>_CoxaE/D`, a partir da coxa); **fragmentos** da malha de verdade: cabeça em **14 pedaços** + **barretina inteira** separada, tronco em **~24 pedaços**; cada pedaço com **parede interna vermelha** (cópia da casca virada para dentro). Pedaços cortados até no máx. 14 cm (cabeça) / 26 cm (tronco). Importados como malhas estáticas com colisão (`/Game/Personagem/Fardas/Fragmentos`, lista em `Modelos/Export/fragmentos.json`).
  - Erros achados e corrigidos: 3 cortes fixos deixavam no tronco uma **placa comprida** (fechar os furos da casca criava placas); fechar só furos pequenos deixava a **cabeça oca**. Solução: corte até o tamanho máximo + parede interna.
- **Servidor decide** (`MulticastGore`, `ReceiveBullet(..., Gore)`); cada máquina desenha:
  - **bala de canhão** (`EAWCannonBall`): esfera de 12 libras (12 cm, 5,88 kg) a 390 m/s **saindo de um cubo** (`-EAWTesteCanhao=PernaE|PernaD|CanelaE|BracoE|BracoD|Cabeca|Tronco|Todos`, `-EAWCanhaoVel=`); o resultado sai do **osso atingido**: cabeça/pescoço → esfacela; tronco/quadril → parte o corpo; coxa → perna inteira; canela/pé → só a canela; braço → braço inteiro. A bala atravessa e segue com 80% da velocidade; para no chão;
  - **cabeça que esfacela:** esconde o osso `head` (o pescoço fica com o coto), 14 pedaços + chapéu voam com física, cada pedaço soltando um fio de sangue; explosão de sangue + névoa; o pescoço **jorra pulsando** 9 s e **derrama** 14 s; poça grande;
  - **corpo partido:** cabeça e os dois braços saem inteiros para lados diferentes, o tronco vira pedaços, quadril e pernas ficam; a cintura jorra 10 s e derrama 15 s; poça de 2,2 m;
  - **membro arrancado pela bala:** coto jorrando 9 s + derramando 14 s, o membro sangra 3,5 s, borrifo grande, poça.
- **Regras novas:** tiro em **cabeça, pescoço, peito e abdômen sempre mata** (200); **cabeça esfacela** com tiro de **mosquete** na cabeça ou de **pistola até ~2,3 m**; **espadada/machadada na cabeça** (corte, não estocada) **mata (999) e esfacela**.
- **Sangue mais real (`EAWBloodFX`):** jato preso a qualquer pedaço; chão medido de novo enquanto o corpo cai; poça fora do limite de manchas (não some); jorro longo deixa poucas manchinhas; filetes mais curtos e finos (antes "palitos"), mais gotas e névoa nos impactos grandes; corpo cai em vez de voar longe.
- **Teste:** `Referências/imagens/teste_grande_impacto.png` (tronco, cabeça, perna direita). Log: "corpo partido", "cabeca esfacelada", "N pedacos", "membro arrancado (osso) [canhao]".
- **Ainda não testado jogando:** pistola à queima-roupa e mosquete na cabeça (o teste automático de tiro não mira a cabeça), espadada/machadada na cabeça (o ataque automático não pegou a cabeça).
- **Decidido (usuário, 2026-11-30):** a baioneta na cabeça **pode degolar** (fica como está; diferente da referência, em que estocada nunca degola).

## Sangue e pedaços na tela de quem está perto (feito, 2026-11-30)
- Como se o sangue **respingasse no rosto** dos jogadores próximos (pedido do usuário).
- **Cabeça explodindo:** jogadores a até **2,5 m**; **tronco esfacelando:** até **4 m**. Mais perto = mais sangue; de costas para a explosão, metade.
- Na tela por **3 s**: respingos grandes (atlas das manchas de sangue, mais nas bordas), pedaços de carne/coágulo pequenos que **escorrem devagar**, véu vermelho no primeiro instante; some no último 0,7 s. `-EAWSemSangue` desliga.
- Código: `AEAWCharacter::SplashNearbyCameras` / `AddScreenGore` (cada máquina, só nos seus jogadores), desenho no `AEAWHUD`. Log: "sangue e pedacos na tela (força)".
- Teste: `Referências/imagens/teste_sangue_na_tela.png` (cabeça a 2 m: força 0,58; tronco a 3,5 m: força 0,77).
- **Sangue escorrendo na tela** (pedido do usuário: "não esquece o efeito de escorrer na tela do player"): ~70% dos respingos soltam um **fio que desce pela tela**, rápido no começo e freando (o sangue engrossa), até 12–38% da altura, com uma **gota mais grossa na ponta**; os pedaços também deslizam. Teste: `Referências/imagens/teste_sangue_escorrendo.png`.

## Agonia de 10 s com membro arrancado (ideia do usuário, 2026-11-30 — a referência não tem)
- **Braço ou perna arrancados → o soldado não morre na hora:** cai e fica **agonizando 10 s** (estado "incapacitado"), o coto **jorrando e derramando** sangue no chão, a **poça crescendo**, o corpo **se contorcendo** cada vez mais fraco (empurrões curtos nas mãos, cabeça e pés).
- **Golpe final:** outro jogador pode vir matar — qualquer golpe ou tiro na agonia mata. Como a lâmina passa alto para um corpo deitado, um golpe de arma branca a até **2 m na frente** (cone de 60°) acerta o peito de quem agoniza.
- **Ninguém veio:** morre no fim dos 10 s.
- **Quando entra:** bala de canhão que arranca braço/perna; golpe de corpo a corpo que mataria arrancando o braço (qualquer arma menos mosquete e punhos) ou a perna (sabre/machado, golpe de corte). Cabeça e tronco continuam matando na hora.
- Código: `UWoundComponent::EnterAgony` (servidor; fim no `TickComponent`; dano na agonia = golpe final), `UMeleeCombatComponent` (agonia no lugar do dano; ajuda do golpe final em `TraceBlade`), `AEAWCannonBall`, `AEAWCharacter` (contorção, sangue pesado).
- **Teste:** sem ninguém — "agonizando (10 s)" → "morreu no fim da agonia" 10,0 s depois; com jogador de sabre ao lado — "golpe final na agonia". Fotos: `Referências/imagens/teste_agonia.png` (poça crescendo de 0,5 a 10 s).

## Correções e teclas de teste (2026-11-30)
- **Braço/perna esticados como mangueira** (imagem do usuário): a peça solta tinha vértices com parte do peso no ombro/clavícula (ossos que na peça ficam parados onde o corpo estava) → esticavam quando o membro voava longe. Agora cada peça só obedece aos ossos do próprio membro (`so_do_membro` no `gerar_fardas.py`; o mesmo nas peças do corpo antigo). Testado: o braço sai compacto.
- **Teclas de teste** (só fora da versão final; a bala sai de um cubo contra o soldado de pé mais perto): **G** perna esquerda, **H** perna direita, **J** braço esquerdo, **K** braço direito, **L** cabeça, **Ç** tronco. A tecla H mostrava as hitboxes: passou para **F9**.
- **Animação de agonizar:** ainda não existe (hoje: corpo solto se contorcendo pela física). A da referência não serve (ver [[Mixamo - mortes e agonia (lista para baixar)]]); lista do Mixamo passada ao usuário para baixar.
