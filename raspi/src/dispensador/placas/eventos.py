"""Procesador de eventos de un módulo (Prot. §8.3; plan 03).

- Un evento cuenta como procesado cuando quedó en el registro inmutable; recién ahí entra en el `ack`.
- Hueco (llega seq > último + 1): se guarda aparte, se pide `eventos.pendientes` y se registra en
  orden cuando se completa. Si no se completa (el módulo los perdió por desborde), tras
  `ESPERA_HUECO_S` sin avance se acepta el hueco y se avisa.
- Duplicado por (arranque_id, seq): se descarta. Es normal tras `eventos.pendientes`.
- `arranque_id` nuevo: la secuencia vuelve a 1. Los eventos no traen `arranque_id`: se toma de
  `modulo.arranque`, de `ping` y de la respuesta a `eventos.pendientes`.
- `ack` cada 1 s o cada 10 eventos registrados, lo que ocurra primero.

Los eventos llegan por `recibir()` (síncrono, desde el lector del cliente) y se procesan en una
tarea propia: así pedir `pendientes` nunca espera al mismo lector que tiene que traer la respuesta.
"""

from __future__ import annotations

import asyncio
import json
import logging
import time
from collections.abc import Awaitable, Callable
from typing import Any

from dispensador.modelos import Evento, Respuesta
from dispensador.placas.cliente import Envio, SinRespuesta
from dispensador.placas.transporte import TransporteCerrado
from dispensador.registro import Registro

log = logging.getLogger(__name__)

ACK_PERIODO_S = 1.0
ACK_CADA_EVENTOS = 10
PENDIENTES_MIN_S = 1.0  # entre dos pedidos de `pendientes` por hueco o por ping
ESPERA_HUECO_S = 3.0    # sin avance durante este tiempo, el hueco se da por perdido

Enviar = Callable[..., Awaitable[Envio]]


