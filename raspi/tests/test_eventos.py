"""Procesador de eventos (plan 03): huecos, duplicados, arranque_id nuevo y ack."""

import asyncio
import json

from dispensador.modelos import Evento, Respuesta
from dispensador.placas import eventos as mod_eventos
from dispensador.placas.cliente import Envio
from dispensador.placas.eventos import ProcesadorEventos
from dispensador.registro import Registro


def _evento(seq, nombre="prueba", **extra):
    return Evento.model_validate({"evento": nombre, "cajon": 1, "adu": 2, "seq": seq, "t_ms": seq * 10, **extra})


class ModuloFalso:
    """Responde `eventos.pendientes` reenviando su cola y `eventos.ack` sacándolos."""

    def __init__(self, arranque_id=57):
        self.arranque_id = arranque_id
        self.cola: dict[int, Evento] = {}
        self.ordenes: list[tuple[str, dict]] = []
        self.procesador: ProcesadorEventos | None = None

    def emitir(self, seq, nombre="prueba", entregar=True, **extra):
        e = _evento(seq, nombre, **extra)
        self.cola[seq] = e
        if entregar:
            self.procesador.recibir(e)

    async def enviar(self, cmd, **params):
        self.ordenes.append((cmd, params))
        r = {"op": "x", "estado": "ok", "cajon": 1, "adu": 2}
        if cmd == "eventos.pendientes":
            r.update(arranque_id=self.arranque_id, cantidad=len(self.cola))
            for seq in sorted(self.cola):
                self.procesador.recibir(self.cola[seq])
        elif cmd == "eventos.ack":
            for seq in [s for s in self.cola if s <= params["hasta_seq"]]:
                del self.cola[seq]
            r.update(sin_ack=len(self.cola))
        return Envio(Respuesta.model_validate(r), 0, 0.0)

    def contar(self, cmd):
        return sum(1 for c, _ in self.ordenes if c == cmd)


def _armar(tmp_path, arranque_id=57):
    registro = Registro(tmp_path / "r.sqlite", carro="banco")
    modulo = ModuloFalso(arranque_id)
    avisos: list[str] = []
    p = ProcesadorEventos(registro, 1, 2, modulo.enviar, avisar=avisos.append)
    modulo.procesador = p
    return registro, modulo, p, avisos


async def _esperar(p):
    for _ in range(5):  # lo que se procesa puede encolar reenvíos
        await p.esperar_vacio()
        await asyncio.sleep(0)


def test_hueco_pide_pendientes_y_procesa_en_orden(tmp_path):
    async def prueba():
        registro, modulo, p, _ = _armar(tmp_path)
        p.iniciar()
        await p.fijar_arranque(57)
        p.ultimo_seq = 411
        modulo.emitir(412)
        modulo.emitir(413, entregar=False)  # se pierde en el cable
        modulo.emitir(414)
        await _esperar(p)
        assert modulo.contar("eventos.pendientes") == 1
        assert [a.seq for a in registro.ultimos(10)] == [412, 413, 414]
        assert p.fuera_de_orden == {}
        await p.detener()

    asyncio.run(prueba())


def test_duplicados_se_descartan(tmp_path):
    async def prueba():
        registro, modulo, p, _ = _armar(tmp_path)
        p.iniciar()
        await p.fijar_arranque(57)
        for seq in (1, 2, 3):
            modulo.emitir(seq)
        await _esperar(p)
        await p.pedir_pendientes()  # reenvía 1, 2 y 3 (sin ack): todos duplicados
        await _esperar(p)
        assert [a.seq for a in registro.ultimos(10)] == [1, 2, 3]
        assert p.duplicados == 3
        await p.detener()

    asyncio.run(prueba())


def test_arranque_id_nuevo_reinicia_la_secuencia(tmp_path):
    async def prueba():
        registro, modulo, p, avisos = _armar(tmp_path)
        p.iniciar()
        modulo.emitir(1, "modulo.arranque", arranque_id=57)
        modulo.emitir(2)
        await _esperar(p)
        # Reinicio del módulo: cola vacía, seq vuelve a 1.
        modulo.arranque_id = 58
        modulo.cola.clear()
        modulo.emitir(1, "modulo.arranque", arranque_id=58)
        modulo.emitir(2)
        await _esperar(p)
        asientos = registro.ultimos(10)
        assert [(a.arranque_id, a.seq) for a in asientos] == [(57, 1), (57, 2), (58, 1), (58, 2)]
        assert any("arranque_id nuevo 57 → 58" in a for a in avisos)
        await p.detener()

    asyncio.run(prueba())


