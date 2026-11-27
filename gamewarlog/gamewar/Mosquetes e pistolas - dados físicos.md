---
tags: [referencia, armas]
atualizado: 2026-11-27
---
# Mosquetes e pistolas napoleônicas (1800–1815) — dados físicos

Referência trazida pelo usuário (2026-11-27): armas de pederneira, carga pela boca, bala esférica de chumbo.
Canhões: [[Canhão - dados físicos]] (França) e [[Canhão britânico - dados físicos]].

## 1. Mosquete britânico — Brown Bess (India Pattern)
| Parâmetro | Valor |
|---|---|
| Mecanismo | pederneira |
| Calibre | 19,05 mm (0,75 pol.) |
| Bala | 17,6 mm, ~35,3 g |
| Comprimento total / cano | 140 cm / 99 cm |
| Peso da arma | 4,39 kg |
| Tiros | 1; ~3 por minuto |
| Precisão prática | 45–90 m |
| Alcance efetivo | variável, até ~180 m |

Fontes citadas: Royal Armouries, American Battlefield Trust.

## 2. Mosquete francês — Charleville 1777
| Parâmetro | Valor |
|---|---|
| Mecanismo | pederneira |
| Calibre | 17,5 mm (0,69 pol.) |
| Bala | ~16,5 mm, ~27 g |
| Comprimento total / cano | ~152 cm / ~114 cm |
| Peso da arma | ~4,5 kg |
| Tiros | 1; 2–3 por minuto |
| Precisão prática | ~45–90 m |

Varia com a versão e o ano de fabricação.

## 3. Pistola britânica de pederneira (militar)
| Parâmetro | Valor |
|---|---|
| Calibre | ~13 mm |
| Bala | 13,34 g (tabela britânica de 1801: 34 balas por libra) |
| Tiros | 1; cadência depende do soldado |
| Cano / carga | liso / pela boca |
| Precisão | curta distância |

## 4. Pistola francesa de cavalaria
- Pederneira, cano liso, bala de chumbo, 1 tiro, carga pela boca, curta distância. **Calibre varia com o modelo.**
- Separar pistolas de **cavalaria, infantaria e oficiais** (medidas diferentes).
- No jogo já existe a **An IX (1801)** de cavalaria: ver [[Estado atual]] → "Pistola An IX".

## 5. Unidades no Unreal e dados das balas
cm · kg · cm/s · cm/s² · N · J · gravidade −980 cm/s².

| Propriedade | Brown Bess | Charleville | Pistola britânica |
|---|---|---|---|
| Massa (kg) | 0,0353 | 0,027 | 0,01334 |
| Diâmetro (mm) | 17,6 | 16,5 | ~13 |
| Forma / material | esfera de chumbo | esfera de chumbo | esfera de chumbo |
| Explosivo | não | não | não |

## 6. Física da bala
$$E_c=\frac{m v^2}{2} \qquad p=m\,v \qquad F_g=m\,g \qquad F_d=\tfrac{1}{2}\,\rho\,C_d\,A\,v^2$$
(ρ densidade do ar, C_d coeficiente de arrasto, A área frontal.)
- A velocidade varia muito: estudos dão **~213 a 457 m/s** para o Brown Bess (fonte citada: npshistory.com).

## 7. Colisão
| Alvo | Comportamento |
|---|---|
| Soldado | dano localizado — cabeça crítico, tronco grave, braço/perna ferimento localizado |
| Madeira | pode atravessar |
| Pedra | pode ricochetear |
| Metal | colide, pode desviar |
| Chão | impacto e marca no terreno |
| Água | respingo e desaceleração |

## 8. Efeitos e animações
Disparo → fumaça · saída → clarão na boca · recuo → ombro e braços · acerto no corpo → reação · chão → poeira · madeira → lascas · ferimento → animação localizada · morte → ragdoll.

## 9. Cadência
Brown Bess 3/min · Charleville 2–3/min · pistola: depende do soldado. A recarga inclui pôr a munição, socar, preparar a arma e armar a pederneira.

## 10. Organização sugerida pela referência
`Weapons/Muskets` (`BP_BrownBess`, `BP_Charleville1777`, `BP_MusketBase`), `Pistols` (`BP_BritishFlintlock`, `BP_FrenchFlintlock`, `BP_PistolBase`), `Physics` (`BP_LeadBall`, `BP_ProjectileCollision`, `BP_BallisticSystem`), `Damage` (`BP_BodyDamage`, `BP_LimbDamage`, `BP_Dismemberment`).
Recomendação: **um sistema balístico só para todas as armas**, com propriedades por arma (bom para o multiplayer). Próximo passo sugerido: **uma tabela única** de canhões, mosquetes, pistolas e rifles, britânicos e franceses.

## Notas do Claude (conferência e comparação com o jogo)
- Contas (chumbo 11,34 g/cm³): Charleville 16,5 mm → **26,7 g** ✔; pistola 13 mm → **13,0 g** ✔ e 453,6 g ÷ 34 = 13,34 g ✔; calibres 0,75 pol. = 19,05 mm ✔ e 0,69 pol. = 17,5 mm ✔.
- ⚠ **Brown Bess:** uma esfera de 17,6 mm pesa **~32,4 g**, não 35,3 g; 35,3 g pediria ~18,1 mm. Decidir qual dos dois vale (diferença pequena no jogo).
- **Hoje no jogo** (`EAWFirearmTypes.h`, um mosquete para as duas nações): 420 m/s, 27,5 g, **17,5 mm** (é o calibre do cano; a bala do Charleville tem 16,5 mm), recarga 15 s (3 tiros/min dariam ~20 s). Pistola An IX: 22 g / 16,5 mm a 220 m/s (uma esfera de chumbo de 16,5 mm pesa ~26,7 g).
- O projeto é C++ sem Blueprints: o equivalente da organização acima é a struct de parâmetros por arma que já existe (`EAWFirearmTypes`) + o rastreio de bala do `EAWFirearmComponent`, que já é compartilhado.
- **A fazer** (em [[Próximos passos]]): mosquete próprio de cada nação (Brown Bess × Charleville), pistola britânica, ricochete/penetração por material e a tabela única de armas.
