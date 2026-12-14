"""Consola (plan 02): análisis de líneas, ruteo y comandos locales, sin terminal ni módulos reales."""

import asyncio

import pytest

from dispensador.consola import parsear, separar_repeticion
from dispensador.consola.app import Consola, Modulo
from dispensador.placas.cliente import Cliente
from dispensador.placas.transporte import TransporteTcp


def test_parsear_parametros_como_json():
    c = parsear('cajon.led modo=fijo color=[255,0,0,0] ms=500 nota="dos palabras"')
    assert c.nombre == "cajon.led"
    assert c.parametros == {"modo": "fijo", "color": [255, 0, 0, 0], "ms": 500, "nota": "dos palabras"}
    assert c.argumentos == []


def test_parsear_linea_vacia_y_locales():
    assert parsear("   ") is None
    assert parsear("salir").es_local
    assert parsear("ping auto on 500").es_local
    assert not parsear("ping adu=2").es_local
    assert parsear('crudo {"op":"x","cmd":"ping"}').resto == '{"op":"x","cmd":"ping"}'


def test_separar_repeticion():
    assert separar_repeticion("ping adu=2 1000") == ("ping adu=2", 1000)
    with pytest.raises(ValueError):
        separar_repeticion("ping")


def _consola_con_modulos() -> Consola:
    consola = Consola([], colores=False)
    for adu in (1, 2, 3):
        modulo = Modulo(f"tcp:localhost:701{adu}", Cliente(TransporteTcp("localhost", 7010 + adu)),
                        cajon=1, adu=adu, rol_cajon=adu == 1, estado="conectado")
        consola.modulos.append(modulo)
    consola.activo = consola.modulos[1]
    return consola


def test_ruteo_por_adu_por_cajon_y_activo():
    consola = _consola_con_modulos()
    assert consola.destino_de(parsear("ping")).adu == 2  # activo
    assert consola.destino_de(parsear("ping adu=3")).adu == 3
    assert consola.destino_de(parsear("cajon.abrir modo=parcial ttl_s=30")).adu == 1  # rol de cajón
    with pytest.raises(LookupError):
        consola.destino_de(parsear("ping adu=6"))


def test_usar_y_salir(capsys):
    async def prueba():
        consola = _consola_con_modulos()
        assert await consola.ejecutar("usar 1.3")
        assert consola.activo.adu == 3
        assert await consola.ejecutar("usar 9.9")  # error, pero sigue
        assert await consola.ejecutar("crc off")
        assert consola.con_crc is False
        assert await consola.ejecutar("salir") is False

    asyncio.run(prueba())
    salida = capsys.readouterr().out
    assert "Módulo activo: 1.3" in salida
    assert "no hay un módulo '9.9'" in salida
