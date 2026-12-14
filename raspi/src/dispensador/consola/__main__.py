"""Punto de entrada: python -m dispensador.consola"""

from __future__ import annotations

import sys

from dispensador.consola import bienvenida, procesar


def _leer_lineas():
    """Con terminal usa prompt_toolkit (historial y edición); sin terminal, lee stdin línea a línea."""
    if sys.stdin.isatty() and sys.stdout.isatty():
        from prompt_toolkit import PromptSession

        sesion = PromptSession()
        while True:
            try:
                yield sesion.prompt("> ")
            except KeyboardInterrupt:
                continue
            except EOFError:
                return
    else:
        for linea in sys.stdin:
            yield linea


def main() -> int:
    print(bienvenida())
    for linea in _leer_lineas():
        resultado = procesar(linea)
        if resultado.texto:
            print(resultado.texto)
        if not resultado.seguir:
            break
    return 0


if __name__ == "__main__":
    sys.exit(main())
