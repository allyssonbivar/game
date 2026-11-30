---
tags: [caminhos]
atualizado: 2026-11-26
---
# Onde está cada coisa

| O quê | Caminho |
|---|---|
| Este cofre (Obsidian) | `Desktop\Projeto\game\gamewarlog\gamewar\` |
| Projeto Unreal (C++) | `Desktop\Projeto\game\EmpiresAtWar\` |
| Personagem e animações | `Desktop\Projeto\game\Modelos\Soldado.blend` |
| FBX exportado para o Unreal | `Desktop\Projeto\game\Modelos\Export\SK_Soldado.fbx` (+ `SK_Arma_*`, `SK_Peca_*` do corpo antigo) — gerados por `Modelos\animacoes\ossos_novos.py -- exportar` |
| Ossos novos (spine_04, torção) — criar, pesos, prévia, medida | `Modelos\animacoes\ossos_novos.py` (`aplicar`, `exportar`, `ossos`, `previa`, `medir`); no jogo `EAWAnimInstance::ApplyTwistBones` |
| Script de importação no Unreal | `EmpiresAtWar\Scripts\import_soldado.py` |
| Física do esqueleto (rodar após reimportar) | `EmpiresAtWar\Scripts\refazer_fisica.py` → `Source\EmpiresAtWar\Tools\EAWEditorTools.cpp` |
| Peças do desmembramento | Blender → `Modelos\Export\SK_Peca_*.fbx` → `Scripts\import_pecas.py` → `/Game/Personagem/Pecas` |
| Materiais de sangue (antigos: gotas e ferida) | `Scripts\criar_materiais_sangue.py` → `/Game/Efeitos/M_Sangue` |
| Texturas de sangue e fumaça | `Scripts\gerar_texturas_efeitos.py` (Python com numpy/Pillow) → `Texturas\*.png` |
| Materiais de sprite (fumaça, sangue, névoa, mancha) | `Scripts\criar_materiais_efeitos.py` → `/Game/Efeitos/M_Fumaca_Sprite`, `M_Sangue_Sprite`, `M_Sangue_Nevoa`, `M_Sangue_Mancha` (editor fechado; `EAW_SO_TEXTURAS=1` só reimporta texturas) |
| Sprites (código) | `Source\EmpiresAtWar\Effects\EAWSprites.h`, `EAWBloodFX`, `EAWSmokeFX` |
| Morte por tiro no pescoço | Blender `AS_Morte_Pescoco` (de `Modelos\ex\Dying.fbx`, Mixamo, fora do Git) → `EAWCharacter::StartNeckDeath` |
| Gotas, manchas e jato (C++) | `Source\EmpiresAtWar\Effects\EAWBloodFX.h/.cpp` |
| Corte de membros | `EAWCharacter.cpp` → `NoteHit`, `TryDismember`, `AddCap`, `ClearGore` |
| Tela vermelha | `Source\EmpiresAtWar\EAWHUD.h/.cpp` |
| Personagem/animações no Unreal | `EmpiresAtWar\Content\Personagem\` |
| Capturas dos testes | `EmpiresAtWar\Saved\Testes\` |
| Backup antes da escala 1 | `Desktop\Projeto\game\Modelos\Soldado_backup_antes_escala.blend` |
| FBX do Mixamo (Y Bot) | `Desktop\Projeto\game\Modelos\Soldado_TPose.fbx` |
| Documentos de concepção | `Desktop\Projeto\game\*.pdf` |
| Referência Chivalry 2 (só estudo) | `Downloads\0b91b3ee...\Output\Exports\TBL\` |
| REA (engenharia reversa) | `Documents\testar\rea\` + Node portátil em `Documents\testar\.tools\` |
| Ghidra 12.2 | `Documents\ghidra_12.2_PUBLIC\` |
| Unreal Engine 4.27 | `C:\Program Files\Epic Games\UE_4.27\` |
| Baioneta do vídeo x1 e agachado (poses e montagem) | `Soldado.blend` → texto `eaw_baioneta` (`build_bay()`, `build_crouch()`; precisa de `eaw_rifle_anims` antes) |
| Agachado no animador | `Source\EmpiresAtWar\Animation\EAWAnimInstance.cpp` (camada agachada + arma presa ao quadril) |
| Referência baioneta/agachar/fumaça (só estudo, fora do Git) | `Modelos\ex\x1.mp4` |
| Ataques da fase 2 (golpe correndo, salto, chute) | `Soldado.blend` → texto `eaw_ataques` (`build_attacks()`, `build_attacks_fp()`) |
| Fardas (gerador das malhas, pesos, UV, LODs, FBX) | `Modelos\fardas\gerar_fardas.py` + `fardas_lib.py` → `blender -b Modelos\Soldado.blend --python Modelos\fardas\gerar_fardas.py -- exportar` |
| Texturas das fardas | `Modelos\fardas\gerar_texturas_fardas.py` (Python 3.11 com numpy/Pillow) → `EmpiresAtWar\Texturas\Fardas\T_Farda_<FR/GB>_C/N/ORM.png` |
| Prévia das fardas em poses / teste de colisão | `Modelos\fardas\preview_poses.py`, `teste_colisao.py` (rodam no `Modelos\fardas\dados\fardas_gerado.blend`, gerado, fora do Git) |
| Tirar o mosquete da coxa nas animações | `Modelos\fardas\corrigir_coxa_mosquete.py` + `raios_roupa_max.json` (roda no `Soldado.blend`; comando e escolhas no cabeçalho) |
| Guarda da baioneta fora da coxa andando/agachado | `Modelos\fardas\corrigir_guarda_baioneta.py` (roda no `Soldado.blend`; `analisar` só mede, `corrigir` salva; giro também no `G2_AJUSTE` do texto `eaw_baioneta`) |
| Trocar ações novas no blend das fardas (antes do teste de colisão) | apagar as ações mexidas no `fardas_gerado.blend` e trazer do `Soldado.blend` (`bpy.data.libraries.load`, `link=False`) |
| FBX das fardas | `Modelos\Export\SK_Soldado_FR(_LOD1..3).fbx`, `SK_Soldado_GB(...)`, `SK_Peca_FR_*`, `SK_Peca_GB_*` |
| Importar fardas no Unreal | `EmpiresAtWar\Scripts\import_fardas.py` (editor fechado) → `/Game/Personagem/Fardas` |
| Nação no código | `EAWCharacter` (`Nacao`, `AplicarNacao`) e `EAWGameMode` (`NacaoDoJogador`, `NacaoDoBot`, `SpawnSoldier`) |
| Referência de fardas (Holdfast extraído, só estudo, fora do Git) | `Modelos\ex\Textures`, `Modelos\ex\Meshes` |
| Mapa de teste com terreno e grama | `EmpiresAtWar\Content\Mapas\Teste_Terreno.umap` + `Content\Mapas\Terreno\` (tufo, materiais, tipo de grama) |
| Criar/refazer o mapa do terreno | apagar `Content\Mapas\Teste_Terreno.umap` e rodar `Scripts\criar_mapa_terreno.py` (editor fechado, `-AllowCommandletRendering`; comando no cabeçalho) |
| Ferramentas C++ do terreno/grama | `Source\EmpiresAtWar\Tools\EAWEditorTools.cpp` (`CriarTerreno`, `CriarMaterialTerreno`, `CriarMaterialGrama`, `CriarTipoGrama`, `ConstruirMapasGrama`) |
| Medir o peso da grama | `EmpiresAtWar\Teste_Grama.bat` → `Source\EmpiresAtWar\Tools\EAWBench.cpp` (`-EAWBench=`) |
| Texturas do Starter Content (Epic, livres) | `EmpiresAtWar\Content\StarterContent\Textures\` (só as usadas) |
| T-pose humano do usuário (original, 1,5 M triângulos) | `Desktop\Projeto\game\referencia\chagecharacter\T-Pose.obj` (fora do Git) |
| Corpo humano novo (escala, malha leve, UV, bake, pele, pesos) | `Modelos\corpo\preparar_corpo.py` (alto → leve 10000 → bake → pele → pesos calor) → `Modelos\corpo\dados\` (fora do Git): `corpo_pesos.blend`, `T_Corpo_C/N/ORM.png`, `T_Olho_C.png` |
| Texturas do corpo para o Unreal | `EmpiresAtWar\Texturas\Corpo\` (T_Corpo_C/N/ORM, T_Olho_C) → `/Game/Personagem/Fardas/M_Pele`, `M_Olho` (pelo `import_fardas.py`) |
| Referência da cabeça esfacelada (só estudo, fora do Git) | `Modelos\ex\esfacela.mp4`; morte sem cabeça: `Modelos\ex\DyingWithouthead.fbx` |
| Todas as animações de ataque e defesa (armas brancas e desarmado) | `Modelos\animacoes\combate_completo.py` (etapas `gerar`, `exportar`, `folha`; comando no cabeçalho) → `Modelos\animacoes\dados\Combate.blend` + `relatorio.json` + `folhas\` (fora do Git, refazer rodando) |
| FBX das animações de combate | `Modelos\Export\AS_Combate.fbx` |
| Importar as animações de combate no Unreal | `EmpiresAtWar\Scripts\import_combate.py` (editor fechado) → `/Game/Personagem/Combate` (não mexe no resto) |
| Vitrine de animações no jogo (foto de cada uma) | `-EAWVitrine=Faca_,Machado_Corte` → `EAWGameMode::SetupVitrine/VitrineStep` + `AEAWCharacter::VitrinePose` → `Saved\Testes\vitrine\` |
| Catálogo das animações de referência (só estudo) | [[Animações de combate - catálogo]]; fontes em `Desktop\Projeto\game\referencia\Modelos\animacoes` e `referencia\relatorio\relatorio_teste` |
