"""Consola de pruebas interactiva (entregable del hito 1, fw §11.1).

Uso: python -m dispensador.consola --serie COM5 [--serie COM6 ...] [--tcp localhost:7001 ...] [--log x.jsonl]
     [--registro registro.sqlite] [--carro banco]

Este módulo tiene solo el análisis de líneas (sin E/S), para probarlo sin terminal.
La ejecución está en `app.py`.
"""

from __future__ import annotations

import json
import shlex
from dataclasses import dataclass, field
from typing import Any

from dispensador import __version__

AYUDA = """Comandos:
  ping [adu=N]                 ping al módulo activo (o al de esa ADU)
  <cmd> k=v ...                cualquier orden; los valores se leen como JSON (números, listas, true...)
  crudo <línea>                envía la línea tal cual, sin CRC ni op automático
  crc on|off                   agregar o no el sufijo *XXXX a las órdenes
  repetir <comando> <n>        envía n veces e informa respuestas, reintentos, pérdidas y tiempo medio
  ping auto on|off [ms]        ping periódico a todos los módulos (2000 ms por defecto)
  ack on|off                   confirmar o no los eventos registrados (off: se acumulan en el módulo)
  pendientes                   pide al módulo activo que reenvíe los eventos sin confirmar
  registro ultimos [n]         últimos n asientos del registro local (20 por defecto)
  registro verificar           recalcula la cadena de hash del registro
  sim <orden> k=v              canal de control del simulador: falla.desconexion seg=10,
                               prueba n=5, prueba.auto ms=500|off, ayuda
  modulos                      módulos conectados
  usar <cajon>.<adu>           elige el módulo activo, por ejemplo: usar 1.2
  version | ayuda | salir"""

COMANDOS_LOCALES = {"ayuda", "help", "?", "version", "salir", "exit", "quit", "crudo", "crc",
                    "repetir", "modulos", "usar", "ack", "pendientes", "registro", "sim"}


@dataclass
class Comando:
    nombre: str
    argumentos: list[str] = field(default_factory=list)  # palabras sueltas
    parametros: dict[str, Any] = field(default_factory=dict)  # k=v
    resto: str = ""  # texto después del nombre, sin tocar (para `crudo` y `repetir`)

    @property
    def es_local(self) -> bool:
        if self.nombre == "ping" and self.argumentos[:1] == ["auto"]:
            return True
        return self.nombre in COMANDOS_LOCALES


def valor(texto: str) -> Any:
    """`3` → 3, `[1,2]` → lista, `true` → True; si no es JSON, queda como texto."""
    try:
        return json.loads(texto)
    except json.JSONDecodeError:
        return texto


def parsear(linea: str) -> Comando | None:
    """Separa nombre, palabras y parámetros k=v. Devuelve None para una línea vacía."""
    linea = linea.strip()
    if not linea:
        return None
    nombre, _, resto = linea.partition(" ")
    resto = resto.strip()
    if nombre in ("crudo", "repetir", "sim"):
        return Comando(nombre, resto=resto)
    try:
        palabras = shlex.split(resto, posix=True)
    except ValueError:
        palabras = resto.split()
    comando = Comando(nombre, resto=resto)
    for palabra in palabras:
        clave, igual, texto = palabra.partition("=")
        if igual and clave:
            comando.parametros[clave] = valor(texto)
        else:
            comando.argumentos.append(palabra)
    return comando


def separar_repeticion(resto: str) -> tuple[str, int]:
    """`ping adu=2 1000` → ("ping adu=2", 1000)."""
    comando, _, n = resto.rpartition(" ")
    if not comando or not n.isdigit() or int(n) < 1:
        raise ValueError("uso: repetir <comando> <n>")
    return comando.strip(), int(n)


def bienvenida() -> str:
    return f"Consola Argos {__version__}. Escribí 'ayuda' para ver los comandos."
