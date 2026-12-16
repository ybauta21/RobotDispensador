"""Framing del protocolo (decisión 003, Prot. §8.1): un JSON por línea con sufijo de CRC `*XXXX`.

Mismos vectores de prueba que el firmware: `{"op":"a1","cmd":"ping","cajon":1}` → `39FB`.
"""

from __future__ import annotations

import json
import re
from typing import Any

LINEA_MAX = 2048  # bytes por línea, sufijo incluido (Prot. §1)

_SUFIJO = re.compile(rb"\*([0-9A-Fa-f]{4})$")


def crc16(datos: bytes) -> int:
    """CRC-16/CCITT-FALSE: polinomio 0x1021, inicial 0xFFFF, sin reflexión, XOR final 0."""
    crc = 0xFFFF
    for byte in datos:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def serializar(mensaje: dict[str, Any]) -> bytes:
    """JSON compacto, UTF-8, sin espacios (así el CRC coincide byte a byte con el que se envía)."""
    return json.dumps(mensaje, ensure_ascii=False, separators=(",", ":")).encode("utf-8")


def codificar(mensaje: dict[str, Any], con_crc: bool = True) -> bytes:
    """Arma la línea completa: JSON + `*XXXX` (si `con_crc`) + `\\n`."""
    cuerpo = serializar(mensaje)
    if con_crc:
        cuerpo += b"*%04X" % crc16(cuerpo)
    return cuerpo + b"\n"


class LineaInvalida(ValueError):
    """Línea que se descarta en silencio: CRC malo, sin sufijo obligatorio, JSON roto o muy larga."""


def decodificar(linea: bytes, crc_obligatorio: bool = False) -> dict[str, Any]:
    """Verifica el sufijo y devuelve el objeto JSON. `linea` puede traer `\\r\\n` o `\\n`."""
    # Al arrancar, el ESP32 manda un 0x00 suelto justo antes de su primera línea: se descarta
    # (validación del plan 03). El CRC se verifica igual sobre el resto.
    linea = linea.rstrip(b"\r\n").lstrip(b"\x00")
    if len(linea) > LINEA_MAX:
        raise LineaInvalida("línea más larga que el máximo")
    sufijo = _SUFIJO.search(linea)
    if sufijo:
        cuerpo = linea[: sufijo.start()]
        if crc16(cuerpo) != int(sufijo.group(1), 16):
            raise LineaInvalida("CRC distinto")
    elif crc_obligatorio:
        raise LineaInvalida("falta el CRC")
    else:
        cuerpo = linea
    try:
        mensaje = json.loads(cuerpo.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise LineaInvalida(f"JSON inválido: {error}") from error
    if not isinstance(mensaje, dict):
        raise LineaInvalida("el mensaje no es un objeto JSON")
    return mensaje
