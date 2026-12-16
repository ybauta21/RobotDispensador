"""Ejecución de la consola: módulos, ruteo, tráfico en pantalla, log y reconexión (plan 02);
eventos con registro local, `ack` y `pendientes`, y canal de control del simulador (plan 03)."""

from __future__ import annotations

import asyncio
import json
import statistics
import sys
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path
from typing import IO

from dispensador import __version__
from dispensador.consola import AYUDA, Comando, bienvenida, parsear, separar_repeticion
from dispensador.modelos import Evento
from dispensador.placas import transporte as transportes
from dispensador.placas.cliente import Cliente, SinRespuesta
from dispensador.placas.eventos import ProcesadorEventos
from dispensador.placas.transporte import TransporteCerrado
from dispensador.registro import Registro

REINTENTO_CONEXION_S = 2.0
PING_AUTO_MS = 2000
SIM_CONTROL_DESPLAZAMIENTO = 1000  # el simulador escucha su canal de control en puerto + 1000
SIM_CONTROL_TIMEOUT_S = 2.0

# Colores ANSI (Windows Terminal y las terminales de Linux los entienden).
GRIS, CIAN, ROJO, AMARILLO, NORMAL = "\x1b[90m", "\x1b[36m", "\x1b[31m", "\x1b[33m", "\x1b[0m"


@dataclass
class Modulo:
    destino: str  # serie:COM5 / tcp:localhost:7001
    cliente: Cliente
    cajon: int | None = None
    adu: int | None = None
    rol_cajon: bool = False
    estado: str = "desconectado"  # conectado, desconectado, sin_respuesta
    reconexion: asyncio.Task[None] | None = None  # una sola tarea de reconexión por módulo
    ultimo_error: str = ""  # para no repetir el mismo aviso en cada reintento
    procesador: ProcesadorEventos | None = None  # sobrevive a las reconexiones

    @property
    def nombre(self) -> str:
        return f"{self.cajon}.{self.adu}" if self.cajon is not None else self.destino


