---
tags: [referencia, canhao]
atualizado: 2026-11-27
---
# Artilharia britânica napoleônica — dados físicos

Referência trazida pelo usuário (2026-11-27): canhões britânicos de 1800–1815, sobretudo na Guerra Peninsular.
O francês está em [[Canhão - dados físicos]]. Efeitos no soldado: [[Combinados]] → "Canhão".
**Não confundir o 12 libras britânico com o 12 libras francês**: nome parecido, bala e medidas diferentes (libra inglesa 453,6 g × francesa 489,5 g).

## 1. Canhões de campanha
| Parâmetro | 6 libras | 9 libras | 12 libras |
|---|---|---|---|
| Tubo | bronze | bronze | bronze ou ferro |
| Massa da bala | 2,72 kg | 4,08 kg | 5,44 kg |
| Calibre (alma) | 93,2 mm | 106,7 mm | 117,4 mm |
| Bala | esférica, maciça, sem explosivo | idem | idem |
| Carregamento / alma | pela boca, lisa | idem | idem |

- O 12 libras **Blomefield** tinha versões pesada, média e leve; a média ganhou importância na campanha.
- A bala era um pouco menor que o calibre (folga).

> Conferido pelo Claude: 6/9/12 libras inglesas = 2,72 / 4,08 / 5,44 kg ✔. Os 93,2 / 106,7 / 117,4 mm são o **calibre do cano** (3,668 / 4,2 / 4,623 pol.), não a bala.
> Uma esfera de ferro com essas massas mede **~8,9 / 10,2 / 11,2 cm** → usar esses diâmetros na colisão da bala (raio 4,45 / 5,1 / 5,6 cm).

## 2. Modelo de referência: Blomefield 12 libras
| Parâmetro | Valor |
|---|---|
| Projeto | Thomas Blomefield (Inglaterra) |
| Calibre | 4,623 pol. = 11,74 cm |
| Comprimento (versão média) | ~1,99 m |
| Peso do tubo | ~920 kg |
| Bala | 5,44 kg, ferro, maciça |
| Sistema | antecarga, alma lisa |

## 3. Física
- Gravidade 9,81 m/s²; trajetória parabólica; resistência do ar; perda de velocidade progressiva.
- **Ricochete** possível; penetração depende do material; deformação possível em impactos extremos; **não explode**.
- ⚠ **Sem velocidade inicial documentada** para todos os modelos britânicos (a referência não inventa valores).
  **Pendente (decidir):** velocidade de cada calibre. Provisório para testes: os mesmos 390 m/s do francês. Só para comparar, a 390 m/s a energia seria ~207 kJ (6 lb), ~310 kJ (9 lb), ~414 kJ (12 lb) — **valores hipotéticos**.

## 4. No Unreal
| Propriedade | 6 libras | 9 libras | 12 libras |
|---|---|---|---|
| Massa (kg) | 2,72 | 4,08 | 5,44 |
| Calibre (cm) | 9,32 | 10,67 | 11,74 |
| Diâmetro da bala para colisão (cm, conta do Claude) | ~8,9 | ~10,2 | ~11,2 |
| Gravidade (cm/s²) | −980 | −980 | −980 |
| Forma | esfera | esfera | esfera |
| Ricochete / explosão | sim / não | sim / não | sim / não |

## 5. Dano nos soldados
| Região | Evento |
|---|---|
| Cabeça | fatal (→ esfacela) |
| Pescoço | crítico |
| Tronco | catastrófico |
| Braço | ferimento ou amputação |
| Perna | ferimento ou amputação |
| Impacto próximo | queda e atordoamento |
| Impacto no terreno | poeira e fragmentos |

- Amputação **só pela colisão com a região do corpo**, nunca por distância fixa (mesma regra do francês).

## 6. Organização sugerida pela referência
`BP_British_Cannon_6PDR`, `_9PDR`, `_12PDR`, `BP_Cannonball_Physics`, `BP_Cannonball_Collision`, `BP_Character_DamageZones`, `BP_Dismemberment_System`, `BP_Cannon_Impact_Effects`.
> Nota do Claude: o projeto é em C++ sem Blueprints. Equivalente: **uma** classe de canhão com uma tabela de calibres (FR 4/8/12, GB 6/9/12: massa, diâmetro, velocidade) + bala com varredura de esfera quadro a quadro (servidor) + dano por região no `WoundComponent` + corte/esfacelamento no sistema de gore que já existe + efeitos (poeira, som, câmera) em cada máquina. As mesmas 3 partes separadas do francês: balística, dano, gore.

## 7. Referências (da pesquisa do usuário)
- *Wellington's Big Bang – British 12-pounders* (The Napoleon Series) — sistema Blomefield.
- *Eighteenth-Century English Smoothbore Artillery* — evolução da artilharia britânica.
- *Encyclopedia Britannica – Cannon, the Art of Casting* — dimensões históricas.
