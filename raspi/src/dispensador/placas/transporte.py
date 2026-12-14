"""Transportes hacia un módulo: USB serie (placa real) o TCP (simulador). Uno por módulo (decisión 004)."""

from __future__ import annotations

import asyncio
from abc import ABC, abstractmethod

BAUDIOS = 115200  # fw §4: 115200 8N1


class TransporteCerrado(ConnectionError):
    """El otro extremo se cerró (cable desenchufado, simulador detenido)."""


class Transporte(ABC):
    """Canal de bytes asíncrono con un módulo."""

    nombre: str

    @abstractmethod
    async def abrir(self) -> None: ...

    @abstractmethod
    async def cerrar(self) -> None: ...

    @abstractmethod
    async def leer(self) -> bytes:
        """Devuelve los bytes que llegaron (al menos uno). Lanza TransporteCerrado si se cerró."""

    @abstractmethod
    async def escribir(self, datos: bytes) -> None: ...


class TransporteTcp(Transporte):
    def __init__(self, host: str, puerto: int) -> None:
        self.host = host
        self.puerto = puerto
        self.nombre = f"tcp:{host}:{puerto}"
        self._lector: asyncio.StreamReader | None = None
        self._escritor: asyncio.StreamWriter | None = None

    @classmethod
    def desde_texto(cls, destino: str) -> TransporteTcp:
        """`host:puerto` → transporte."""
        host, _, puerto = destino.rpartition(":")
        # El simulador escucha solo en IPv4; en Windows "localhost" prueba antes ::1 y tarda 2 s.
        if host in ("", "localhost"):
            host = "127.0.0.1"
        return cls(host, int(puerto))

    async def abrir(self) -> None:
        self._lector, self._escritor = await asyncio.open_connection(self.host, self.puerto)

    async def cerrar(self) -> None:
        if self._escritor is not None:
            self._escritor.close()
            try:
                await self._escritor.wait_closed()
            except ConnectionError:
                pass
        self._lector = self._escritor = None

    async def leer(self) -> bytes:
        if self._lector is None:
            raise TransporteCerrado(self.nombre)
        try:
            datos = await self._lector.read(4096)
        except ConnectionError as error:
            raise TransporteCerrado(self.nombre) from error
        if not datos:
            raise TransporteCerrado(self.nombre)
        return datos

    async def escribir(self, datos: bytes) -> None:
        if self._escritor is None:
            raise TransporteCerrado(self.nombre)
        try:
            self._escritor.write(datos)
            await self._escritor.drain()
        except ConnectionError as error:
            raise TransporteCerrado(self.nombre) from error


class TransporteSerie(Transporte):
    """USB serie con pyserial. pyserial bloquea: las lecturas y escrituras van a un hilo."""

    def __init__(self, puerto: str) -> None:
        self.puerto = puerto
        self.nombre = f"serie:{puerto}"
        self._serie = None

    async def abrir(self) -> None:
        import serial  # pyserial

        def _abrir():
            s = serial.Serial()
            s.port = self.puerto
            s.baudrate = BAUDIOS
            s.timeout = 0.1
            s.dsrdtr = False
            s.rtscts = False
            # DTR y RTS en falso ANTES de abrir: en el DevKit reinician la placa o la ponen en modo
            # de grabación (fw §4).
            s.dtr = False
            s.rts = False
            s.open()
            return s

        self._serie = await asyncio.to_thread(_abrir)

    async def cerrar(self) -> None:
        if self._serie is not None:
            serie, self._serie = self._serie, None
            await asyncio.to_thread(serie.close)

    async def leer(self) -> bytes:
        import serial

        while True:
            if self._serie is None:
                raise TransporteCerrado(self.nombre)
            serie = self._serie
            try:
                datos = await asyncio.to_thread(lambda: serie.read(max(1, serie.in_waiting)))
            except (serial.SerialException, OSError, TypeError, AttributeError) as error:
                raise TransporteCerrado(self.nombre) from error
            if datos:
                return datos

    async def escribir(self, datos: bytes) -> None:
        import serial

        if self._serie is None:
            raise TransporteCerrado(self.nombre)
        serie = self._serie
        try:
            await asyncio.to_thread(serie.write, datos)
        except (serial.SerialException, OSError) as error:
            raise TransporteCerrado(self.nombre) from error


def crear(destino: str) -> Transporte:
    """`serie:COM5`, `serie:/dev/ttyUSB0`, `tcp:localhost:7001`."""
    tipo, _, resto = destino.partition(":")
    if tipo == "serie" and resto:
        return TransporteSerie(resto)
    if tipo == "tcp" and resto:
        return TransporteTcp.desde_texto(resto)
    raise ValueError(f"destino inválido: {destino!r} (usar serie:<puerto> o tcp:<host:puerto>)")
