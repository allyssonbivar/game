---
tags: [referencia, animacao, combate]
atualizado: 2026-11-27
---
# Especificação técnica — rig, empunhadura, locomoção, combate e desmembramento

Trazida pelo usuário (2026-11-27). **Só estudo** ([[Combinados]]): o texto diz vir da análise de "esqueletos base extraídos" (anonimizados como `Rig_Humanoide_Base`) — usar números e ideias, **nada de assets, curvas ou animações de outro jogo**.
Comparação com o que já temos: seção final "Notas do Claude". Ver também [[Referência - movimento e combate (primeira fase)]].

## 1. Rig e empunhadura
### 1.1 Ossos
- **Raiz/pelve:** `Root` (sem rotação de malha); `Pelvis` (centro de massa; root motion horizontal, agachar/pular).
- **Tronco:** `Spine_01..03` (torção dividida para não deformar); `Clavicle_L/R`; `Neck`, `Head` (look-at).
- **Braços + ossos de torção:** `UpperArm_L/R` + `UpperArm_Twist_01/02` (evita o "estrangulamento" ao torcer); `LowerArm_L/R` + `LowerArm_Twist_01`; `Hand_L/R`.
- **Dedos completos:** cada dedo com metacarpo (quando há) e 3 falanges → mão se ajusta ao cabo por IK.
- **Pernas:** `Thigh` + `Thigh_Twist_01`, `Calf` + `Calf_Twist_01`, `Foot`, `Ball` (IK de pés em terreno irregular).
- **Armas:** `Weapon_Socket_Spine` (costas), `Weapon_Socket_Hip_L/R` (quadril), `Hand_Hold_L/R` (item na mão).

### 1.2 Sockets
| Socket | Osso | Função | Orientação |
|---|---|---|---|
| `Socket_Empunhadura_Dir` | `Hand_R` | arma principal de mão | eixo do cabo; polegar em +Z |
| `Socket_Empunhadura_Esq` | `Hand_L` | 2ª mão / reversa | espelhado |
| `Socket_Bainha_Cintura` | `Spine_01` ou `Pelvis` | bainha da espada curta | 45° para saque reverso |
| `Socket_Coldre_Coxa` | `Thigh_R` | coldre da adaga | face externa da coxa |
| `Socket_Suporte_Costas` | `Spine_03` | machado nas costas | entre as escápulas |

### 1.3 Pegada por arma
- **Machado curto:** mão direita no terço de baixo do cabo, dedos 90% fechados; esquerda (2 mãos) no terço de cima empurrando para baixo; pulso de rigidez média.
- **Espada curta:** punho firme, polegar cruzando o indicador; fio alinhado ao antebraço (estocada firme).
- **Faca/adaga:** pegada invertida (picador de gelo) ou normal (martelo), alternando pelo estado; dedos tensos.
- **Desarmado:** punhos fechados, polegar travado sobre médio e indicador, mãos na altura das maçãs do rosto, cotovelos colados às costelas.

## 2. Locomoção em combate
### 2.1 Ciclos
- **Parado:** respiração por ruído em `Spine_02` e clavículas, **0,8 Hz**.
- **Andar/correr:** centro de gravidade **5 cm mais baixo** que fora de combate.
- **Arrancada/freada:** por **inercialização**; a freada joga o embalo para os joelhos e inclina o tronco para trás.
- **Giro no lugar (90°):** quando gira mais de **45°/s** sem andar.

### 2.2 Em guarda
- **Strafe:** Blend Space 2D, −200 a 200 cm/s nos dois eixos; tronco sempre para o alvo travado.
- **Passinhos de ajuste:** 15–30 cm a cada pequena mudança de direção (sem pé deslizando).
- **Esquivas** (frente, trás, lado): invulnerabilidade parcial nos primeiros **30%** da animação.

### 2.3 Camadas
- **Pernas:** `Spine_01` para baixo — locomoção, pulos, aterrissagens.
- **Tronco/braços:** `Spine_02` para cima — ataques, defesas, reações.
- Peso entre as camadas suavizado em **0,15 s** (atacar correndo sem tranco).

## 3. Ataques e defesas
### 3.1 Golpes
- **Machado:** corte horizontal começando no quadril oposto (`Pelvis` → `Spine_03` → ombro); golpe de cima com os braços acima da cabeça e queda guiada pelo peso.
- **Espada curta:** estocada reta com o antebraço girando para dentro no final; corte diagonal em arco de **120°** (pulso e cotovelo como alavanca).
- **Faca:** golpes curtos e rápidos, pegada invertida para estocada de cima.
- **Desarmado:** socos (giro do pé e joelho do mesmo lado subindo pela cadeia até os nós dos dedos); chute frontal no centro de massa para quebrar a postura.

### 3.2 Defesas e reações
- **Guarda** em zonas (alta, esquerda, direita, baixa): **−80% de dano**, absorve todo o embalo de golpes leves.
- **Parry no tempo certo:** janela de **150 ms** no começo da defesa; corta a animação do atacante e o deixa atordoado.
- **Desvio (deflect):** joga a força para fora do eixo, sem gastar stamina.
- **Quebra de guarda:** barra de postura em zero → recuo fundo, exposto a golpe crítico (execução).
- **Reações ao acerto** em 4 quadrantes (frente, costas, esquerda, direita), misturadas pela direção do golpe.