class ProcesadorEventos:
    def __init__(self, registro: Registro, cajon: int, adu: int, enviar: Enviar,
                 avisar: Callable[[str], None] | None = None) -> None:
        self.registro = registro
        self.cajon = cajon
        self.adu = adu
        self._enviar = enviar
        self._avisar = avisar or (lambda texto: log.warning("%s", texto))
        self.ack_activo = True

        self.arranque_id: int | None = None
        self.ultimo_seq = 0         # último registrado, sin huecos antes
        self.ultimo_confirmado = 0  # último `hasta_seq` mandado
        self.fuera_de_orden: dict[int, Evento] = {}
        self.registrados = 0
        self.duplicados = 0

        self._entrada: asyncio.Queue[Evento] = asyncio.Queue()
        self._ultimo_pedido = 0.0  # time.monotonic() del último `pendientes`
        self._ultimo_avance = 0.0
        self._ack_en_curso = False  # un solo `ack` en vuelo (confirmar() también se llama desde afuera)
        self._ack_ya = asyncio.Event()  # 10 eventos sin confirmar: la tarea periódica no espera el segundo
        self._tareas: list[asyncio.Task[None]] = []

    # ---- ciclo de vida ----

    def iniciar(self) -> None:
        if not self._tareas:
            self._tareas = [asyncio.create_task(self._procesar_siempre()),
                            asyncio.create_task(self._periodico())]

    async def detener(self) -> None:
        for tarea in self._tareas:
            tarea.cancel()
        for tarea in self._tareas:
            try:
                await tarea
            except asyncio.CancelledError:
                pass
        self._tareas = []

    def recibir(self, evento: Evento) -> None:
        """Lo llama el lector del cliente: encola y vuelve enseguida."""
        self._entrada.put_nowait(evento)

    async def esperar_vacio(self) -> None:
        """Espera a que todo lo recibido esté procesado (pruebas)."""
        await self._entrada.join()

    # ---- arranque y respuestas ----

    async def fijar_arranque(self, arranque_id: int) -> None:
        if arranque_id == self.arranque_id:
            return
        if self.arranque_id is not None:
            self._avisar(f"[{self.cajon}.{self.adu}] arranque_id nuevo {self.arranque_id} → {arranque_id}: "
                         "los eventos sin confirmar del arranque anterior se perdieron (fw §4)")
            self.fuera_de_orden.clear()
        self.arranque_id = arranque_id
        # Tras reiniciar la Raspi, lo ya registrado de este arranque no se vuelve a registrar.
        self.ultimo_seq = await asyncio.to_thread(self.registro.ultimo_seq, self.cajon, self.adu, arranque_id)
        self.ultimo_confirmado = 0
        self._ultimo_avance = time.monotonic()
        await self._drenar()

    async def ver_respuesta(self, cmd: str, respuesta: Respuesta) -> None:
        """Mira las respuestas de `ping` y `eventos.pendientes` que pasan por la consola."""
        if respuesta.estado != "ok":
            return
        arranque_id = getattr(respuesta, "arranque_id", None)
        if isinstance(arranque_id, int):
            await self.fijar_arranque(arranque_id)
        if cmd == "ping":
            sin_ack = getattr(respuesta, "eventos_sin_ack", 0)
            # El módulo guarda más de lo que registramos sin confirmar: algo se perdió sin hueco visible.
            if isinstance(sin_ack, int) and sin_ack > self.ultimo_seq - self.ultimo_confirmado:
                await self.pedir_pendientes(forzar=False)

    async def pedir_pendientes(self, forzar: bool = True) -> int | None:
        """Pide `eventos.pendientes`. Devuelve la cantidad informada, o None si no se pidió o falló."""
        ahora = time.monotonic()
        if not forzar and ahora - self._ultimo_pedido < PENDIENTES_MIN_S:
            return None
        self._ultimo_pedido = ahora
        try:
            envio = await self._enviar("eventos.pendientes")
        except (SinRespuesta, TransporteCerrado) as error:
            log.info("[%s.%s] eventos.pendientes: %s", self.cajon, self.adu, error)
            return None
        await self.ver_respuesta("eventos.pendientes", envio.respuesta)
        cantidad = getattr(envio.respuesta, "cantidad", None)
        return cantidad if isinstance(cantidad, int) else None

    async def confirmar(self) -> None:
        if not self.ack_activo or self._ack_en_curso or self.ultimo_seq <= self.ultimo_confirmado:
            return
        hasta = self.ultimo_seq
        self._ack_en_curso = True
        try:
            await self._enviar("eventos.ack", hasta_seq=hasta)
        except (SinRespuesta, TransporteCerrado) as error:
            log.info("[%s.%s] eventos.ack: %s", self.cajon, self.adu, error)
            return
        finally:
            self._ack_en_curso = False
        self.ultimo_confirmado = max(self.ultimo_confirmado, hasta)

    # ---- procesamiento ----

    async def _procesar_siempre(self) -> None:
        while True:
            # Todo lo que ya llegó se procesa junto: una ráfaga de `pendientes` va en un solo commit.
            lote = [await self._entrada.get()]
            while not self._entrada.empty():
                lote.append(self._entrada.get_nowait())
            try:
                await self._procesar(lote)
            except Exception:
                log.exception("[%s.%s] error al procesar %d evento(s)", self.cajon, self.adu, len(lote))
            finally:
                for _ in lote:
                    self._entrada.task_done()

    async def _procesar(self, lote: list[Evento]) -> None:
        for evento in lote:
            if evento.seq is None:
                continue
            if evento.evento == "modulo.arranque":
                arranque_id = getattr(evento, "arranque_id", None)
                if isinstance(arranque_id, int) and arranque_id != self.arranque_id:
                    await self._drenar()  # lo del arranque anterior que ya estaba completo
                    await self.fijar_arranque(arranque_id)
            if self.arranque_id is not None and evento.seq <= self.ultimo_seq:
                self.duplicados += 1
                continue
            if evento.seq in self.fuera_de_orden:
                self.duplicados += 1
                continue
            if not self.fuera_de_orden:
                self._ultimo_avance = time.monotonic()  # la espera de un hueco cuenta desde que aparece
            self.fuera_de_orden[evento.seq] = evento
        if self.arranque_id is None:
            # Todavía no se sabe a qué arranque pertenece: queda guardado y `pendientes` lo aclara.
            await self.pedir_pendientes(forzar=False)
            return
        await self._drenar()
        if self.fuera_de_orden:
            await self.pedir_pendientes(forzar=False)  # hueco
        if self.ultimo_seq - self.ultimo_confirmado >= ACK_CADA_EVENTOS:
            # El ack lo manda solo la tarea periódica: un ack lento no frena el procesamiento.
            self._ack_ya.set()

    async def _drenar(self) -> None:
        """Registra en orden todo lo que ya no tiene hueco antes."""
        for seq in sorted(s for s in self.fuera_de_orden if s <= self.ultimo_seq):
            del self.fuera_de_orden[seq]  # quedaron viejos (por ejemplo, tras un reinicio de la Raspi)
            self.duplicados += 1
        lote: list[Evento] = []
        siguiente = self.ultimo_seq + 1
        while siguiente in self.fuera_de_orden:
            lote.append(self.fuera_de_orden.pop(siguiente))
            siguiente += 1
        if lote:
            await self._registrar(lote)

    async def _registrar(self, lote: list[Evento]) -> None:
        """Registra eventos consecutivos en una sola transacción (las ráfagas de `pendientes`)."""
        assert self.arranque_id is not None
        filas: list[tuple[int, str, str]] = []
        for evento in lote:
            assert evento.seq is not None
            datos: dict[str, Any] = evento.como_dict()
            filas.append((evento.seq, evento.evento or "",
                          json.dumps(datos, ensure_ascii=False, separators=(",", ":"))))
        await asyncio.to_thread(self.registro.agregar_lote, self.cajon, self.adu, self.arranque_id, filas)
        self.ultimo_seq = filas[-1][0]
        self.registrados += len(filas)
        self._ultimo_avance = time.monotonic()
        for evento in lote:
            if evento.evento == "eventos.perdidos":
                self._avisar(f"[{self.cajon}.{self.adu}] el módulo descartó {getattr(evento, 'cantidad', '?')} "
                             "evento(s) por desborde de la cola: hace falta conciliar (estado + peso)")

    async def _periodico(self) -> None:
        while True:
            try:
                await asyncio.wait_for(self._ack_ya.wait(), ACK_PERIODO_S)
            except asyncio.TimeoutError:
                pass
            self._ack_ya.clear()
            await self._aceptar_hueco_viejo()
            await self.confirmar()

    async def _aceptar_hueco_viejo(self) -> None:
        if not self.fuera_de_orden or time.monotonic() - self._ultimo_avance < ESPERA_HUECO_S:
            return
        primero = min(self.fuera_de_orden)
        self._avisar(f"[{self.cajon}.{self.adu}] hueco sin recuperar: seq {self.ultimo_seq + 1} a "
                     f"{primero - 1} (el módulo ya no los tiene)")
        self.ultimo_seq = primero - 1
        await self._drenar()
