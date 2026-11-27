---
tags: [referencia, canhao]
atualizado: 2026-11-27
---
# Canhão francês Gribeauval de 12 libras — dados físicos

Referência trazida pelo usuário (2026-11-27) para implementar o canhão com **bala maciça de ferro**.
Britânico (6/9/12 libras, Blomefield): [[Canhão britânico - dados físicos]] — não confundir os dois 12 libras.
Efeitos no soldado: [[Combinados]] → "Canhão" e [[Próximos passos]] → "Canhão".

## 1. Canhão e projétil
| Parâmetro | Valor |
|---|---|
| Modelo | Gribeauval (França, Guerras Napoleônicas) |
| Calibre nominal | 12 libras francesas |
| Massa da bala | 5,88 kg |
| Diâmetro | ~11,7 cm |
| Material / formato | ferro fundido, esférica |
| Munição | bala maciça, **sem explosivo** |
| Propulsão | pólvora negra |

## 2. Física
| Parâmetro | Valor |
|---|---|
| Velocidade inicial (do modelo) | 390 m/s |
| Gravidade | 9,81 m/s² |
| Energia cinética inicial | 447.174 J |
| Momento linear inicial | 2.293,2 kg·m/s |
| Resistência do ar | depende da velocidade |
| Trajetória | parabólica |
| Ricochete | possível |

$$E_c=\frac{m v^2}{2} \qquad p = m\,v \qquad F_g = m \cdot 9{,}81$$

> Conferido pelo Claude: 5,88 × 390² / 2 = 447.174 J; 5,88 × 390 = 2.293,2 kg·m/s; esfera de ferro (7,2 g/cm³) de 5,88 kg tem ~11,6 cm de diâmetro. Bate.
> Para comparar: a bala do mosquete tem ~1.800 J (≈250 vezes menos).

## 3. Comportamento balístico
- Perde velocidade com o ar; cai com a gravidade.
- Ao bater no chão pode **ricochetear** (depende do ângulo, da velocidade e do chão).
- Pode **atravessar** obstáculos, conforme a resistência e a espessura deles.
- **Não explode.**

## 4. Dano nos soldados
| Região atingida | Resultado |
|---|---|
| Cabeça | fatal (→ cabeça **esfacela**, ver [[Combinados]]) |
| Pescoço | crítico |
| Tronco | catastrófico |
| Braço | localizado |
| Perna | localizado ou amputação |
| Impacto no chão perto | queda e reação |
| Fragmentos secundários | localizado |

- **Regra:** a amputação só acontece se a bala **colidir de verdade** com o membro — nunca por distância arbitrária.

## 5. No Unreal
| Propriedade | Valor |
|---|---|
| Distância | cm |
| Massa | kg |
| Velocidade inicial | 39.000 cm/s |
| Gravidade | −980 cm/s² |
| Simulação | física dinâmica |
| Colisão | complexa no terreno; simplificada nos personagens |
| Ricochete | material físico + cálculo de colisão |
| Dano | sistema próprio por região do corpo |

> Nota do Claude: a 390 m/s a bala anda 6,5 m por quadro a 60 FPS — usar varredura de esfera (raio 5,85 cm) quadro a quadro, como o rastreio da bala do mosquete, em vez de corpo físico solto (atravessaria paredes e é caro em rede). O servidor decide os acertos.

## 6. Outros calibres (libra francesa ≈ 489,5 g)
| Canhão | Massa da bala |
|---|---|
| 4 libras | 1,96 kg |
| 8 libras | 3,92 kg |
| 12 libras | 5,88 kg |

## 7. Observações
- Os **390 m/s são valor de referência do modelo**, não uma velocidade documentada para todo tiro; a real depende da carga, do cano e das condições.
- Manter **três sistemas separados**:
  1. **Balística** — trajetória, velocidade, gravidade, ricochete.
  2. **Dano por colisão** — impacto e região do corpo.
  3. **Gore** — amputação, ferimentos e animações de reação.
  Assim a física fica independente do visual dos ferimentos (mais leve em multiplayer com centenas de soldados).
