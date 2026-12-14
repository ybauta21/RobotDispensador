#!/usr/bin/env bash
# Compila y lanza el simulador del módulo (plan 01). Para Linux o WSL, con pio y g++ en el PATH.
#   scripts/sim.sh                 un módulo en el puerto 7001 (cajón 1, ADU 1, rol de cajón)
#   scripts/sim.sh cajon [args]    un cajón completo: un módulo por ADU (scripts/sim_cajon.py, puertos 7011+)
set -euo pipefail
FW="$(cd "$(dirname "$0")/../firmware/esp32-dispensador" && pwd)"

pio run -d "$FW" -e sim

if [[ "${1:-}" == "cajon" ]]; then
  shift
  exec python3 "$(dirname "$0")/sim_cajon.py" "$@"
fi
exec "$FW/.pio/build/sim/argos_sim" --tcp 7001 --cajon 1 --adu 1 --rol-cajon --estado "$FW/.pio/sim_estado.json"
