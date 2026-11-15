# io-proyecto — Grupo FED (IO1Lab 2026-2)

Búsqueda directa de transporte para asignación de lotes, secuenciación por máquina
y rutas de AGVs. C++20, solo biblioteca estándar.

Los diez horarios en `proposed_submissions/transport_search/` están **aceptados
por IO1Lab** (factibles y elegibles para ranking). Seis están a ≤1% de la
referencia pública. Ver `DEFENSA.md` para la defensa por enfoque y los límites.

## Compilar y verificar

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic main.cpp -o io1
./io1 --self-test
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -I. tools/test_transport.cpp -o /tmp/test-transport
/tmp/test-transport
python3 tools/report_transport.py
```

`report_transport.py` valida formato, repite buffers α/β cronológicamente,
recalcula medias y hashes, y los cruza con `results/transport_search.csv`,
`results/public_targets.csv` y `results/platform_transport_validation.csv`.

## Optimizar / continuar

```bash
./io1 --input instances/instancia_10.io1 --strategy transport-search \
  --from-txt proposed_submissions/transport_search/instancia_10.txt \
  --seed 20261123 --max-evals 1000000 --transport-temperature 0.3 \
  --transport-assignment --transport-window 12 \
  --txt /tmp/transporte_10.txt
python3 tools/validate_transport.py instances/instancia_10.io1 /tmp/transporte_10.txt
```

Sin `--from-txt`, construye un inicio por asignación (slots) y lo mejora.
Opciones retenidas: `--transport-start/--transport-start-weight`,
`--transport-spt`, `--transport-rebuild 1..6`, `--transport-temperature`,
`--transport-cycle`, `--transport-assignment`, `--transport-lns`,
`--transport-destroy`, `--transport-repair`, `--transport-window`,
`--transport-request-scan`.

## Estructura

```text
main.cpp                 CLI mínimo + exportación TXT oficial
instance.hpp             lectura .io1
simulator.hpp            despacho greedy por fases (solo genera semillas)
search_types.hpp         Options / Outcome compartidos
transport.hpp            planes, evaluador por grafo, construcción y búsqueda
tools/validate_txt.py    validador oficial de formato y factibilidad
tools/validate_transport.py  replay independiente de proceso/bloqueo/buffers
tools/report_transport.py    verifica medias, hashes y aceptación IO1Lab
tools/test_transport.cpp     tests del modelo y la búsqueda
instances/               diez instancias oficiales
proposed_submissions/transport_search/  diez TXT aceptados por IO1Lab
results/                 medias, hashes, objetivos y validación de plataforma
DEFENSA.md               qué se probó, qué se descartó y por qué, límites
ALGORITMO_TRANSPORT_SEARCH.md  modelo, construcción y búsqueda (conciso)
```

## Resultados aceptados en plataforma

| Inst. | Media IO1Lab | Gap vs referencia pública | ≤1%? |
|---|---:|---:|:---:|
| 01 | 327.954546 | 0.413% | sí |
| 02 | 407.247295 | 0.967% | sí |
| 03 | 476.914535 | 0.820% | sí |
| 04 | 528.676852 | 1.391% | no |
| 05 | 594.535453 | 0.712% | sí |
| 06 | 752.169789 | 1.462% | no |
| 07 | 888.025966 | 1.163% | no |
| 08 | 1071.447522 | 0.545% | sí |
| 09 | 996.341333 | 4.624% | no |
| 10 | 976.200167 | 0.660% | sí |
