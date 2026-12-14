"""Tipos pydantic de órdenes, respuestas y eventos del protocolo.

Los campos extra se permiten: el JSON Schema completo llega con el anexo del hito 1 (plan 05),
y un campo nuevo del firmware no debe romper a la Raspi (decisión 003, punto 3).
"""

from __future__ import annotations

from typing import Any

from pydantic import BaseModel, ConfigDict


class _Mensaje(BaseModel):
    model_config = ConfigDict(extra="allow")

    def como_dict(self) -> dict[str, Any]:
        return self.model_dump(exclude_none=True)


class Orden(_Mensaje):
    op: str
    cmd: str
    cajon: int


class Respuesta(_Mensaje):
    op: str
    estado: str  # aceptada, ok, parcial o error
    cajon: int | None = None
    adu: int | None = None
    motivo: str | None = None


class Evento(_Mensaje):
    """Evento del módulo, o resultado final de una orden larga (lleva `seq` y `op`)."""

    cajon: int | None = None
    adu: int | None = None
    seq: int | None = None
    t_ms: int | None = None
    evento: str | None = None
    op: str | None = None
