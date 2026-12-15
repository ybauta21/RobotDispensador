"""Cliente del protocolo contra un transporte falso (plan 02, Prot. §8.2)."""

import asyncio

import pytest

from dispensador.placas import ndjson
from dispensador.placas.cliente import Cliente, SinRespuesta
from dispensador.placas.transporte import Transporte, TransporteCerrado


class TransporteFalso(Transporte):
    """Módulo de mentira: `responder(orden, intento)` devuelve las líneas a contestar."""

    nombre = "falso"

    def __init__(self, responder):
        self.responder = responder
        self.escrito: list[dict] = []
        self.entrada: asyncio.Queue[bytes | None] = asyncio.Queue()
        self.intentos: dict[str, int] = {}

    async def abrir(self):
        pass

    async def cerrar(self):
        await self.entrada.put(None)

    async def leer(self):
        datos = await self.entrada.get()
        if datos is None:
            raise TransporteCerrado(self.nombre)
        return datos

    async def escribir(self, datos):
        orden = ndjson.decodificar(datos)
        self.escrito.append(orden)
        intento = self.intentos.get(orden["op"], 0)
        self.intentos[orden["op"]] = intento + 1
        for linea in self.responder(orden, intento):
            await self.entrada.put(linea)


def ok(orden, **extra):
    return ndjson.codificar({"op": orden["op"], "cajon": 1, "adu": 1, "estado": "ok", **extra})


def correr(prueba):
    asyncio.run(prueba())


def test_respuesta_inmediata():
    async def prueba():
        transporte = TransporteFalso(lambda orden, intento: [ok(orden)])
        cliente = Cliente(transporte, cajon=1)
        await cliente.abrir()
        envio = await cliente.enviar("ping")
        assert envio.respuesta.estado == "ok"
        assert envio.reintentos == 0
        assert transporte.escrito[0]["cmd"] == "ping"
        assert transporte.escrito[0]["cajon"] == 1
        await cliente.cerrar()

    correr(prueba)


def test_respuesta_perdida_reintenta_con_el_mismo_op():
    async def prueba():
        # La primera respuesta se pierde; responde al reintento.
        transporte = TransporteFalso(lambda orden, intento: [] if intento == 0 else [ok(orden)])
        cliente = Cliente(transporte, cajon=1, t_resp_s=0.05)
        await cliente.abrir()
        envio = await cliente.enviar("ping")
        assert envio.reintentos == 1
        assert len(transporte.escrito) == 2
        assert transporte.escrito[0]["op"] == transporte.escrito[1]["op"]
        await cliente.cerrar()

    correr(prueba)


def test_tres_reintentos_fallidos_lanzan_sin_respuesta():
    async def prueba():
        transporte = TransporteFalso(lambda orden, intento: [])
        cliente = Cliente(transporte, cajon=1, t_resp_s=0.02)
        await cliente.abrir()
        with pytest.raises(SinRespuesta):
            await cliente.enviar("ping")
        assert len(transporte.escrito) == 4  # envío original + 3 reintentos
        assert len({o["op"] for o in transporte.escrito}) == 1
        assert cliente.estadisticas.sin_respuesta == 1
        await cliente.cerrar()

    correr(prueba)


def test_respuesta_y_eventos_intercalados_con_basura():
    async def prueba():
        def responder(orden, intento):
            return [
                b"ets Jun  8 2016 00:22:57\r\n",  # texto del ROM
                ndjson.codificar({"evento": "modulo.arranque", "cajon": 1, "adu": 1, "seq": 1, "t_ms": 5}),
                b'{"op":"zz","cmd":"ping"}*0000\n',  # CRC malo
                ok(orden),
                ndjson.codificar({"evento": "prueba", "cajon": 1, "adu": 1, "seq": 2, "t_ms": 6}),
            ]

        eventos = []
        transporte = TransporteFalso(responder)
        cliente = Cliente(transporte, cajon=1)
        cliente.al_evento = eventos.append
        await cliente.abrir()
        envio = await cliente.enviar("ping")
        await asyncio.sleep(0.01)
        assert envio.respuesta.estado == "ok"
        assert [e.seq for e in eventos] == [1, 2]
        assert cliente.estadisticas.lineas_basura == 2
        await cliente.cerrar()

    correr(prueba)


def test_linea_partida_en_dos_lecturas():
    async def prueba():
        def responder(orden, intento):
            linea = ok(orden)
            return [linea[:10], linea[10:]]

        cliente = Cliente(TransporteFalso(responder), cajon=1)
        await cliente.abrir()
        envio = await cliente.enviar("ping")
        assert envio.respuesta.op
        await cliente.cerrar()

    correr(prueba)


def test_transporte_cerrado_avisa_y_falla_lo_pendiente():
    async def prueba():
        transporte = TransporteFalso(lambda orden, intento: [])
        cerrado = asyncio.Event()
        cliente = Cliente(transporte, cajon=1, t_resp_s=1.0)
        cliente.al_cerrarse = cerrado.set
        await cliente.abrir()
        tarea = asyncio.create_task(cliente.enviar("ping"))
        await asyncio.sleep(0.01)
        await transporte.entrada.put(None)  # se desenchufa
        with pytest.raises(TransporteCerrado):
            await tarea
        await asyncio.wait_for(cerrado.wait(), 1)
        assert cliente.abierto is False

    correr(prueba)
