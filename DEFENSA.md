# Defensa del portafolio — IO1 Grupo FED

## 1. Qué se entrega

Diez horarios completos en `proposed_submissions/transport_search/instancia_01.txt` … `instancia_10.txt`,
aceptados por IO1Lab como factibles y elegibles para ranking. No son cotas inferiores ni óptimos certificados:
son los mejores heurísticos validados que encontramos.

| Inst. | Media aceptada IO1Lab | Referencia pública | Gap |
|---|---:|---:|---:|
| 01 | 327.954546 | 326.6046 | 0.413% |
| 02 | 407.247295 | 403.3484 | 0.967% |
| 03 | 476.914535 | 473.0357 | 0.820% |
| 04 | 528.676852 | 521.4219 | 1.391% |
| 05 | 594.535453 | 590.3339 | 0.712% |
| 06 | 752.169789 | 741.3287 | 1.462% |
| 07 | 888.025966 | 877.8130 | 1.163% |
| 08 | 1071.447522 | 1065.6438 | 0.545% |
| 09 | 996.341333 | 952.3094 | 4.624% |
| 10 | 976.200167 | 969.7967 | 0.660% |

Seis de diez están a ≤1% de la referencia pública (01, 02, 03, 05, 08, 10).
Evidencia máquina-legible: `results/transport_search.csv` (medias, hashes),
`results/public_targets.csv` (referencias y objetivo 1.01×),
`results/platform_transport_validation.csv` (IDs de envío, fechas, medias de plataforma).

## 2. Enfoques probados y decisión

| Enfoque | Qué era | Resultado | Decisión y por qué |
|---|---|---|---|
| Baselines / VND (`b1`–`b3`, `s0`–`s2`, relocate/swap) | Construcciones greedy + búsqueda sobre secuencias de máquina | Lejos del mejor (ej. VND 1620–1656 en 09/10 frente a 1273/1300 aceptados de entonces) | Descartado como final. Sirvió de punto de partida, no mueve rutas AGV. Código eliminado. |
| `integrated` (ILS + despacho adaptativo) | Perturba secuencias, re-simula despacho | Aceptado en su momento, superado después por `transport-search` en las 10 instancias (2.8–24.9%) | Descartado como final. Conservado solo como idea de semilla; el despacho greedy no retiene rutas. Código eliminado. |
| `alns-joint` (rutas mixtas con otro decoder) | Rutas I/O/retorno mezcladas con ALNS | Peor que `integrated` en 02–10, más bloqueo en β | Descartado. El fallo era de ese decoder, no prueba de que toda mezcla sea mala. Código eliminado. |
| `phase-bucket` / `phase-joint` / `phase-learned` | Despacho por fases, enumeración conjunta, pesos CEM | Mejoras pequeñas o nulas; 8–12× tiempo en `phase-joint`; CEM sin ganancia | Descartados. Atacan la puntuación local del despacho, no la composición global de rutas. Código eliminado. |
| Diagnósticos Q0 / K1 / rollout | Oráculo de 1 acción, keys de transporte, rollout del primer despacho | Sin señal consistente | Descartados como optimizadores. Eran experimentos de diagnóstico bajo representación greedy; no refutan la optimización directa de rutas. Código eliminado. |
| `transport-search` (retenido) | Guarda secuencias de máquina **y** secuencias completas de pickups/deliveries por AGV; calcula tiempos por grafo de precedencias; mejora ambas con SA + matching + reparación + DP de ventana | Mejora las 10 medias aceptadas previas; 10/10 aceptados IO1Lab | **Retenido.** Es el único que cambia directamente la estructura que causaba el costo (viajes, bloqueos, esperas en β). |

## 3. Por qué la representación directa ganó

El costo estaba en la estructura de rutas, no en un parámetro del despacho:

- Viaje total bajó (09: 9560→7890 s; 10: 12369→9748 s).
- Bloqueo bajó (09: 1009→21 s; 10: 244→41 s).
- Comparación controlada mismo inicio/semilla/presupuesto (1M evaluaciones):
  máquinas fijas 9.3%/9.2% en 09/10; rutas+máquinas conjuntas 15.8%/15.6%.
  El transporte directo ayuda solo; lo conjunto ayuda más en esas corridas.

## 4. Límites honestos (qué NO afirmamos)

- Sin certificado de optimalidad. La relajación solo-procesamiento (≈766 en 09)
  es demasiado débil para cerrar el gap.
- 04/06/07/09 siguen fuera del 1% (gaps 1.39/1.46/1.16/4.62%).
- Es un portafolio multi-arranque con presupuestos distintos por instancia,
  no una comparación de una sola semilla/presupuesto.
- Mesetas de búsqueda local no prueban que “solo queden mejoras marginales”;
  de hecho, nuevas construcciones (slots, SPT, milk runs) dieron saltos grandes.

## 5. Cómo defender la validez técnica

1. Formato y física: `tools/validate_txt.py` + `tools/validate_transport.py`
   (este último repite cronológicamente proceso, bloqueo y contenido de buffers α/β).
2. Tiempos exactos dado un plan fijo: `TransportEvaluator` (grafo acíclico,
   `RELEASE_GUARD=1e-8`, 12 decimales en TXT). Óptimo para ese plan, no global.
3. Búsqueda reproducible en objetivos: `python3 tools/report_transport.py`
   verifica medias, hashes, buffers y aceptación de plataforma.
4. Tests C++: `./io1 --self-test` y `tools/test_transport.cpp`
   (tiempos, deadlocks α/β, capacidad, bloqueo, determinismo).

## 6. Reproducir

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic main.cpp -o io1
./io1 --self-test
python3 tools/report_transport.py
python3 tools/validate_transport.py instances/instancia_10.io1 proposed_submissions/transport_search/instancia_10.txt
```

Ejemplo de continuación desde un titular publicado:

```bash
./io1 --input instances/instancia_03.io1 --strategy transport-search \
  --from-txt proposed_submissions/transport_search/instancia_03.txt \
  --seed 202 --max-evals 1500000 --transport-temperature 0.3 \
  --transport-assignment --transport-window 12 \
  --txt /tmp/transporte_03.txt
```
