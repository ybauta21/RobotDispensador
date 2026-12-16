"""Registro inmutable (plan 03): cadena de hash, triggers y detección de cambios hechos a mano."""

import sqlite3

import pytest

from dispensador.registro import Registro


def _registro_con_3(tmp_path):
    r = Registro(tmp_path / "r.sqlite", carro="banco")
    for seq in (1, 2, 3):
        r.agregar(1, 2, 57, seq, "prueba", f'{{"evento":"prueba","seq":{seq}}}')
    return r


def test_agregar_y_verificar(tmp_path):
    r = _registro_con_3(tmp_path)
    assert r.verificar() == (3, None)
    ultimos = r.ultimos(2)
    assert [a.seq for a in ultimos] == [2, 3]
    assert ultimos[1].hash_prev == ultimos[0].hash
    assert r.ultimo_seq(1, 2, 57) == 3
    assert r.ultimo_seq(1, 2, 58) == 0
    assert r.ultimo_seq(1, 3, 57) == 0


def test_update_y_delete_prohibidos(tmp_path):
    r = _registro_con_3(tmp_path)
    r.cerrar()
    db = sqlite3.connect(tmp_path / "r.sqlite")
    with pytest.raises(sqlite3.DatabaseError, match="inmutable"):
        db.execute("UPDATE asientos SET json = '{}' WHERE id = 2")
    with pytest.raises(sqlite3.DatabaseError, match="inmutable"):
        db.execute("DELETE FROM asientos WHERE id = 2")
    db.close()


@pytest.mark.parametrize("cambio", [
    "json = '{\"evento\":\"prueba\",\"seq\":99}'",
    "seq = 20",
    "cajon = 4",
    "adu = 1",
])
def test_cadena_detecta_cambio_a_mano(tmp_path, cambio):
    r = _registro_con_3(tmp_path)
    r.cerrar()
    # Quien quiera alterar el registro tiene que sacar los triggers primero: igual se detecta.
    db = sqlite3.connect(tmp_path / "r.sqlite")
    db.execute("DROP TRIGGER asientos_sin_update")
    db.execute(f"UPDATE asientos SET {cambio} WHERE id = 2")
    db.commit()
    db.close()
    assert Registro(tmp_path / "r.sqlite", carro="banco").verificar() == (2, 2)


def test_cadena_detecta_asiento_borrado(tmp_path):
    r = _registro_con_3(tmp_path)
    r.cerrar()
    db = sqlite3.connect(tmp_path / "r.sqlite")
    db.execute("DROP TRIGGER asientos_sin_delete")
    db.execute("DELETE FROM asientos WHERE id = 2")
    db.commit()
    db.close()
    assert Registro(tmp_path / "r.sqlite", carro="banco").verificar() == (2, 3)


def test_reabrir_sigue_la_cadena(tmp_path):
    _registro_con_3(tmp_path).cerrar()
    r = Registro(tmp_path / "r.sqlite", carro="banco")
    r.agregar(1, 2, 58, 1, "modulo.arranque", "{}")
    assert r.verificar() == (4, None)
