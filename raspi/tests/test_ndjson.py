"""Framing NDJSON + CRC (plan 02). Mismos vectores que las pruebas del firmware."""

import pytest

from dispensador.placas import ndjson

PING = b'{"op":"a1","cmd":"ping","cajon":1}'


def test_crc_vector_estandar():
    assert ndjson.crc16(b"123456789") == 0x29B1


def test_crc_vector_del_protocolo():
    assert ndjson.crc16(PING) == 0x39FB


def test_codificar_igual_que_el_firmware():
    linea = ndjson.codificar({"op": "a1", "cmd": "ping", "cajon": 1})
    assert linea == PING + b"*39FB\n"
    assert ndjson.codificar({"op": "a1", "cmd": "ping", "cajon": 1}, con_crc=False) == PING + b"\n"


def test_decodificar_con_y_sin_sufijo():
    esperado = {"op": "a1", "cmd": "ping", "cajon": 1}
    assert ndjson.decodificar(PING + b"*39FB\r\n") == esperado
    assert ndjson.decodificar(PING + b"*39fb\n") == esperado
    assert ndjson.decodificar(PING) == esperado


def test_decodificar_ignora_nul_del_arranque():
    # El ESP32 manda un 0x00 antes del `modulo.arranque` (visto en placa, plan 03).
    assert ndjson.decodificar(b"\x00" + PING + b"*39FB\n") == {"op": "a1", "cmd": "ping", "cajon": 1}


@pytest.mark.parametrize(
    "linea, obligatorio",
    [
        (PING + b"*0000", False),  # CRC malo
        (PING, True),  # sin sufijo con CRC obligatorio
        (b'{"op":"x3","cmd":"ping"', False),  # JSON roto
        (b"[1,2,3]", False),  # no es un objeto
        (b"ets Jun  8 2016 00:22:57", False),  # texto del ROM del ESP32
        (b"x" * 3000, False),  # demasiado larga
    ],
)
def test_decodificar_rechaza(linea, obligatorio):
    with pytest.raises(ndjson.LineaInvalida):
        ndjson.decodificar(linea, crc_obligatorio=obligatorio)


def test_ida_y_vuelta_con_acentos():
    mensaje = {"op": "n1", "cmd": "ping", "cajon": 1, "nota": "cajón ñandú"}
    assert ndjson.decodificar(ndjson.codificar(mensaje)) == mensaje
