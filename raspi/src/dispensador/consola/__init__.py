"""Consola de pruebas interactiva (entregable del hito 1, fw §11.1).

En el plan 01 solo arranca, muestra la versión y sale con `salir`. La conexión con los módulos
(`--serie` / `--tcp`) llega en el plan 02.
"""

from __future__ import annotations

from dataclasses import dataclass

from dispensador import __version__

AYUDA = """Comandos:
  ayuda     muestra esta ayuda
  version   versión de la consola
  salir     termina la consola"""


@dataclass
class Resultado:
    """Lo que la consola muestra tras un comando, y si sigue corriendo."""

    texto: str
    seguir: bool = True


def bienvenida() -> str:
    return f"Consola Argos {__version__}. Escribí 'ayuda' para ver los comandos."


def procesar(linea: str) -> Resultado:
    """Interpreta una línea de la consola. No hace E/S: se prueba sin terminal."""
    comando = linea.strip()
    if not comando:
        return Resultado("")
    if comando in ("salir", "exit", "quit"):
        return Resultado("Hasta luego.", seguir=False)
    if comando in ("ayuda", "help", "?"):
        return Resultado(AYUDA)
    if comando == "version":
        return Resultado(__version__)
    return Resultado(f"Comando desconocido: {comando.split()[0]}. Escribí 'ayuda'.")