def test_arranque_perdido_se_detecta_por_ping(tmp_path):
    """USB desenchufado: el `modulo.arranque` nuevo no llega; ping trae el arranque_id y pendientes lo recupera."""
    async def prueba():
        registro, modulo, p, _ = _armar(tmp_path)
        p.iniciar()
        await p.fijar_arranque(57)
        for seq in (1, 2, 3, 4):
            modulo.emitir(seq)
        await _esperar(p)
        modulo.arranque_id = 58
        modulo.cola.clear()
        modulo.emitir(1, "modulo.arranque", entregar=False, arranque_id=58)
        modulo.emitir(2, entregar=False)
        ping = Respuesta.model_validate({"op": "p", "estado": "ok", "arranque_id": 58, "eventos_sin_ack": 2})
        await p.ver_respuesta("ping", ping)
        await _esperar(p)
        assert [(a.arranque_id, a.seq) for a in registro.ultimos(3)] == [(57, 4), (58, 1), (58, 2)]
        await p.detener()

    asyncio.run(prueba())


def test_ack_cada_10_eventos_y_ack_off(tmp_path):
    async def prueba():
        _, modulo, p, _ = _armar(tmp_path)
        p.iniciar()
        await p.fijar_arranque(57)
        for seq in range(1, 11):
            modulo.emitir(seq)
        await _esperar(p)
        assert ("eventos.ack", {"hasta_seq": 10}) in modulo.ordenes
        assert modulo.cola == {}

        p.ack_activo = False
        for seq in range(11, 31):
            modulo.emitir(seq)
        await _esperar(p)
        await p.confirmar()
        assert len(modulo.cola) == 20  # se acumulan en el módulo
        p.ack_activo = True
        await p.confirmar()
        assert modulo.cola == {}
        await p.detener()

    asyncio.run(prueba())


def test_reinicio_de_la_raspi_no_duplica(tmp_path):
    async def prueba():
        registro, modulo, p, _ = _armar(tmp_path)
        p.ack_activo = False
        p.iniciar()
        await p.fijar_arranque(57)
        for seq in (1, 2, 3):
            modulo.emitir(seq)
        await _esperar(p)
        await p.detener()

        # Consola nueva con el mismo registro: el módulo reenvía 1..5.
        p2 = ProcesadorEventos(registro, 1, 2, modulo.enviar)
        modulo.procesador = p2
        p2.iniciar()
        modulo.emitir(4, entregar=False)
        modulo.emitir(5, entregar=False)
        await p2.fijar_arranque(57)
        await p2.pedir_pendientes()
        await _esperar(p2)
        assert [a.seq for a in registro.ultimos(10)] == [1, 2, 3, 4, 5]
        await p2.detener()

    asyncio.run(prueba())


def test_hueco_irrecuperable_se_acepta_y_avisa(tmp_path, monkeypatch):
    monkeypatch.setattr(mod_eventos, "ESPERA_HUECO_S", 0.05)
    monkeypatch.setattr(mod_eventos, "ACK_PERIODO_S", 0.02)

    async def prueba():
        registro, modulo, p, avisos = _armar(tmp_path)
        p.iniciar()
        await p.fijar_arranque(57)
        modulo.emitir(1)
        modulo.emitir(5)  # 2 a 4 se perdieron por desborde: el módulo ya no los tiene
        modulo.emitir(6, "eventos.perdidos", cantidad=3)
        await asyncio.sleep(0.3)
        await _esperar(p)
        assert [a.seq for a in registro.ultimos(10)] == [1, 5, 6]
        assert any("hueco sin recuperar: seq 2 a 4" in a for a in avisos)
        assert any("descartó 3" in a for a in avisos)
        assert json.loads(registro.ultimos(1)[0].json)["cantidad"] == 3
        await p.detener()

    asyncio.run(prueba())


def test_ack_lento_no_frena_el_procesamiento(tmp_path):
    """El ack va por la tarea periódica: con el módulo tardando en responder, se sigue registrando."""
    async def prueba():
        registro, modulo, p, _ = _armar(tmp_path)
        enviar_rapido = modulo.enviar

        async def enviar_lento(cmd, **params):
            if cmd == "eventos.ack":
                await asyncio.sleep(0.4)
            return await enviar_rapido(cmd, **params)

        p._enviar = enviar_lento
        p.iniciar()
        await p.fijar_arranque(57)
        for seq in range(1, 31):
            modulo.emitir(seq)
            await asyncio.sleep(0.003)
        await asyncio.sleep(0.1)
        assert p.ultimo_seq == 30  # sin esperar a que vuelvan los ack
        await asyncio.sleep(0.9)
        assert modulo.contar("eventos.ack") <= 3
        assert modulo.cola == {}
        await p.detener()

    asyncio.run(prueba())