## 4. Tempos e suavização (60 FPS)
| Fase | Quadros | ms | Função |
|---|---|---|---|
| 1. Preparação | 8–14 | 133–233 | o inimigo lê o golpe; pode ser cancelada por esquiva ou dano |
| 2. Ativa (acerto ligado) | 4–8 | 66–133 | rastros de colisão ligados; sem input |
| 3. Recuperação | 12–25 | 200–416 | volta à guarda; **janela de combo nos últimos 30%** |
- **Curvas:** aceleração quadrática na preparação; **pico de aceleração no 1º quadro da fase ativa**; root motion batendo com o deslocamento da malha; curva `Curve_HandIK_Weight` solta a 2ª mão pouco antes do golpe de uma mão e devolve no fim.
- **Misturas:** 0,12 s na locomoção; **0,05 s** nas reações a acerto; **inercialização** em toda troca brusca de estado (ex.: correndo e levar golpe).

## 5. Peso, física e desmembramento
### 5.1 Peso por arma
- **Faca:** massa perto da mão; preparação ~**100 ms**.
- **Espada curta:** massa a 1/3 da lâmina; tronco compensa nos cortes circulares.
- **Machado:** massa na cabeça de aço; forte **arrasto/continuação** — no golpe que erra, o tronco vai à frente na recuperação.

### 5.2 Colisão e ragdoll parcial
- **Hit-stop:** congela atacante e defensor **4–8 quadros** (67–133 ms) no golpe pesado.
- **Rebote** em escudo/superfície dura → animação de desvio e o combo para.
- **Animação física parcial** de `Spine_03` até `Hand_R` em impacto forte.

### 5.3 Desmembramento
- **Ossos de corte:** `Neck` (decapitação), `UpperArm_L/R`, `LowerArm_L/R` (antebraço), `Calf_L/R`.
- **Só corta se:** 1) golpe de corte; 2) arma a mais de **850 cm/s** no impacto; 3) golpe **perpendicular ao osso, até 35°** de desvio.
- **Como:** esconde o segmento (máscara de opacidade ou troca de malha) → cria a peça cortada na pose do osso → impulso na direção do golpe → sangue preso ao coto.

## 6. No Unreal 4.27
1. AnimBP: **Layered blend per bone** com cache de pose; **inertial blending** ligado.
2. Montages `AM_Ataque_*` com notifies `Hitbox_Active_Start/End`, `Combo_Window_Open/Close`, `Footstep_Cue`.
3. Blend Space `BS_Locomocao_Combate`: grade 3×3, −200 a 200 cm/s, interpolação de 0,1 s.
4. Physics Asset: esferas/cápsulas com limites angulares firmes em coluna, clavícula e pescoço.

## Notas do Claude — comparação com o Empires at War (nada mudado)
- **Já batem:** hit-stop 0,07 s / 0,09 s no parry (dentro de 67–133 ms); camadas pernas × tronco (nossa divisão é em `spine_01`, a spec usa `Spine_02`); passinhos de lado ao girar parado; física temporária no tronco ao levar golpe (~0,35 s); desmembramento por esconder osso + peça com física + sangue no coto; Physics Asset de 18 corpos com limites.
- **Diferenças para o usuário decidir:**
  - **Tempos:** nosso sabre é bem mais lento — preparação **0,45 s**, golpe 0,30 s, recuperação 0,55 s (estilo Chivalry, "peso"). A spec é de jogo de ação rápido (133–233 ms). **Decisão (2026-11-27): só um pouco mais rápido que hoje, não igual à spec.**
  - **Sem escudo** no jogo — confirmado pelo usuário em 2026-11-27 ([[Combinados]]): o "rebote" vale para golpe bloqueado por arma (já temos `AS_Sabre_Bloqueado`).
  - **Desmembrar por velocidade e ângulo** (850 cm/s, ±35°) seria melhor que o nosso (corta no golpe que derruba, pela região). Antebraço não existe ainda no nosso corte.
  - **Ossos de torção:** o Y Bot não tem; hoje o antebraço leva 50% da torção da mão por restrição. Entram junto com as mãos novas (prioridade 2).
  - **Giro parado:** nossos pés viram depois de 70°; a spec usa 45°/s.
  - **Inercialização/Montages/Blend Space:** não usamos AnimBP (animador em C++, `EAWAnimInstance`); a mistura entre golpes é de 0,1 s. O nó de inercialização do 4.27 é de AnimBP — avaliar se vale trazer.
  - **Esquiva com invulnerabilidade, execução e barra de postura** não existem; desarmado e soco também não.
  - **Bainhas/coldres:** útil para mostrar a 2ª arma no corpo (sabre na cintura, pistola no coldre) (conferir como a arma guardada aparece hoje).
- **Parry:** conferir a janela atual contra os 150 ms.
