"""Punto de entrada: python -m dispensador.consola [--serie PUERTO ...] [--tcp HOST:PUERTO ...] [--log ARCHIVO]"""

from __future__ import annotations

import argparse
import asyncio
import sys
from pathlib import Path

from dispensador.consola.app import correr


def main() -> int:
    parser = argparse.ArgumentParser(prog="python -m dispensador.consola",
                                     description="Consola de pruebas de los módulos Argos.")
    parser.add_argument("--serie", action="append", default=[], metavar="PUERTO",
                        help="módulo por USB serie (COM5, /dev/ttyUSB0). Repetible: uno por ADU")
    parser.add_argument("--tcp", action="append", default=[], metavar="HOST:PUERTO",
                        help="módulo del simulador (localhost:7001). Repetible")
    parser.add_argument("--log", type=Path, help="guarda todo el tráfico en un archivo .jsonl")
    args = parser.parse_args()

    destinos = [f"serie:{p}" for p in args.serie] + [f"tcp:{d}" for d in args.tcp]
    try:
        return asyncio.run(correr(destinos, args.log))
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    sys.exit(main())
