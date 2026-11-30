---
tags: [regras]
atualizado: 2026-11-26
---
# Combinados

- **Chivalry 2 só como estudo**: tempos, estrutura, técnica, vídeo do jogo como referência.
  Nada de usar assets deles (arquivos, malhas, texturas) nem retargetar animações. **Atualizado em 2026-11-29:** os dados das curvas podem ser usados (ver "Dados das curvas" abaixo).
- **Animações primeiro no Blender**, com **uma ida ao Unreal** depois do conjunto de teste do sabre
  (guarda, corte, parry, golpe bloqueado) para validar escala, 1ª pessoa e tempos. Depois o resto no Blender.
- **Economizar tokens**: uma sessão por assunto, logs filtrados, poucas capturas de tela.
- **Registrar tudo neste cofre** ao fim de cada etapa.

## Armas do soldado (2026-11-25)
- Só **2 armas**: uma de fogo (**mosquete ou pistola**) + uma de corpo a corpo (**espada/sabre, faca ou machado**).
- Achou uma arma no chão: chega perto, **segura a tecla (F) e aparece uma barra de 3 s**; a nova substitui a do mesmo tipo e a antiga é largada.

## Golpe especial (decisão do usuário, 2026-11-26)
- **Segurar o botão esquerdo por 3 s + W** = golpe especial. Na carga o soldado **puxa o braço para trás**; ao soltar **vai com força** (passo longo + estocada que atravessa o corpo).
- Sabre, faca e machado: movimento como no vídeo de referência `Modelos\ex\move1.mp4` (braço esquerdo aponta o alvo, lâmina atrás do quadril). Baioneta: investida como a **Fig. 9** do manual de baioneta (mosquete puxado para trás → estocada longa com as duas mãos).
- Efeito como no vídeo: a lâmina atravessa e o sangue jorra **pelas costas** da vítima por ~1,6 s.

## Baioneta e agachar (decisão do usuário, 2026-11-26)
- Combate da baioneta **como no vídeo `Modelos\ex\x1.mp4` em 3ª pessoa**: guarda com o mosquete na diagonal do peito, estocada da cintura, defesas alta (horizontal sobre a cabeça) e laterais (mosquete em pé). **O golpe especial não muda.**
- **Agachar e andar agachado só com pistolas e mosquetes/rifles** (modo tiro). Arma branca agachada: o usuário ainda vai estudar como o Chivalry faz.