class Consola:
    def __init__(self, destinos: list[str], log: Path | None = None, colores: bool = True,
                 registro: Path | None = None, carro: str = "banco") -> None:
        self.destinos = destinos
        # Sin registro (pruebas de la consola) los eventos solo se muestran: no hay ack.
        self.registro: Registro | None = Registro(registro, carro) if registro else None
        self.ack_activo = True
        self.modulos: list[Modulo] = []
        self.activo: Modulo | None = None
        self.con_crc = True
        self.silencio = False  # durante `repetir` no se muestra el tráfico
        self.colores = colores
        self._log: IO[str] | None = open(log, "a", encoding="utf-8") if log else None
        self._ping_auto: asyncio.Task[None] | None = None
        self._tareas: set[asyncio.Task[None]] = set()
        self._cerrando = False

    # ---- salida en pantalla y log ----

    def mostrar(self, texto: str, color: str = "") -> None:
        if color and self.colores:
            texto = f"{color}{texto}{NORMAL}"
        print(texto, flush=True)

    def _trafico(self, modulo: Modulo, sentido: str, linea: bytes) -> None:
        texto = linea.decode("utf-8", errors="replace")
        ahora = datetime.now()
        if self._log is not None:
            registro = {"t": ahora.isoformat(timespec="milliseconds"), "modulo": modulo.nombre,
                        "dir": sentido, "linea": texto}
            self._log.write(json.dumps(registro, ensure_ascii=False) + "\n")
            self._log.flush()
        if self.silencio:
            return
        es_evento = sentido == "←" and ('"evento"' in texto or '"seq"' in texto)
        es_error = sentido == "←" and '"estado":"error"' in texto
        color = CIAN if es_evento else ROJO if es_error else GRIS if sentido == "→" else ""
        self.mostrar(f"{ahora:%H:%M:%S.%f}"[:-3] + f" [{modulo.nombre}] {sentido} {texto}", color)

    # ---- conexión ----

    async def conectar_todos(self) -> None:
        for destino in self.destinos:
            modulo = Modulo(destino, Cliente(transportes.crear(destino)))
            self.modulos.append(modulo)
            if not await self._conectar(modulo):
                self._programar_reconexion(modulo)
            if self.activo is None:
                self.activo = modulo
        if not self.modulos:
            self.mostrar("Sin módulos: usar --serie <puerto> o --tcp <host:puerto>.", AMARILLO)

    async def _conectar(self, modulo: Modulo) -> bool:
        """Abre el transporte e identifica el módulo con `ping` (cajon 0 si todavía no se conoce).

        No programa reintentos: eso lo decide quien llama. Si falla, deja el transporte cerrado.
        """
        cliente = modulo.cliente
        await cliente.cerrar()  # por si quedó algo abierto de la conexión anterior
        cliente.con_crc = self.con_crc
        cliente.al_trafico = lambda sentido, linea, m=modulo: self._trafico(m, sentido, linea)
        cliente.al_evento = lambda evento, m=modulo: self._evento(m, evento)
        cliente.al_cerrarse = lambda m=modulo: self._al_cerrarse(m)
        try:
            await cliente.abrir()
        except (OSError, TransporteCerrado) as error:
            self._avisar_error(modulo, f"[{modulo.destino}] no se pudo abrir: {error}")
            return False
        try:
            envio = await cliente.enviar("ping", cajon=modulo.cajon or 0)
        except (SinRespuesta, TransporteCerrado) as error:
            modulo.estado = "sin_respuesta"  # antes de cerrar: así _al_cerrarse no lo toma como caída
            await cliente.cerrar()
            self._avisar_error(modulo, f"[{modulo.destino}] abierto, pero no responde a ping: {error}")
            return False
        modulo.ultimo_error = ""
        r = envio.respuesta
        modulo.cajon, modulo.adu = r.cajon, r.adu
        modulo.rol_cajon = bool(getattr(r, "rol_cajon", False))
        cliente.cajon = modulo.cajon or 0
        modulo.estado = "conectado"
        rol = ", rol de cajón" if modulo.rol_cajon else ""
        self.mostrar(f"Conectado {modulo.destino} → módulo {modulo.nombre}{rol} "
                     f"(fw {getattr(r, 'fw', '?')}, arranque_id {getattr(r, 'arranque_id', '?')})")
        await self._recuperar_eventos(modulo, r.arranque_id if hasattr(r, "arranque_id") else None)
        return True

    async def _recuperar_eventos(self, modulo: Modulo, arranque_id: object) -> None:
        """Al conectar: procesador del módulo y `eventos.pendientes` (Prot. §8.3)."""
        if self.registro is None or modulo.cajon is None or modulo.adu is None:
            return
        p = modulo.procesador
        if p is None or (p.cajon, p.adu) != (modulo.cajon, modulo.adu):
            if p is not None:
                await p.detener()
            p = ProcesadorEventos(self.registro, modulo.cajon, modulo.adu, modulo.cliente.enviar,
                                  avisar=lambda texto: self.mostrar(texto, AMARILLO))
            p.ack_activo = self.ack_activo
            modulo.procesador = p
        p.iniciar()
        if isinstance(arranque_id, int):
            await p.fijar_arranque(arranque_id)
        cantidad = await p.pedir_pendientes()
        if cantidad:
            self.mostrar(f"[{modulo.nombre}] {cantidad} evento(s) pendiente(s) de confirmar en el módulo")

    def _avisar_error(self, modulo: Modulo, texto: str) -> None:
        if texto != modulo.ultimo_error:
            modulo.ultimo_error = texto
            self.mostrar(texto, ROJO)

    def _al_cerrarse(self, modulo: Modulo) -> None:
        # Solo una caída de una conexión establecida; los cierres propios de _conectar no cuentan.
        if self._cerrando or modulo.estado != "conectado":
            return
        modulo.estado = "desconectado"
        self.mostrar(f"[{modulo.nombre}] transporte cerrado; reintento cada {REINTENTO_CONEXION_S:.0f} s",
                     AMARILLO)
        self._programar_reconexion(modulo)

    def _programar_reconexion(self, modulo: Modulo) -> None:
        """Reintenta cada 2 s hasta conectar. Nunca hay dos tareas de reconexión para el mismo módulo."""
        if modulo.reconexion is not None and not modulo.reconexion.done():
            return

        async def reconectar() -> None:
            while not self._cerrando:
                await asyncio.sleep(REINTENTO_CONEXION_S)
                if await self._conectar(modulo):
                    return

        modulo.reconexion = asyncio.create_task(reconectar())
        self._tareas.add(modulo.reconexion)
        modulo.reconexion.add_done_callback(self._tareas.discard)

    def _evento(self, modulo: Modulo, evento: Evento) -> None:
        if modulo.procesador is not None:
            modulo.procesador.recibir(evento)
        if evento.evento == "modulo.arranque":
            self.mostrar(f"[{modulo.nombre}] arrancó: causa {getattr(evento, 'causa', '?')}, "
                         f"arranque_id {getattr(evento, 'arranque_id', '?')}", AMARILLO)

    # ---- ruteo ----

    def destino_de(self, comando: Comando) -> Modulo:
        """Con `adu=` va al módulo de esa ADU; `cajon.*` al del rol de cajón; si no, al activo."""
        if self.activo is None:
            raise LookupError("no hay módulos conectados")
        cajon = comando.parametros.get("cajon", self.activo.cajon)
        if comando.nombre.startswith("cajon."):
            for modulo in self.modulos:
                if modulo.cajon == cajon and modulo.rol_cajon:
                    return modulo
            raise LookupError(f"el cajón {cajon} no tiene un módulo con rol de cajón conectado")
        if "adu" in comando.parametros:
            adu = comando.parametros["adu"]
            for modulo in self.modulos:
                if modulo.cajon == cajon and modulo.adu == adu:
                    return modulo
            raise LookupError(f"no hay un módulo conectado para el cajón {cajon}, ADU {adu}")
        return self.activo

    # ---- ejecución ----

    async def ejecutar(self, linea: str) -> bool:
        """Ejecuta una línea. Devuelve False cuando hay que salir."""
        comando = parsear(linea)
        if comando is None:
            return True
        try:
            if comando.es_local:
                return await self._local(comando)
            await self._orden(comando)
        except (LookupError, ValueError) as error:
            self.mostrar(str(error), ROJO)
        except SinRespuesta as error:
            self.mostrar(f"Sin respuesta: {error}", ROJO)
        except TransporteCerrado as error:
            self.mostrar(f"Transporte cerrado: {error}", ROJO)
        return True

    async def _orden(self, comando: Comando) -> None:
        modulo = self.destino_de(comando)
        params = dict(comando.parametros)
        if comando.argumentos:
            raise ValueError(f"palabras sueltas sin '=': {' '.join(comando.argumentos)}")
        modulo.cliente.con_crc = self.con_crc
        envio = await modulo.cliente.enviar(comando.nombre, **params)
        if envio.reintentos:
            self.mostrar(f"({envio.reintentos} reintento(s))", AMARILLO)
        if modulo.procesador is not None:
            await modulo.procesador.ver_respuesta(comando.nombre, envio.respuesta)

    async def _local(self, c: Comando) -> bool:
        if c.nombre in ("salir", "exit", "quit"):
            return False
        if c.nombre in ("ayuda", "help", "?"):
            self.mostrar(AYUDA)
        elif c.nombre == "version":
            self.mostrar(__version__)
        elif c.nombre == "modulos":
            self._listar()
        elif c.nombre == "usar":
            self._usar(c.argumentos[0] if c.argumentos else "")
        elif c.nombre == "crc":
            if c.argumentos[:1] not in (["on"], ["off"]):
                raise ValueError("uso: crc on|off")
            self.con_crc = c.argumentos[0] == "on"
            self.mostrar(f"CRC en las órdenes: {'sí' if self.con_crc else 'no'}")
        elif c.nombre == "crudo":
            if self.activo is None:
                raise LookupError("no hay módulos conectados")
            await self.activo.cliente.enviar_crudo(c.resto)
        elif c.nombre == "repetir":
            await self._repetir(c.resto)
        elif c.nombre == "ping":  # ping auto on|off [ms]
            self._ping_automatico(c.argumentos[1:])
        elif c.nombre == "ack":
            self._ack(c.argumentos)
        elif c.nombre == "pendientes":
            await self._pendientes()
        elif c.nombre == "registro":
            await self._registro(c.argumentos)
        elif c.nombre == "sim":
            await self._sim(c.resto)
        return True

    def _ack(self, argumentos: list[str]) -> None:
        if argumentos[:1] not in (["on"], ["off"]):
            raise ValueError("uso: ack on|off")
        self.ack_activo = argumentos[0] == "on"
        for m in self.modulos:
            if m.procesador is not None:
                m.procesador.ack_activo = self.ack_activo
        if self.ack_activo:
            self.mostrar("ack automático encendido: se confirma lo registrado.")
        else:
            self.mostrar("ack automático apagado: los eventos se acumulan en el módulo.", AMARILLO)

    async def _pendientes(self) -> None:
        if self.activo is None or self.activo.procesador is None:
            raise LookupError("no hay un módulo conectado con registro de eventos")
        cantidad = await self.activo.procesador.pedir_pendientes()
        if cantidad is None:
            raise LookupError("eventos.pendientes sin respuesta")
        self.mostrar(f"[{self.activo.nombre}] el módulo reenvía {cantidad} evento(s)")

    async def _registro(self, argumentos: list[str]) -> None:
        if self.registro is None:
            raise LookupError("la consola corre sin registro (--registro)")
        if argumentos[:1] == ["ultimos"]:
            n = int(argumentos[1]) if len(argumentos) > 1 and argumentos[1].isdigit() else 20
            asientos = await asyncio.to_thread(self.registro.ultimos, n)
            if not asientos:
                self.mostrar("Registro vacío.")
            for a in asientos:
                self.mostrar(f"{a.id:>6} {a.ts_local[11:23]} {a.cajon}.{a.adu} arranque {a.arranque_id} "
                             f"seq {a.seq:<5} {a.tipo}")
        elif argumentos[:1] == ["verificar"]:
            revisados, roto = await asyncio.to_thread(self.registro.verificar)
            if roto is None:
                self.mostrar(f"Cadena íntegra: {revisados} asiento(s) en {self.registro.ruta}")
            else:
                self.mostrar(f"CADENA ROTA en el asiento {roto} (revisados {revisados}): "
                             "fue modificado o borrado", ROJO)
        else:
            raise ValueError("uso: registro ultimos [n] | registro verificar")

    async def _sim(self, orden: str) -> None:
        """Manda una línea al canal de control del simulador del módulo activo."""
        if self.activo is None or not self.activo.destino.startswith("tcp:"):
            raise LookupError("sim solo sirve con un módulo del simulador (--tcp) como activo")
        host, _, puerto = self.activo.destino[len("tcp:"):].rpartition(":")
        host = "127.0.0.1" if host == "localhost" else host
        try:
            lector, escritor = await asyncio.wait_for(
                asyncio.open_connection(host, int(puerto) + SIM_CONTROL_DESPLAZAMIENTO), SIM_CONTROL_TIMEOUT_S)
            try:
                escritor.write(orden.encode("utf-8") + b"\n")
                await escritor.drain()
                respuesta = await asyncio.wait_for(lector.readline(), SIM_CONTROL_TIMEOUT_S)
            finally:
                escritor.close()
        except (OSError, asyncio.TimeoutError) as error:
            raise LookupError(f"canal de control del simulador: {error or 'sin respuesta'}") from None
        texto = respuesta.decode("utf-8", errors="replace").strip()
        self.mostrar(f"[{self.activo.nombre}] sim: {texto}", ROJO if texto.startswith("error") else "")

    def _listar(self) -> None:
        if not self.modulos:
            self.mostrar("Sin módulos.")
        for m in self.modulos:
            marca = "*" if m is self.activo else " "
            rol = "sí" if m.rol_cajon else "no"
            self.mostrar(f"{marca} {m.nombre:<8} {m.destino:<24} cajón {m.cajon} ADU {m.adu} "
                         f"rol de cajón {rol:<3} {m.estado}")

    def _usar(self, nombre: str) -> None:
        for m in self.modulos:
            if m.nombre == nombre or m.destino == nombre:
                self.activo = m
                self.mostrar(f"Módulo activo: {m.nombre}")
                return
        raise LookupError(f"no hay un módulo {nombre!r}; ver 'modulos'")

    async def _repetir(self, resto: str) -> None:
        texto, n = separar_repeticion(resto)
        comando = parsear(texto)
        if comando is None or comando.es_local:
            raise ValueError("repetir solo acepta órdenes al módulo")
        modulo = self.destino_de(comando)
        stats = modulo.cliente.estadisticas
        reintentos_antes, tiempos_antes = stats.reintentos, len(stats.tiempos)
        respuestas = perdidas = 0
        self.silencio = True
        try:
            for _ in range(n):
                try:
                    await modulo.cliente.enviar(comando.nombre, **comando.parametros)
                    respuestas += 1
                except SinRespuesta:
                    perdidas += 1
        finally:
            self.silencio = False
        tiempos = stats.tiempos[tiempos_antes:]
        medio = f"{statistics.mean(tiempos) * 1000:.1f} ms" if tiempos else "-"
        maximo = f"{max(tiempos) * 1000:.1f} ms" if tiempos else "-"
        self.mostrar(f"{n} enviadas: {respuestas} respuestas, {stats.reintentos - reintentos_antes} "
                     f"reintentos, {perdidas} sin respuesta. Tiempo medio {medio}, máximo {maximo}")

    def _ping_automatico(self, argumentos: list[str]) -> None:
        if argumentos[:1] not in (["on"], ["off"]):
            raise ValueError("uso: ping auto on|off [ms]")
        if self._ping_auto is not None:
            self._ping_auto.cancel()
            self._ping_auto = None
        if argumentos[0] == "off":
            self.mostrar("Ping automático apagado.")
            return
        periodo_ms = int(argumentos[1]) if len(argumentos) > 1 else PING_AUTO_MS

        async def bucle() -> None:
            while True:
                await asyncio.sleep(periodo_ms / 1000)
                for m in self.modulos:
                    if m.estado != "conectado":
                        continue
                    try:
                        envio = await m.cliente.enviar("ping")
                        if m.procesador is not None:
                            await m.procesador.ver_respuesta("ping", envio.respuesta)
                    except (SinRespuesta, TransporteCerrado) as error:
                        self.mostrar(f"[{m.nombre}] ping automático: {error}", ROJO)

        self._ping_auto = asyncio.create_task(bucle())
        self.mostrar(f"Ping automático cada {periodo_ms} ms.")

    async def cerrar(self) -> None:
        self._cerrando = True
        if self._ping_auto is not None:
            self._ping_auto.cancel()
        for tarea in list(self._tareas):
            tarea.cancel()
        for m in self.modulos:
            if m.procesador is not None:
                await m.procesador.detener()
            await m.cliente.cerrar()
        if self.registro is not None:
            self.registro.cerrar()
        if self._log is not None:
            self._log.close()


