# Búsqueda directa de transporte (retenida)

## Representación

Un plan guarda, por máquina, su secuencia compatible de lotes, y por AGV, su
secuencia ordenada de acciones pickup/deliver. Cada solicitud de transporte
(input `o→α`, output `β→f`) viaja completa en un solo vehículo; se verifica
capacidad `C` en todo el recorrido.

## Tiempos exactos para un plan fijo

Vértices por lote: `I` (pickup input), `A` (entrega α), `S` (inicio proceso),
`B` (pickup output), `F` (entrega final). Arcos consecutivos de AGV:

`t[v] ≥ t[u] + tau(ubicación(u), ubicación(v)) + 1e-8`

y por máquina (cuando existe el predecesor):

- `S[i] ≥ A[i]`, `B[i] ≥ S[i]+p[i]`
- `S[i] ≥ S[i-1]+p[i-1]`, `A[i] ≥ S[i-1]`
- `B[i] ≥ B[i-1]`, `S[i] ≥ B[i-2]` (permite un lote en β y otro retenido en máquina)

Se evalúa por orden topológico (detecta deadlocks) con pasadas de camino más
largo. Es lo óptimo **para ese plan fijo**; no es un óptimo global.

## Construcción inicial

- **Slots:** matching húngaro rectangular lote→(máquina, rango). Costo
  `rango×(p + w×viaje/C) + viaje`. Ordenar por rango reconstruye la relajación.
- **SPT:** reordena cada máquina por duración creciente (rompe empates por lote).
- **Milk runs:** alimenta máquinas y recoge outputs anteriores en la misma
  visita (modos 1–6; el 6 adaptativo compara visitas acotadas entre vehículos).

## Mejora

Recocido simulado con reintentos al mejor titular. Vecindades: reubicar/intercambiar
acciones, mover solicitudes completas entre AGVs, intercambiar lotes compatibles,
reasignar máquinas, excursiones entre límites vacíos. Intensificadores usados en
el portafolio: matching de asignación guiado por criticidad, escaneo amplio de
una solicitud, ruin/repair con reasignación puntual, DP de ventana (≤16 acciones)
con verificación en el grafo completo.

## Validación

`validate_txt.py` (formato/factibilidad) + `validate_transport.py` (replay de
proceso, bloqueo y buffers α/β). `report_transport.py` cruza medias, hashes y
la aceptación registrada en `results/platform_transport_validation.csv`.