## Melhoria do combate (decisão do usuário, 2026-11-26)
- Ordem: **1) movimento → 2) ataques → 3) defesas → 4) combos**. Foco em **suavidade**. Só o combate corpo a corpo.
- **Sem escudo** no jogo.
- **O golpe especial ("combo da força": segurar o botão esquerdo 3 s + W) não muda.**
- Combos por sequência simples de cliques (ex.: 2 cliques, 3 cliques, cliques + uma tecla) — escolher o mais fácil para o jogador.
- **Combos (2026-11-26):** 2 cliques = dois cortes; 3 cliques = golpe final de cima; 2 cliques + E = estocada final.
- Toda mudança de movimento/animação: conferir de novo o golpe especial (`-EAWAutoEspecial`), que não pode mudar (bug #70).
- **Recarga do especial (decisão do usuário, 2026-11-26):** depois de fazer o golpe especial, ele só funciona de novo **1 minuto** depois. Enquanto isso, W + clique vira o golpe normal e o HUD mostra "Golpe especial: N s".

## Fardas (2026-11-26)
- `Modelos\ex\Textures` e `Modelos\ex\Meshes` são arquivos **extraídos do Holdfast** → **só referência visual** (como o Chivalry 2). As fardas do jogo são feitas do zero por script; nenhuma malha ou textura deles entra no projeto.
- Toda mudança nas fardas: rodar de novo `teste_colisao.py` e conferir o golpe especial (150/160).

## Cabeça esfacelada (decisão do usuário, 2026-11-27)
- Se o jogador usar o **golpe especial**, **bater muito forte na cabeça** ou uma **bala de canhão pegar direto na cabeça**, a cabeça **esfacela**.
- Por isso **os chapéus ficam separados** do corpo (voam e caem no chão).
- Fazer quando começar a 1ª prioridade (cabeça e pescoço humanos). Referência visual: `Modelos\ex\esfacela.mp4` (só estudo, fora do Git).

## Canhão: o que acontece com quem é atingido (decisão do usuário, 2026-11-27)
- **Pegou só na cabeça:** a cabeça **esfacela** (ver "Cabeça esfacelada" acima).
- **Pegou direto no corpo:**
  1. **Impacto direto:** desmembramento ou destruição grave do corpo.
  2. **Impacto próximo:** o soldado é **arremessado**, fica ferido e perde o equilíbrio.
  3. **Impacto distante:** susto, poeira, som e efeito de pressão.
- **Física e dano da bala:** [[Canhão - dados físicos]] (Gribeauval 12 lb). Amputação **só por colisão real** com o membro. Balística, dano e gore em sistemas separados.
- O Claude propôs melhorias (item 4 do pedido) em [[Próximos passos]] → "Canhão"; **são sugestões, o usuário ainda decide**.

## Velocidade dos golpes e escudo (decisão do usuário, 2026-11-27)
- **Escudo não entra** no jogo (confirmado de novo depois da especificação de combate).
- Os golpes ficam **só um pouco mais rápidos** que hoje — **não** iguais aos da [[Referência - rig, locomoção e combate (especificação)]] (lá a preparação é 133–233 ms; a nossa é 0,45 s). O peso do golpe continua.

## Nomes próprios, nunca os das referências (decisão do usuário, 2026-11-28)
- **Não usar os mesmos nomes das referências** (Chivalry, Holdfast etc.) em nada do jogo: arquivos, assets, ossos, classes, variáveis, materiais, sockets, animações, classes de soldado.
- Nomes do jogo seguem o nosso padrão (`SK_Soldado`, `EAW...`, nomes em português). Nomes das referências só aparecem nas notas de estudo, para dizer de onde veio a informação.

## Priorização (decisão do usuário, 2026-11-27)
- O usuário deixou **o Claude decidir a ordem** das tarefas. A ordem está em [[Próximos passos]] → "Ordem geral". O usuário pode mudar quando quiser.

## Consultar a referência sempre (pedido do usuário, 2026-11-29)
- **Sempre consultar a referência** antes de decidir: dedos, movimentos, física, proporções, tempos, quedas, desmembramento. Ela é o guia de valores.
- **Posições e proporções:** usar a referência como medida (ver [[Próximos passos]] → rigs, decisão de deixar como a referência).
- **Dados das curvas (decisão do usuário, 2026-11-29):** pode **pegar os dados das curvas** da referência (valores, tempos, forma do movimento, ângulos das juntas) e **criar a nossa versão** com o nosso rig e o nosso gerador.
- **Não copiar e colar:** nada de arquivos, nomes, variáveis ou funções da referência. Tudo é recriado com nomes nossos (`AS_<Arma>_<Golpe>`, ossos `nome_lado`, funções em português).

## Câmera de 1ª pessoa no corpo a corpo segue a cabeça (decisão do usuário, 2026-11-29)
- Como a referência: a câmera fica nos olhos da animação e olha para onde a cabeça olha, **sem rolar** (horizonte reto), com uma suavização de ~50 ms.
- Implementado no jogo por inversão: a câmera continua presa à mira, e quem se move é o corpo de 1ª pessoa (`AEAWCharacter::UpdateHeadCamera`). A mira do jogador não muda.
- Vale para as famílias feitas pelo sintetizador (hoje: faca). As outras seguem com os braços antigos até serem refeitas.

## Comparação com a referência: só movimento (2026-11-29)
- Ao comparar com o jogo da referência (imagens, vídeo), comparar **movimento, tempo, enquadramento e física**. A arte dela (luvas, material da espada, cenário) é particular do jogo da referência e **não entra** na comparação nem no nosso jogo. A nossa arte é napoleônica e própria (armas de `C:\gameteste`).

- **Ideias novas que o usuário manda (documentos, PDFs, sugestões): só documentar no cofre, não implementar** até ele pedir (2026-11-30: replay de morte, reação a explosão, bala de canhão, granadas).
- **Uniformes congelados (decisão do usuário, 2026-11-30):** ficam só os 2 que existem (FR e GB), sem trabalho novo neles até animações, física e combate ficarem prontos. Servem de teste visual (manga, coxa, abas). O gerador continua refazendo os dois sozinho quando o esqueleto muda.
  - Depois do combate pronto: **uniforme modular** — um corpo base (mesmo esqueleto e animações) + peças trocáveis (casaca, chapéu/barretina, correame, mochila) + cor e detalhes pela textura. Só então outros países ("escolher peças e cores", sem mexer nas animações).
- **Golpe especial congelado (decisão do usuário, 2026-11-30):** sem especial, como a referência (ela não tem). No código fica comentado: `MeleeTypes.h`, linha `Attacks.Add(EAttackDirection::Special, Special)` — descomentar para voltar. Todo o resto (carga, condução da faca, efeitos, animações `AS_*_Especial`) continua no projeto.
- **Corte de membro (decisão do usuário, 2026-11-30):** perna só com sabre e machado em golpe de corte; baioneta golpeia do tronco para cima (tronco, garganta, cabeça) e não arranca membro; faca não corta perna.
- **Baioneta na cabeça pode degolar** (decisão do usuário, 2026-11-30), mas não arranca braço nem perna.
- **Não se atira deitado no jogo, só agachado** (usuário, 2026-11-30).
