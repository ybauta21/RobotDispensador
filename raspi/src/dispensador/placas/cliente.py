"""Cliente del protocolo para un módulo (Prot. §8.2).

- Una sola tarea lectora: clasifica cada línea en evento, respuesta (cruzada por `op`) o basura.
- `enviar()` genera el `op`, espera la respuesta inmediata 500 ms y reintenta 3 veces con el
  mismo `op`. El módulo es idempotente: un reintento nunca repite una acción física.
- Un solo escritor (lock).
"""

from __future__ import annotations

import asyncio
import logging
import time
import uuid
from collections.abc import Callable
from dataclasses import dataclass, field
from typing import Any

from dispensador.modelos import Evento, Respuesta
from dispensador.placas import ndjson
from dispensador.placas.transporte import Transporte, TransporteCerrado

log = logging.getLogger(__name__)

T_RESP_S = 0.5  # respuesta inmediata (Prot. §8.6)
REINTENTOS = 3


class SinRespuesta(TimeoutError):
    """Se agotaron los reintentos sin respuesta inmediata."""


@dataclass
class Envio:
    """Resultado de una orden: la respuesta y cómo se obtuvo."""

    respuesta: Respuesta
    reintentos: int
    demora_s: float


@dataclass
class Estadisticas:
    lineas_basura: int = 0
    respuestas_huerfanas: int = 0
    reintentos: int = 0
    sin_respuesta: int = 0
    tiempos: list[float] = field(default_factory=list)


# Firma de los observadores de tráfico: (sentido "→" o "←", línea cruda sin '\n').
Observador = Callable[[str, bytes], None]


class Cliente:
    def __init__(
        self,
        transporte: Transporte,
        cajon: int = 0,
        con_crc: bool = True,
        crc_obligatorio: bool = False,
        t_resp_s: float = T_RESP_S,
        reintentos: int = REINTENTOS,
    ) -> None:
        self.transporte = transporte
        # Cajón al que se dirigen las órdenes. 0 = identificación (solo `ping`), hasta conocerlo.
        self.cajon = cajon
        self.con_crc = con_crc
        self.crc_obligatorio = crc_obligatorio
        self.t_resp_s = t_resp_s
        self.reintentos = reintentos
        self.estadisticas = Estadisticas()
        self.al_evento: Callable[[Evento], None] | None = None
        self.al_trafico: Observador | None = None
        self.al_cerrarse: Callable[[], None] | None = None

        self._pendientes: dict[str, asyncio.Future[Respuesta]] = {}
        self._lock_escritura = asyncio.Lock()
        self._lector: asyncio.Task[None] | None = None
        self._buffer = b""
        self.abierto = False

    # ---- ciclo de vida ----

    async def abrir(self) -> None:
        await self.transporte.abrir()
        self._buffer = b""
        self.abierto = True
        self._lector = asyncio.create_task(self._leer_siempre(), name=f"lector {self.transporte.nombre}")

    async def cerrar(self) -> None:
        self.abierto = False
        if self._lector is not None:
            self._lector.cancel()
            try:
                await self._lector
            except (asyncio.CancelledError, Exception):
                pass
            self._lector = None
        await self.transporte.cerrar()
        self._fallar_pendientes(TransporteCerrado(self.transporte.nombre))

    # ---- envío ----

    async def enviar(self, cmd: str, **params: Any) -> Envio:
        """Envía una orden y devuelve su respuesta inmediata, con reintentos por el mismo `op`."""
        op = params.pop("op", None) or uuid.uuid4().hex[:12]
        cajon = params.pop("cajon", self.cajon)
        mensaje = {"op": op, "cmd": cmd, "cajon": cajon, **params}
        linea = ndjson.codificar(mensaje, con_crc=self.con_crc)

        futuro: asyncio.Future[Respuesta] = asyncio.get_running_loop().create_future()
        self._pendientes[op] = futuro
        inicio = time.perf_counter()
        try:
            for intento in range(self.reintentos + 1):
                if intento:
                    self.estadisticas.reintentos += 1
                await self.escribir(linea)
                try:
                    respuesta = await asyncio.wait_for(asyncio.shield(futuro), self.t_resp_s)
                except asyncio.TimeoutError:
                    continue
                demora = time.perf_counter() - inicio
                self.estadisticas.tiempos.append(demora)
                return Envio(respuesta, intento, demora)
            self.estadisticas.sin_respuesta += 1
            raise SinRespuesta(f"{cmd} (op {op}): sin respuesta tras {self.reintentos} reintentos")
        finally:
            self._pendientes.pop(op, None)
            if not futuro.done():
                futuro.cancel()

    async def enviar_crudo(self, texto: str) -> None:
        """Envía una línea tal cual, sin CRC ni `op` automático (pruebas de errores)."""
        await self.escribir(texto.encode("utf-8") + b"\n")

    async def escribir(self, linea: bytes) -> None:
        async with self._lock_escritura:
            self._observar("→", linea.rstrip(b"\n"))
            await self.transporte.escribir(linea)

    # ---- lectura ----

    async def _leer_siempre(self) -> None:
        try:
            while True:
                datos = await self.transporte.leer()
                self._recibir(datos)
        except TransporteCerrado:
            log.info("transporte cerrado: %s", self.transporte.nombre)
        finally:
            self.abierto = False
            self._fallar_pendientes(TransporteCerrado(self.transporte.nombre))
            if self.al_cerrarse is not None:
                self.al_cerrarse()

    def _recibir(self, datos: bytes) -> None:
        self._buffer += datos
        while b"\n" in self._buffer:
            linea, self._buffer = self._buffer.split(b"\n", 1)
            self._procesar_linea(linea.rstrip(b"\r"))
        if len(self._buffer) > ndjson.LINEA_MAX:
            self._buffer = b""  # Sin '\n' a la vista: se resincroniza en el próximo.
            self.estadisticas.lineas_basura += 1

    def _procesar_linea(self, linea: bytes) -> None:
        if not linea:
            return
        self._observar("←", linea)
        try:
            mensaje = ndjson.decodificar(linea, crc_obligatorio=self.crc_obligatorio)
        except ndjson.LineaInvalida as error:
            # El ROM del ESP32 imprime texto al arrancar: se descarta (Prot. §1).
            self.estadisticas.lineas_basura += 1
            log.debug("línea descartada (%s): %r", error, linea[:80])
            return

        # Evento, o resultado final de una orden larga (lleva `seq`, Prot. §1).
        if "evento" in mensaje or "seq" in mensaje:
            if self.al_evento is not None:
                self.al_evento(Evento.model_validate(mensaje))
            return
        if "op" in mensaje and "estado" in mensaje:
            futuro = self._pendientes.get(str(mensaje["op"]))
            if futuro is not None and not futuro.done():
                futuro.set_result(Respuesta.model_validate(mensaje))
            else:
                # Respuesta a un reintento ya resuelto, o a una línea cruda.
                self.estadisticas.respuestas_huerfanas += 1
                if self.al_evento is None:
                    log.debug("respuesta sin orden pendiente: %s", mensaje)
            return
        self.estadisticas.lineas_basura += 1

    def _observar(self, sentido: str, linea: bytes) -> None:
        if self.al_trafico is not None:
            self.al_trafico(sentido, linea)

    def _fallar_pendientes(self, error: Exception) -> None:
        for futuro in self._pendientes.values():
            if not futuro.done():
                futuro.set_exception(error)
