"""Lanzador del simulador: arranca un proceso por ADU de un cajón (decisión 004).

Uso:
    python scripts/sim_cajon.py [--cajon 1] [--adus 3] [--puerto-base 7011] [--estado-dir <carpeta>]

Requiere el simulador compilado (pio run -e sim, o scripts/sim.bat que compila antes).

La ADU n escucha en puerto_base + n - 1; la ADU 1 tiene el rol de cajón.
Ctrl+C detiene todos los módulos.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import time
from pathlib import Path

FIRMWARE = Path(__file__).resolve().parent.parent / "firmware" / "esp32-dispensador"
EJECUTABLE = FIRMWARE / ".pio" / "build" / "sim" / ("argos_sim.exe" if sys.platform == "win32" else "argos_sim")


def main() -> int:
    parser = argparse.ArgumentParser(description="Simula los módulos (uno por ADU) de un cajón.")
    parser.add_argument("--cajon", type=int, default=1)
    parser.add_argument("--adus", type=int, default=3, choices=range(1, 7))
    parser.add_argument("--puerto-base", type=int, default=7011)
    parser.add_argument("--estado-dir", type=Path, default=FIRMWARE / ".pio" / "sim_estado")
    args = parser.parse_args()

    if not EJECUTABLE.exists():
        print(f"No existe {EJECUTABLE}. Compilar antes con: pio run -e sim", file=sys.stderr)
        return 1

    args.estado_dir.mkdir(parents=True, exist_ok=True)
    procesos: list[subprocess.Popen] = []
    for adu in range(1, args.adus + 1):
        comando = [
            str(EJECUTABLE),
            "--tcp", str(args.puerto_base + adu - 1),
            "--cajon", str(args.cajon),
            "--adu", str(adu),
            "--estado", str(args.estado_dir / f"cajon{args.cajon}_adu{adu}.json"),
        ]
        if adu == 1:
            comando.append("--rol-cajon")
        procesos.append(subprocess.Popen(comando))
        time.sleep(0.1)  # que los avisos de "listo" no se mezclen en la consola

    try:
        for proceso in procesos:
            proceso.wait()
    except KeyboardInterrupt:
        pass
    finally:
        for proceso in procesos:
            if proceso.poll() is None:
                proceso.terminate()
        for proceso in procesos:
            proceso.wait()
    return 0


if __name__ == "__main__":
    sys.exit(main())