async def _lineas_de_entrada():
    """Con terminal: prompt_toolkit (historial y edición). Sin terminal: stdin línea a línea."""
    if sys.stdin.isatty() and sys.stdout.isatty():
        from prompt_toolkit import PromptSession

        sesion: PromptSession[str] = PromptSession()
        while True:
            try:
                yield await sesion.prompt_async("> ")
            except KeyboardInterrupt:
                continue
            except EOFError:
                return
    else:
        while True:
            linea = await asyncio.to_thread(sys.stdin.readline)
            if not linea:
                return
            yield linea


async def correr(destinos: list[str], log: Path | None, registro: Path | None = None,
                 carro: str = "banco") -> int:
    interactiva = sys.stdin.isatty() and sys.stdout.isatty()
    consola = Consola(destinos, log, colores=sys.stdout.isatty(), registro=registro, carro=carro)
    print(bienvenida())
    if interactiva:
        from prompt_toolkit.patch_stdout import patch_stdout

        contexto = patch_stdout(raw=True)  # el tráfico se imprime sin pisar la línea que se escribe
    else:
        from contextlib import nullcontext

        contexto = nullcontext()
    with contexto:
        await consola.conectar_todos()
        try:
            async for linea in _lineas_de_entrada():
                if not await consola.ejecutar(linea):
                    break
        finally:
            await consola.cerrar()
    print("Hasta luego.")
    return 0
