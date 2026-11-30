---
tags: [bugs]
atualizado: 2026-11-26
---
# Bugs resolvidos

| # | Data | Problema | Causa | Solução |
|---|---|---|---|---|
| 1 | 2026-11-24 | Build do REA recusado | Exige Node 24.22.1 (havia 26.13.1) | Node 24.22.1 portátil em `testar\.tools` (Node do sistema intacto) |
| 2 | 2026-11-24 | Build do REA sem addon nativo no Windows | Não é gerado a partir do código | Copiado do pacote oficial `rea-agents@6.10.1` (código nativo igual ao da release) |
| 3 | 2026-11-24 | Caminhos do MCP REA sem barras `\` | Escape do shell | Gravados via variável de ambiente |
| 4 | 2026-11-24 | MCP REA sem Ghidra | Faltavam `GHIDRA_INSTALL_DIR` e `JAVA_HOME` | Adicionados no bloco `env` do `~/.claude.json` |
| 5 | 2026-11-24 | Unreal não compilava | Windows SDK ausente | SDK 10.0.19041 + MSVC 14.29 instalados; versão fixada nos `*.Target.cs` |
| 6 | 2026-11-24 | Log do teste sem linhas | Buffer perdido ao encerrar o processo | Rodar com `-forcelogflush` |
| 7 | 2026-11-24 | Golpes do bot nunca acertavam | Alcance ~125 cm, bot lutava a ~160 cm; estocada 27 cm deslocada | Braço avança no golpe (~1,4 m), estocada centralizada, `EngageDistance` 125 |
| 8 | 2026-11-24 | Bot fintava o próprio contra-ataque | Decisão de finta no 1º quadro | Finta só após 30% da preparação e nunca no contra-ataque |
| 9 | 2026-11-24 | Download do Mixamo sem corpo | Animação selecionada | Aba **Characters**, remover a animação, baixar com **Pose: T-pose** |
| 10 | 2026-11-24 | Cotovelo não dobrava no IK | Braço reto em T-pose | Pré-dobra de 2 cm no cotovelo |
| 11 | 2026-11-24 | Sabre na vertical na guarda | Lâmina sai perpendicular aos dedos | Pulso inclinado: lâmina a 51° para cima |
| 12 | 2026-11-24 | Golpe sem peso | Pico de velocidade antes do impacto | Ease-in 15→20, ease-out 20→24 |
| 13 | 2026-11-24 | Pulso torcia 116° | Antebraço não girava | Antebraço assume 50% (Locked Track) → máx. 63° |
| 14 | 2026-11-24 | Mão aberta, sem segurar o sabre | Sem pose de dedos; cabo no meio da mão | `weapon_r` 2,5 cm para a palma; dedos fechados; polegar sobre o indicador |

| 15 | 2026-11-24 | Teste dizia que a ponta do sabre não se movia | `SM_Sabre` escondido (teste da faca); o Blender não atualiza objeto escondido | Sabre visível, faca de teste escondida |
| 16 | 2026-11-24 | Corte direito com pulso torcido 179° | Rotação da mão em volta do cabo escolhida à mão | Função `best_hand`: testa a mão girada de 30 em 30° e fica com a menor torção |
| 17 | 2026-11-24 | Preparação do corte direito com pulso dobrado 161° | Direção da lâmina ruim para o revés | Busca automática: lâmina 60° para cima sobre o ombro esquerdo (dobra 113°) |
| 18 | 2026-11-24 | Pulso dobrando até 142° (de cima, estocada) | **Cabo perpendicular à mão** (erro de modelagem); no punho real o cabo cruza a palma na diagonal | `weapon_r/l` girados **30°** na palma; dedos anelar/mínimo mais fechados; dobra máx. caiu para 75–98° |
| 19 | 2026-11-24 | Parry com pulso dobrado 114° | Lâmina deitada para a esquerda | Busca: lâmina 55° para cima, cruzando a frente do rosto a 1,68 m; dobra 75° |

| 20 | 2026-11-24 | Personagem chegou no Unreal com 1,8 cm | Esqueleto do Mixamo com **escala 0,01** no Blender + unidade do FBX | Escala aplicada no Blender (esqueleto = 1); posições das animações ×0,01 para continuarem iguais (medições conferidas) |
| 21 | 2026-11-24 | Lâmina a 100–200 m do soldado durante a animação | Escala ×100 aplicada à malha também multiplicou as animações | Ver receita abaixo |
| 22 | 2026-11-24 | Lâmina encolhida nos pés (animação 100× menor) | O Blender põe a conversão m→cm no nó "Armature", e o Unreal descarta esse nó | Exportar com **FBX_SCALE_ALL** (conversão em cada osso) + importar ×100 |
| 23 | 2026-11-24 | Animação extra "mixamo.com" no Unreal | Ação antiga do 1º download esquecida no .blend | Ações que não começam com `AS_` apagadas; script do Unreal apaga sobras "mixamo" |
| 24 | 2026-11-24 | Hitboxes do morto ficavam de pé no ar | Ragdoll não desligava as cápsulas | Ao cair: hitboxes sem colisão e escondidas; o reset religa |
| 25 | 2026-11-24 | Sabres em guarda atravessando o adversário | Bots lutavam a ~90 cm | Bot se aproxima até 150 cm e recua abaixo de 120 cm |
| 26 | 2026-11-24 | Medição antes/depois idêntica em tudo | `SM_Sabre` escondido de novo (exportação) | Medir pela ponta do osso `weapon_r_tip`, sempre atualizado |

| 27 | 2026-11-24 | Plugin ACL não carregava ("not compatible with 4.25.0") | `.uplugin` declarado para UE 4.25 | `EngineVersion` = 4.27.0 na cópia do projeto (compila no 4.27); reabrir o editor |

| 28 | 2026-11-24 | Em 1ª pessoa as mãos ficavam fora da tela | Câmera nos olhos do corpo inteiro: mãos ~55° abaixo da visão | Braços de 1ª pessoa presos à câmera, inclinados e deslocados |
| 29 | 2026-11-24 | Ombro/braço cobrindo a tela nos golpes (1ª pessoa) | Ombro passava na frente da câmera ao girar o tronco | Braços de 1ª pessoa recuados 14 cm e 10 cm para a direita |
| 30 | 2026-11-24 | Ajustes do dono não aconteciam no BeginPlay | O jogador possui o soldado **depois** do BeginPlay | Configuração da 1ª pessoa em `PawnClientRestart` |

| 31 | 2026-11-24 | Importação por script não criou as animações novas (`_FP`) | **Editor do Unreal aberto** com o projeto segura os assets | Fechar o editor antes de rodar `import_soldado.py` (o personagem até atualiza, as animações não) |

| 32 | 2026-11-24 | `GetAnimationPose` não compilava no animador novo | API mudou no UE 4.26+ | Usar `FAnimationPoseData(PoseContext)` |
| 33 | 2026-11-24 | Variável `Layers` dava erro | Todo ator do Unreal já tem um campo `Layers` | Renomeada para `AnimLayers` |

| 34 | 2026-11-24 | Ragdoll com as pernas de pé (só o tronco tombava) | A cápsula do próprio soldado segurava quadril e pernas | Cápsula **sem colisão** ao cair; religada no reset |
| 35 | 2026-11-24 | Corpo "murchava" devagar (2,4 s até o chão) | Ragdoll começava sem nenhuma força | Empurrão no tronco para trás ao cair → ~0,5 s (referência Holdfast: 0,2–0,4 s) |

| 36 | 2026-11-24 | "Assar" do Blender não fazia nada ("Nothing to bake") | No Blender 5.3 a seleção de ossos mudou de lugar | Assar por script próprio (`convert_space` por quadro) |

| 37 | 2026-11-25 | Morto saía **voando** e girando no ar por ~2 s | Trava de tempo + física parcial + ragdoll no mesmo instante → velocidades enormes | Quem cai não recebe trava/empurrão; antes do ragdoll: física parcial desligada, tempo normal, velocidades zeradas |
| 38 | 2026-11-25 | Pernas balançando no ar depois de cair | Ragdoll sem amortecimento | Amortecimento linear 0,6 e angular 4 em todos os segmentos |
| 39 | 2026-11-25 | Corpo caído era **lançado para o alto** quando o outro soldado encostava nele | O movimento do personagem (CharacterMovement) aplica força em objetos com física que toca | Ragdoll e peças soltas **ignoram o canal Pawn** (soldados vivos não empurram corpos) |
| 40 | 2026-11-25 | Na decapitação a cabeça ficava **parada no ar** e o corpo era arremessado | A peça solta tinha os corpos físicos do resto do esqueleto (invisíveis, cinemáticos) presos a ela e encostados no corpo | Na peça, corpos e juntas fora do membro são **removidos**; peça não colide com corpos caídos (canal PhysicsBody) |
| 41 | 2026-11-25 | Peças não caíam; ragdoll duro (pernas esticadas) desde o início | O **PhysicsAsset da importação tinha só 4 corpos** (pelve, peito, clavícula esq., mão dir.): a pose de referência tem **escala 100 na raiz** (FBX em metros ×100) e o gerador automático da Unreal mede os ossos errado | Ferramenta própria `UEAWEditorTools::RebuildPhysicsAsset` + `Scripts\refazer_fisica.py`: **18 corpos** (pelve, 3 coluna, pescoço, cabeça, braço/antebraço/mão, coxa/canela/pé) com cápsulas medidas em cm e limites nas juntas (cotovelo/joelho dobram para um lado) |
| 42 | 2026-11-25 | Erro de compilação nas gotas de sangue | Na 4.27 `AddInstance` não aceita "espaço do mundo" | `AddInstanceWorldSpace` |
| 43 | 2026-11-25 | Erro de link `ShouldInstanceSimulatingPhysics` | Função fica no módulo PhysicsCore | `PhysicsCore` nas dependências do `Build.cs` |
| 44 | 2026-11-25 | Gotas de sangue pareciam **pretas** contra o céu | Gotas pequenas e escuras vistas contra a luz | Brilho próprio vermelho no `M_Sangue` (0,5) e gotas 33% maiores |

### Receita Blender → Unreal (testada em 2026-11-24)
1. Esqueleto `SK_Soldado` com **escala 1** (já aplicado). Renomear para `Armature` só durante a exportação.
2. Exportar `Modelos\Export\SK_Soldado.fbx`: só `Armature`, `Alpha_Surface`, `Alpha_Joints`, `SKM_Sabre_Mao`;
   **apply_scale_options = FBX_SCALE_ALL**, global_scale 1, apply_unit_scale, só ossos de deformação, sem leaf bones,
   animação "todas as ações", passo 1, sem simplificar.
3. Importar com `EmpiresAtWar\Scripts\import_soldado.py` (escala **×100** na malha e nas animações):
   `UE4Editor-Cmd.exe <uproject> -run=pythonscript -script="...\import_soldado.py"`.
4. Conferir: altura 180,5 cm, 8 animações `AS_Sabre_*`, 0 avisos "bone transform".
5. **Sempre depois de reimportar:** rodar `Scripts\refazer_fisica.py` (a importação recria o PhysicsAsset com só 4 corpos — bug #41).
6. Peças do desmembramento: exportar do Blender (`Modelos\Export\SK_Peca_*.fbx`) e importar com `Scripts\import_pecas.py`.

## Em aberto
- Dobra do pulso 92–98° em de cima e estocada (acima do ideal de 80°) — conferir a malha de perto e no Unreal.
- Exportação de animações do Chivalry 2 no FModel sai **vazia** (0 trilhas) — só importa para estudo.
- Licença do Mixamo: confirmar antes do lançamento (o documento pede "assets originais").
- ~~Personagem com ~55 mil triângulos: precisa de LODs para 150 x 150~~ → fardas com 4 LODs (23 mil → 1,9 mil) (2026-11-26).
- Abas da casaca francesa ainda entram 4–6 cm na coxa no chute e 4,4 cm correndo: só resolve de vez com ossos próprios das abas (física/mola) — mudaria o esqueleto.
- ~~Mosquete atravessa a coxa nas animações de aparo à direita/esquerda (5–7 cm), chute do mosquete (8,5 cm) e recarga (3,7 cm)~~ → corrigido nas 5 de 3ª pessoa (bug #85, 2026-11-26). As `_FP` continuam (2,5–8 cm), mas a 1ª pessoa esconde as coxas.
- Atraso do próprio golpe no multiplayer (sem predição no cliente).
| 45 | 2026-11-25 | Fumaça/gotas com material quadriculado | Material em instâncias precisa de "Used with Instanced Static Meshes"; e na 4.27 o dado por instância só existe no vertex shader | Flag nos scripts + `VertexInterpolator` no `M_Fumaca` |
| 46 | 2026-11-25 | Mira 1ª pessoa tapada pelo ombro | Braços de 1ª pessoa do sabre ficam deslocados/inclinados | Mosquete usa encaixe próprio (corpo igual ao de 3ª pessoa) e a câmera vai ao olho ao mirar |
| 47 | 2026-11-25 | Bot sumia a 6–15 m | O chão do mapa de teste acaba a ~5 m | `-EAWCampo` cria chão de 600 m |
| 48 | 2026-11-25 | Bala não acertava o bot (passava e caía a 96 m) | O rastreio por tipo de objeto para no 1º que bloqueia: a cápsula de movimento e as hitboxes do corpo a corpo escondiam os corpos do esqueleto | Ao achar cápsula/hitbox, ignora e rastreia de novo (até 8 vezes). Teste: acerto a 9,6 m, 399 m/s, 2.190 J |
| 49 | 2026-11-25 | Imagem tombava até ~45° andando de lado | A base da mira copiava a rotação final da câmera (com balanço/tremor) e somava de novo a cada quadro | Dono usa a rotação do controle (mouse) na base da mira e no giro do tronco |
| 50 | 2026-11-25 | Machado/faca flutuando atrás da cabeça | 1) vértices sem peso no osso da mão; 2) trocar a malha da arma não refazia o mapa de ossos | Pesos no Blender; `SetMasterPoseComponent(..., true)` |
| 51 | 2026-11-25 | Movimento lento e "no gelo"; corpo girando grudado no mouse | Velocidade 1,4 m/s (para casar com o passo) e aceleração baixa; rotação do controle direto no corpo | Trote 3,0 m/s com animações novas, arranque/freada ~0,15 s; corpo segue a mira a 540°/s, parado só vira depois de 70° (tronco torce na cintura) |
| 52 | 2026-11-25 | Pistola com o cano apontando para o lado em jogo (no Blender estava certa) | Malhas presas ao osso da mão (`weapon_r`) chegam à Unreal giradas em volta do eixo da lâmina; no sabre/faca/machado isso quase não aparece, na pistola (cano perpendicular) sim | Pistola ganhou osso próprio `pistola` (filho da raiz, igual ao mosquete), que segue a mão em cada quadro da animação. Conferido em 2026-11-25: o machado (lâmina perpendicular ao cabo) aparece igual no jogo e no Blender, então sabre/faca/machado estão certos; o problema era só da pistola (malha com peso também no osso da vareta, longe da mão no repouso) |
| 53 | 2026-11-25 | Testes automáticos com a câmera virando sozinha | O mouse real de quem usa o PC entrava na janela do teste | Nos modos `-EAWAuto*` o jogo ignora o mouse |
| 54 | 2026-11-25 | Sangue e fumaça novos apareciam como quadrados cheios (pontilhados) | O material lia a transparência pelo canal de cor da textura; a ligação por nome da saída "A" pelo Python não pegava o alfa | Texturas guardam a transparência no **R** (sombreado no G/B); o material lê o canal pela saída padrão com máscara (`gerar_texturas_efeitos.py`, `criar_materiais_efeitos.py`) |
| 55 | 2026-11-25 | "Quadrado" de chuvisco em volta da fumaça | Alfa fraco (5–10%) espalhado no floco; 40 flocos somados apareciam | Borda radial mais forte, desfoque e corte do alfa abaixo de 10% |
| 56 | 2026-11-25 | Nos testes automáticos os efeitos novos apareciam cinza/quadriculados | O jogo de teste fechava antes de terminar de compilar os shaders, que nunca iam para o cache | Depois de recriar materiais, rodar uma vez de 75 s ("aquecer") para os shaders ficarem no cache |
| 57 | 2026-11-26 | Na 1ª pessoa a carga do golpe especial voltava sozinha para a guarda depois de ~1 s | Os braços de 1ª pessoa tocavam o trecho sem parar no fim (seguiam o resto da animação); nos golpes normais o próximo estado chegava antes e não se via | O trecho sem laço para e segura no último quadro (igual ao corpo de 3ª pessoa) |
| 58 | 2026-11-26 | Ombro tapando a tela no golpe especial em 1ª pessoa | A pose de 3ª pessoa leva o quadril 28 cm à frente; a câmera fica presa à cápsula | Versões `_FP` com o corpo quase parado |
| 59 | 2026-11-26 | Manchas de sangue lilases / azuladas | Decal translúcido regravava a normal do chão (iluminado pelo céu como parede); no modo "stain" a cor multiplicada ficava quase preta | Modo DBuffer cor + rugosidade (`r.DBuffer=True`), rugosidade 0,5 |
| 60 | 2026-11-26 | Poça escondida / no lugar errado | Nascia aos 2 s, com o soldado ainda ajoelhado; o corpo caía em outro lugar | Nasce quando a animação termina (3,2 s especial, 5 s pescoço) |
| 61 | 2026-11-26 | No teste em rede o golpe automático não saía | O modo `-EAWAuto*` era reatribuído ao cliente que entrava | Só o 1º jogador recebe o modo automático |
| 62 | 2026-11-26 | Linhas retas no chão em volta da nuvem de fumaça (e chuvisco granulado) | Flocos grandes (placas de até ~11 m) cortando o chão com borda suave de só 60 cm; ruído fino da textura somado em ~50 flocos | `M_Fumaca_Sprite` com borda suave de 220 cm (parâmetro `borda_chao` em `criar_materiais_efeitos.py`, a névoa de sangue continua 60); textura com menos ruído fino e mais desfoque |
| 63 | 2026-11-26 | Mosquete sairia das mãos agachado/andando | Os ossos `arma`/`pistola` são filhos da raiz: seguem a animação da arma, mas o tronco e as mãos seguem o quadril final (agachado ou das pernas andando) | O animador aplica à arma a diferença entre o quadril final e o da animação da arma |
| 64 | 2026-11-26 | Erro de compilação `SetCrouchedHalfHeight` | Função só existe na Unreal 5 | Na 4.27 é a propriedade `CrouchedHalfHeight` |
| 65 | 2026-11-26 | Pé escorregando ~1,5 m/s andando na diagonal | Diagonal = soma das animações de frente e de lado (passos diferentes) | Trote próprio nas 4 diagonais + mistura por ângulo só entre vizinhas |
| 66 | 2026-11-26 | Diagonal para trás mais rápida que para trás (≈3,0 × 1,95 m/s) | Cada tecla somava a sua escala e o limite de 1 cortava depois | Teclas viram uma direção com a elipse de velocidades (`ComposeMoveInput`) |
| 67 | 2026-11-26 | Arma/tronco dando "tranco" ao partir, parar, virar e quando o mouse para | Mistura exponencial (começa na velocidade máxima), freada de 0,07 s, giro do corpo começando em 320–540°/s | Molas críticas, freada ~0,15 s, giro com aceleração/freio |
| 68 | 2026-11-26 | Chute não alcançava o bot a 1,3–1,5 m | Pé chegava a ~0,75 m do corpo e o passo era pequeno | Quadril vai à frente, perna estica a 0,84 m e passo maior no chute: alcance ~1,5 m |
| 69 | 2026-11-26 | Na 1ª pessoa a mão esquerda tapava a tela no golpe correndo/de salto | Pose de equilíbrio (mão esquerda à frente na altura do peito) fica colada na lente | Versões `_FP` com a mão esquerda baixa e o quadril quase parado |
| 70 | 2026-11-26 | Golpe especial parou de acertar depois da fase 1 (investida parava ~20 cm antes do alvo) | A mola do peso do andar (fase 1) mudava a mistura pernas/tronco no instante da investida; o alcance foi medido com a mistura antiga. Achado compilando a versão antiga ao lado e desfazendo uma mudança por vez | Mola só andando/parando em guarda; nos golpes, a mistura e a freada antigas. Conferido: especial sabre 150 e baioneta 160 de novo |
| 71 | 2026-11-26 | Bot parado para sempre depois de trocar de arma | O "tempo da troca" (arma desce/sobe na tela) só anda na 1ª pessoa; no bot ficava em 1 e ele esperava a troca terminar | O tempo da troca só existe para o jogador |
| 72 | 2026-11-26 | Golpe correndo do bot errava | Começava a ~4,2 m: correndo a ~4,8 m/s, a lâmina passava antes de chegar | Começa a ~3,3 m |
| 73 | 2026-11-26 | Mosquete encostando/atravessando a perna ao andar | Coronha a ~9 cm do eixo da coxa (na pose do tiro e na guarda da baioneta) | Poses com folga de 19 cm (tiro) e 17 cm (baioneta), medidas contra todos os quadros do trote |
| 74 | 2026-11-26 | Ao trocar para a baioneta (X) aparecia a pose do tiro | O modo baioneta tocava a guarda do tiro até o primeiro golpe | A troca chama a guarda do combate na hora |
| 75 | 2026-11-26 | Soldado "robô" ao andar | Tronco/braços fixos em cima das pernas | Balanço do tronco sincronizado com o passo (ombros, lado, cabeça estável); arma segue o peito |
| 76 | 2026-11-26 | Blender fechou sozinho (e a sessão caiu junto) ao criar a "casca" do corpo | Remesh por voxel do corpo inteiro (Alpha_Surface + Alpha_Joints) pelo MCP; em segundo plano o processo também morria nesse passo | Sem remesh: roupas em anéis em volta dos ossos medidos por raios (BVH). Trabalho pesado só com `blender -b` (o `Soldado.blend` não é alterado) |
| 77 | 2026-11-26 | Roupa "transparente" na prévia (via-se a cartucheira pelas costas) | Faces dos tubos viradas para dentro | Ordem dos vértices corrigida (a, b, c, d) e face de dentro ao contrário |
| 78 | 2026-11-26 | Soldados cinza no jogo (material padrão) | `M_Farda` não compilava: parâmetro de textura do tipo Normal/Máscara sem textura padrão do mesmo tipo | Texturas da França como padrão dos parâmetros |
| 79 | 2026-11-26 | Sapatos com "espetos" no calcanhar/bico em algumas poses | Pesos dos sapatos vinham do ponto mais próximo do manequim (misturava ossos errados) | Sapato rígido: calcanhar→`foot`, bico→`ball`, cano mistura a canela |
| 80 | 2026-11-26 | Teste de colisão acusava ~5 cm em tudo | Medição pela normal da superfície mais próxima se confunde no vão entre as pernas (a calça é um tubo aberto) | Cápsulas nos ossos das pernas com o raio real da roupa (e do corpo nu para comparar) |
| 81 | 2026-11-26 | Cartucheira entrando na coxa direita correndo (até 9 cm) | Presa só ao quadril, baixa e perto da coxa | Mais alta e mais para trás + 20% de peso da coxa direita → saiu da lista |
| 82 | 2026-11-26 | Atlas de UV com só ~33% de uso | Mãos decimadas viraram centenas de ilhas pequenas | Ilhas das mãos 0,3×, rosto 1,6×, placas 1,5× → ~49% (FR) |
| 83 | 2026-11-26 | Mãos "quadradas" na 1ª pessoa | Mãos reduzidas a 16% dos triângulos | 38% no LOD0 (os LODs seguintes continuam leves) |
| 84 | 2026-11-26 | Abas da casaca entrando nas coxas (chute 8–11 cm, trote 3,5 cm) | Pele linear (sem osso próprio da aba): presas ao quadril a perna atravessa ao ir para trás; presas à coxa a outra perna encosta | Meio-termo medido: 40% da coxa na ponta, mais abertura e folga embaixo → trote ≤ 1,1 cm, chute 4–6 cm |
| 85 | 2026-11-26 | Coronha do mosquete atravessando a coxa direita (aparo dir./esq., chute, coronhada, recarga: 5–10 cm com a farda) | Poses-chave com a coronha baixa junto à perna; o chute ainda estava na guarda antiga (arma 10 cm abaixo) | `corrigir_coxa_mosquete.py`: gira/desloca a arma nas fontes `SRC_` até a coronha sair (raio da roupa FR/GB + 0,4 cm), reassa; chute levado à guarda atual → 0,0 cm em todas |
| 86 | 2026-11-26 | Exportar o FBX mudava TODAS as ações no osso `arma` | A pose parada do osso (ações que não o animam, ex. sabre) vai para o FBX; os scripts de edição deixavam outra pose ao salvar | O script guarda e devolve a pose parada e as restrições antes de salvar; FBX conferido: só as ações corrigidas mudam |
| 87 | 2026-11-26 | Coronha da guarda da baioneta entrando na coxa direita **andando/agachado** (2–4,6 cm com a farda) | Parado passava, mas no jogo as pernas do trote/agachado se misturam com o tronco da guarda e a coxa que vai à frente alcança a coronha baixa | `corrigir_guarda_baioneta.py`: guarda girada 2,4° em volta de um ponto a 1,1 m do punho (coronha 6,2 cm para fora), medida contra todos os quadros dos 13 trotes/agachados; o mesmo giro nas pontas dos 9 golpes que começam/terminam na guarda → 0,0 cm |
| 88 | 2026-11-26 | Pino (vareta) saindo do lugar nos golpes de baioneta (aparos, estocadas, coronhada, bloqueado, finta) | `blend()` (texto `eaw_rifle`) misturava cada osso no mundo, separado: a vareta fica a 1,15 m do punho e, quando o mosquete gira entre duas poses, ela andava em linha reta (cortando o arco) e saía do cano no meio do golpe (até 29 cm). Igual na 3ª e na 1ª pessoa (vídeo `Modelos/ex/erros/erro1.mp4`, 1ª pessoa) | Vareta zerada (presa à arma) nos 8 golpes, 3ª e 1ª pessoa (`AS_`, `SRC_`, `_FP`: 32 ações); `blend()` agora mistura a vareta no espaço da arma (aparo e coronhada refeitos na memória: 0,0 cm) |
| 89 | 2026-11-26 | Mapa do terreno salvo vazio (6 KB, "NO PLAYERSTART") | `new_level` falha se o mapa já existe (o registro de assets lê o disco ao abrir o commandlet) e os atores iam para um mundo sem nome | Apagar o `.umap` **antes** de abrir o commandlet; salvar com `EditorLoadingAndSavingUtils.save_map` |
| 90 | 2026-11-26 | Terreno com xadrez cinza no jogo | Amostrador de textura errado no `T_Perlin_Noise_M` (é "máscaras") → material não compila | `UMaterialExpressionTextureBase::GetSamplerTypeForTexture` em todas as texturas |
| 91 | 2026-11-26 | Grama não nascia no jogo (`-game`) | Fora do editor a engine não gera o mapa de grama (`CanRenderGrassMap` exige editor) | `BuildGrassMaps` no script com `-AllowCommandletRendering` e salvar no mapa |
| 92 | 2026-11-26 | Grama cinza lisa | Material da malha trocado pelo Python não ficou; e o vento (`SimpleGrassWind`) não compilava sem `AdditionalWPO` | Material passado no `OverrideMaterials` do tipo de grama; entradas soltas da função recebem zero |
| 93 | 2026-11-28 | QuadriFlow cancelava ("needs to be manifold") no corpo humano novo, e a redução por região desmanchava outras regiões | QuadriFlow do Blender 5.3 recusa a malha mesmo limpa e válida; na redução, as arestas selecionadas da região anterior continuavam marcadas | Redução por colapso (simétrica em X) região por região, marcando vértices **e arestas** de cada região (`Modelos/corpo/preparar_corpo.py`, `reduzir_regiao`) |
| 94 | 2026-11-28 | Normal map do corpo novo esmagado num canto e um triângulo gigante na UV | Colapso de lascas criava face duplicada (mesmos 3 vértices) que o unwrap não resolve; a costura da cabeça terminava num polo no topo do crânio | Remover faces duplicadas e fechar o furo (`limpar_lascas`); costura das costas sobe pela nuca e **passa por cima** do crânio |
| 95 | 2026-11-28 | Empacotamento da UV deixava ~60% da textura vazia | No Blender 5.3, `pack_islands` logo depois do unwrap (mesmo processo) não preenche; num arquivo recém-aberto funciona (com `use_uv_select_sync = True`) | Salvar, reabrir e só então empacotar (`empacotar_uv`) |
| 96 | 2026-11-28 | Giro do polegar levou uma tira da lateral do indicador (placa pendurada) e rasgou a base | Região do polegar só por "y < 0,036" sem limite de comprimento; corte reto em y na base | Limite de 10 cm ao longo do eixo do polegar + entrada suave perto da base (`ajustar_mao`) |
| 97 | 2026-11-28 | Cortar os sulcos dos dedos "à mão" (bisect + tampa) deixava pontas soltas | Os dois lados do corte ficavam com vértices no mesmo y e iam para o mesmo dedo | Recorte **booleano exato** (fatia de 3 mm) — devolve a malha fechada (`separar_dedos`) |
| 98 | 2026-11-28 | Pesos de calor do Blender: "failed to find solution", nenhum vértice com peso | Malha pequena com detalhe fino (frestas de 3 mm, olhos) | Rodar o calor com corpo e esqueleto em escala ×10 e voltar (`pesos_calor`) |
| 99 | 2026-11-28 | Preview com fio de arame (wireframe) saía em branco/cinza | O modificador Wireframe gera geometria enorme em arestas não-manifold | Preview sem wireframe |
| 100 | 2026-11-28 | Bake de posição (emissão) no corpo: "No active image found" | Com o `Corpo_Alto` (sem material) na cena, o bake de emissão do leve falha no Blender 5.3 | Assar a posição **antes** de trazer o alto; o AO (do alto) funciona normalmente depois (`etapa_pele`) |
| 101 | 2026-11-28 | Cabelo pintado com padrão de rede (moiré) | Ruído feito de ondas muito finas (1,2 mm) se alinha com os texels | Granulado aleatório por texel |
| 102 | 2026-11-28 | Pontes de combo com o pulso dobrado até 170° no meio | Entre duas poses-chave muito diferentes a rotação da mão era só interpolada; o `best_hand` escolhia giros sem ligação entre uma pose e a outra | `best_hand_c` com continuidade + alívio (inclina a lâmina até 36°) + poses intermediárias nas pontes + passe que resolve a mão de novo **quadro a quadro** seguindo o arco já animado (`hands_pass`), só onde a interpolação torce |
| 103 | 2026-11-28 | Machado com o pulso torcido ~180° no revés e no de cima pela esquerda | O fio (dica dos dedos) estava fixo; num revés o fio para a direita exige girar a mão ao contrário | O fio fica perto da dica, até 120° com custo por grau (modo `edge`) |
| 104 | 2026-11-28 | Punhos do desarmado com torção 90–175° | Polegar fixo no lado errado em várias poses | Modo `fist`: os nós dos dedos seguem a dica e o polegar gira livre (custo pequeno por grau) |
| 105 | 2026-11-28 | Mosquete em 1ª pessoa "fora da tela" em quase todo quadro | O medidor usava a câmera dos braços do sabre (inclinada 14°); no jogo a 1ª pessoa das armas de fogo usa o corpo de 3ª com o olho a 158 cm (`SetupFirstPerson`) | `cam_rifle` no `combate_completo.py` (mesma conta do `AEAWCharacter::SetupFirstPerson`) |
| 106 | 2026-11-28 | Compilação: C4458 "a declaração de 'Layers' oculta o membro da classe" | Variável local com o nome de um membro do `AEAWCharacter` | Renomeada para `VitLayers` (`VitrinePose`) |
| 107 | 2026-11-29 | Golpe especial da faca saía e não acertava | A estocada do especial termina 81 cm à frente, 40 à direita e 50 acima do centro do soldado; com a lâmina de 22 cm a janela de acerto era de poucos centímetros, e a ponta chega ~0,13 s depois de soltar, antes de a investida (prevista, limite 1100 cm/s) terminar | Investida mira 30 cm à esquerda do alvo e, por 0,25 s, o soldado é **conduzido** até o alvo ficar 72 cm à frente e 34 à direita (`UpdateSpecialGuide`, até 14 m/s). Só na faca |
