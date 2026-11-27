---
tags: [planejamento]
atualizado: 2026-11-26
---
# Próximos passos

## Prioridades (2026-11-26) — o personagem parecer humano
Ordem combinada com o usuário. Os itens de rosto, mãos e movimento abaixo apontam para cá.

1. [ ] **Cabeça e pescoço humanos** (é o que mais chama atenção): hoje o rosto é uma caixa achatada, sem nariz, boca, órbitas nem queixo; o pescoço é um cilindro reto. Modelar do zero: crânio com volume, órbitas com olhos e pálpebras, nariz, lábios, queixo, mandíbula afinando, orelhas, pescoço que abre para os trapézios; pesos no pescoço e na mandíbula; pele com sombreamento. Depois, expressões simples (esforço, dor) como blend shapes. Sem malha do Holdfast ou do Chivalry (combinados).
2. [ ] **Mãos humanas**: hoje são cilindros retos de mesma grossura, juntas em blocos, palma em forma de bola, polegar em palito, poucas faces (sombra dura). Causa extra: os dedos são poses fixas (`grip_fingers`) e a malha foi reduzida (bug #83). Refazer a malha (dorso plano, palma, falanges afinando, polegar da palma), pesos nas juntas, dedos com curvas diferentes para envolver a arma; depois dedos animados por ação (fecham no punho, soltam na recuperação).
3. [ ] **Movimento não robótico**: transições lineares ou com easing simples. Antecipação e desaceleração nos golpes, movimento secundário nos braços e no corpo, respiração, passe de mola nos golpes da baioneta, mistura de animações no AnimBlueprint (ver "Misturar animações" abaixo).

- [x] Sabre: corte para a direita (2026-11-24)
- [x] Sabre: golpe de cima, estocada, parry, golpe bloqueado, finta (2026-11-24) — ver [[Testes de animação]]
- [x] Exportar o conjunto de teste do sabre para o Unreal e ligar ao `MeleeCombatComponent` (2026-11-24) — duelo de bots testado
- [x] Testar em 1ª pessoa (2026-11-24): mãos fora da tela → precisa de braços próprios para 1ª pessoa
- [x] **Braços de 1ª pessoa** (2026-11-24): cópia do soldado presa à câmera, só para o dono, mesmas animações
- [x] Poses de 1ª pessoa para as preparações e o parry aparecerem na tela (2026-11-24) — versões `_FP`
- [ ] Suavizar o antebraço passando perto da lente (fim do corte esq., preparação do corte dir.)
- [ ] Reduzir a torção do pulso no golpe de cima em 1ª pessoa (79°)
- [ ] Misturar animações (blend) para combos e golpe bloqueado sem "pulo" de pose — AnimBlueprint/montagens
- [ ] Mira vertical (aim offset): o golpe acompanhar o olhar para cima/baixo
- [~] Armas (2026-11-25): mosquete (tiro + baioneta/coronha), faca e machado feitos; faltam lança e pistola
- [ ] Sistema de pegar/largar/trocar armas (pickup) no Unreal + animações de pegar e trocar (referência: troca ~0,5 s, "desce/sobe", aviso no centro — ver [[Chivalry - vídeo 1]])
- [ ] Animações de pulo (impulso, no ar com braços abertos, aterrissagem) e defesa (lâmina na frente do rosto)
- [ ] **Decidido (2026-11-24) — corpos divididos:** partem o corpo só **canhão e golpes muito fortes**; os cortes são **por ponto de impacto** (mais trabalho de arte, cada região tem seus cortes); limite de **20 partes de corpo por área**, depois somem os mais antigos. Próximo passo: definir as zonas de corte (cabeça/pescoço, peito, cintura, ombro, quadril, joelho) e começar com cintura e peito.
- [x] Referência Holdfast vídeo 1 analisada → [[Holdfast - vídeo 1]] (não mostrou corpos partidos)
- [ ] Desmembramento estilo Chivalry (decapitação e membros) para **arma branca e tiros**: pontos de corte no `Soldado.blend` (pescoço, ombros, quadril/joelhos), peças separadas com farda, tampas, jato de sangue (Niagara) — ver [[Visão do jogo]]
- [ ] Referência de violência: gravar o Chivalry 2 em 1ª pessoa com decapitações e membros arrancados (o Holdfast não tem)
- [ ] Gravar mais referência de mortes: artilharia (de perto e de longe), golpes de arma branca fortes, perda de membro (se houver)
- [ ] Morte no Unreal: ragdoll imediato + câmera da morte em 3ª pessoa + mapa de renascimento- [ ] Gravar clipes curtos de referência em 1ª pessoa: pulo no plano, parry, golpe bloqueado, troca, pickup (o Chivalry 2 não tem 3ª pessoa)
- [x] Definir baioneta: **só presa no mosquete** (2026-11-24)
- [ ] Animação de encaixar/tirar a baioneta do mosquete
- [x] Andar (frente, trás, esq., dir.) e correr no Blender (2026-11-24)
- [x] **Movimento no Unreal** (2026-11-24): animador em camadas, velocidades iguais às animações, queda do ragdoll
- [ ] ⏸ **Aguardando o usuário (2026-11-25):** vai comprar (Chivalry: Medieval Warfare e/ou pacote de animações) para usar
      **parâmetros** de jogabilidade como referência (tempos, janelas de defesa, alcance, dano, stamina, velocidades,
      limite de giro) — sem copiar animações, modelos, sons ou código. Parâmetros não resolvem o visual sozinhos.
- [x] Peso e física (2026-11-25): inércia, giro limitado, passo no golpe, trava no impacto, reação física, tremor, ragdoll
- [x] **Sangue e desmembramento** (2026-11-25): gotas, manchas, decapitação, braço, canela, jato, tampas, tela vermelha, `-EAWSemSangue` — ver [[Estado atual]]
      Falta: tampas com carne/osso e farda rasgada (arte), sangue nos tiros (quando houver armas de fogo), ver a tela vermelha em 1ª pessoa,
      cortar também no antebraço/coxa conforme o ponto exato, peças e manchas por área (hoje limite global)
- [ ] **Qualidade "profissional"** (ver [[Chivalry - vídeo 2]]): câmera viva, inércia da arma, desfoque de movimento,
      efeitos de impacto (código) + decidir a fonte das animações (pacote profissional ou captura de movimento)
- [ ] Testar correr (sabre no ombro) e andar de lado no jogo
- [x] Virar no lugar (2026-11-25): tronco torce até 70°, depois os pés viram com passinhos
- [x] Braços de 1ª pessoa balançam com o passo e atrasam o giro (2026-11-25)
- [ ] Corrida: reduzir os 2,4 cm de alcance da perna nos extremos da passada
- [ ] Ferimentos (mancar) e reações de impacto
- [ ] Farda napoleônica no personagem e LODs
- [x] Teste multiplayer — 2 janelas no mesmo PC (2026-11-25). Falta: testar entre 2 PCs pela rede e com mais jogadores
- [ ] Atualizar os PDFs para 150 x 150
- [ ] Ver a recarga completa em jogo e a ferida de bala de perto
- [ ] Animações próprias para faca (empunhadura curta) e machado (golpe de cima pesado) — hoje usam as do sabre
- [x] Pegar armas do chão (F, 3 s, barra) e troca "desce/sobe" (2026-11-25); 2 armas por soldado
- [ ] Desligar o desenho de depuração da lâmina (linha amarela) fora dos testes
- [x] **Pistola** An IX (2026-11-25): modelo, osso próprio, animações de uma mão, tiro e recarga — ver [[Estado atual]]
- [ ] Arma no chão: brilho/contorno quando estiver na mira (hoje só o aviso)
- [x] Conferido (2026-11-25): sabre/faca/machado chegam certos na Unreal; só a pistola girava (bug #52)
- [ ] Recarga da pistola em 1ª pessoa: a mão esquerda passa embaixo no centro ao pôr a pólvora (8,8 cm de folga no alcance da vareta)
- [x] Morte por tiro no pescoço com jato arterial (2026-11-25) — animação Mixamo "Dying"
- [x] Sangue e fumaça com sprites e texturas (2026-11-25)
- [ ] Usuário avaliar o visual do sangue/fumaça no jogo e dizer o que ajustar (quantidade, cor, tamanho)
- [ ] Mixamo: confirmar a licença antes do lançamento (a animação de morte também vem de lá)
- [ ] Cabeça (não pescoço): animação/efeito próprio de tiro na cabeça (referência "brain burst")
- [x] Golpe especial carregado (segurar 3 s + W) para sabre, faca, machado e baioneta (2026-11-26)
- [ ] Bots usarem o golpe especial (e aparar quando virem o braço puxado)
- [x] Recarga de 1 minuto no golpe especial + tempo no HUD (2026-11-26)
- [ ] Testar a recarga do especial em jogo (o teste automático mata o bot no 1º especial, então a 2ª tentativa não foi exercitada)
- [ ] **Chute do mosquete "horrível"** (vídeo `Modelos/ex/erros/erro2.mp4`, 11,2 s e 12,4 s): a perna sobe dobrada para trás/de lado, não parece um chute para a frente — refazer o movimento
- [ ] **Coronhada entrando na malha** (farda/corpo): medir a arma contra tronco e braços (o `teste_colisao.py` só mede as pernas) e corrigir
- [ ] Especial no jogo do usuário (vídeo erro2): o soldado da janela principal estava no modo **tiro** (sem X) — com o mosquete o especial só sai no modo baioneta (X)
- [ ] Animação própria do especial para o machado (hoje usa a estocada do sabre)
- [x] Morte própria do golpe especial + poça de sangue + sangue no chão até renascer (2026-11-26)
- [ ] Renascimento de verdade (hoje só o reset de teste): ao renascer, apagar o sangue do morto (já ligado em `EndPlay`/reset)
- [ ] Ver com o usuário: `DyingWithouthead.fbx` (morte sem cabeça → decapitação?) e `esfacela.mp4`
- [x] Baioneta como no vídeo x1 (guarda diagonal, estocada da cintura, defesas alta/esq./dir.) + agachar com armas de fogo + fumaça maior (2026-11-26)
- [ ] Usuário jogar e avaliar: baioneta nova, agachar (C/Ctrl), fumaça
- [ ] Agachar com arma branca: decidir depois de estudar o Chivalry
- [ ] Ver a defesa alta da baioneta em jogo (bots só estocam) e talvez bots usarem E/C com o mosquete
- [ ] Hitboxes agachado: as caixas descem junto, mas a das pernas fica parte abaixo do chão (ajustar se atrapalhar)
- [x] Combate fase 1 — movimento suave (8 direções, molas, freada, giro) (2026-11-26)
- [x] Combate fase 2 — ataques: golpe correndo (Shift+clique), golpe de salto (clique no ar), chute (V) (2026-11-26)
- [x] Bots usarem chute, golpe correndo e de salto (2026-11-26)
- [x] Combate fase 3 — defesa segurada andando + trocas suaves (2026-11-26)
- [x] Bots usarem a defesa segurada (2026-11-26)
- [x] Combate fase 4 — combos por cliques (2026-11-26)
- [x] Bots usarem combos + tiro de longe (2026-11-26)
- [ ] Usuário apontar quais golpes ainda parecem robóticos (vídeo curto ajuda) — próximos: passe de mola nos golpes da baioneta, antecipação/peso nos golpes
- [x] **Fardas francesa e britânica** com farda, barretina, correame, cartucheira e mochila; texturas próprias; 4 LODs; nação escolhida no jogo (2026-11-26) — ver [[Estado atual]]
- [ ] Usuário avaliar as fardas no jogo (`-EAWNacao=GB` para jogar de britânico)
- [ ] Rosto: o manequim não tem rosto (só pintura de sobrancelha/cabelo) — modelar cabeça própria com rosto (prioridade 1 acima)
- [ ] Ossos próprios para as abas da casaca (mola/física) — elimina o resto da colisão no chute/corrida
- [x] Corrigir as poses do mosquete que atravessam a coxa (aparo dir./esq., chute, recarga + coronhada) — 0,0 cm contra as fardas FR/GB (2026-11-26, bug #85)
- [ ] Se a 1ª pessoa um dia mostrar as pernas: aplicar a mesma correção nas `_FP` do mosquete (guarda `_FP` junto) — script pronto (`Modelos\fardas\corrigir_coxa_mosquete.py`)
- [x] Mosquete na guarda da baioneta **andando/agachado** encostava 2–4,6 cm na coxa da farda → 0,0 cm (guarda girada 2,4°, mesmo giro nas pontas dos 9 golpes; 2026-11-26, bug #87)
- [ ] Usuário ver em jogo a guarda da baioneta nova andando/agachado (coronha 6 cm mais para fora)
- [ ] Se for preciso rodar `build_bay()` de novo: refazer antes as correções da coxa nas fontes (`corrigir_coxa_mosquete.py` com as escolhas do cabeçalho; a guarda já vem certa pelo `G2_AJUSTE`)
- [ ] `AS_Mosquete_Recarga_FP` não bate com a sua fonte `SRC_` (antebraços ~40° diferentes): refazer a fonte antes de mexer nela
- [ ] Outras tropas/companhias (granadeiros, voltigeurs, oficiais, tambores) e outras nações: o gerador já separa nação → peça → pintura

## Terreno e grama (2026-11-26)
- [x] Mapa `Teste_Terreno` com Landscape de 1 km e grama 3D; peso medido em 4 densidades (ver [[Estado atual]]).
- [x] ~~Medir de novo com o carregador~~ — **decisão do usuário (2026-11-26): a grama fica como está, sem mais testes de desempenho.**
- [ ] Escolher a densidade do jogo (sugestão: 0,5 = 5 tufos/m² e corte em 40–60 m) e ligar `grass.DensityScale` às opções de qualidade.
- [ ] Grama mais realista: folhas com textura e transparência (cards) em vez de geometria, ou grama da Megascans/Fab com licença que permita jogo comercial **e** que tenha versão para UE 4.27.
- [ ] Thread do jogo +5 ms com grama: testar `grass.MaxUpdateFrequency`/menos componentes por atualização antes do jogo com 150 soldados.
- [ ] Grama amassada onde as tropas passam / sangue sobre a grama (decal) — depois.
- [ ] Build final (cooked): conferir que os mapas de grama vão junto.
