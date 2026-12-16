"""Registro local inmutable de eventos (spec sw §16.3 y §18.4; plan 03).

SQLite en modo WAL con una tabla de solo agregado. Cada asiento lleva el SHA-256 del anterior más
todos sus campos, en orden fijo: cambiar cualquier campo de un asiento (o borrarlo) rompe la
cadena desde ahí, y `verificar()` lo encuentra. UPDATE y DELETE fallan por triggers.

Las operaciones son síncronas y cortas; el código async las llama con `asyncio.to_thread`.
Un lock interno las serializa entre hilos.
"""

from __future__ import annotations

import hashlib
import json
import sqlite3
import threading
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path

HASH_INICIAL = "0" * 64

_ESQUEMA = """
CREATE TABLE IF NOT EXISTS asientos (
    id          INTEGER PRIMARY KEY,
    ts_local    TEXT    NOT NULL,
    carro       TEXT    NOT NULL,
    cajon       INTEGER NOT NULL,
    adu         INTEGER NOT NULL,
    arranque_id INTEGER NOT NULL,
    seq         INTEGER NOT NULL,
    tipo        TEXT    NOT NULL,
    json        TEXT    NOT NULL,
    hash_prev   TEXT    NOT NULL,
    hash        TEXT    NOT NULL
);
CREATE INDEX IF NOT EXISTS asientos_modulo ON asientos (carro, cajon, adu, arranque_id, seq);
CREATE TRIGGER IF NOT EXISTS asientos_sin_update BEFORE UPDATE ON asientos
BEGIN SELECT RAISE(ABORT, 'registro inmutable: UPDATE prohibido'); END;
CREATE TRIGGER IF NOT EXISTS asientos_sin_delete BEFORE DELETE ON asientos
BEGIN SELECT RAISE(ABORT, 'registro inmutable: DELETE prohibido'); END;
"""

_COLUMNAS = "id, ts_local, carro, cajon, adu, arranque_id, seq, tipo, json, hash_prev, hash"


@dataclass(frozen=True)
class Asiento:
    id: int
    ts_local: str
    carro: str
    cajon: int
    adu: int
    arranque_id: int
    seq: int
    tipo: str
    json: str
    hash_prev: str
    hash: str


def calcular_hash(hash_prev: str, id: int, ts_local: str, carro: str, cajon: int, adu: int,
                  arranque_id: int, seq: int, tipo: str, json_texto: str) -> str:
    """SHA-256 de hash_prev + todos los campos salvo `hash`, serializados en orden fijo."""
    campos = [hash_prev, id, ts_local, carro, cajon, adu, arranque_id, seq, tipo, json_texto]
    datos = json.dumps(campos, ensure_ascii=False, separators=(",", ":"))
    return hashlib.sha256(datos.encode("utf-8")).hexdigest()


class Registro:
    def __init__(self, ruta: Path | str, carro: str) -> None:
        self.ruta = str(ruta)
        self.carro = carro
        self._lock = threading.Lock()
        self._db = sqlite3.connect(self.ruta, check_same_thread=False, isolation_level=None)
        self._db.execute("PRAGMA journal_mode=WAL")
        # FULL: un asiento confirmado sobrevive a un corte de energía de la Raspi (trazabilidad).
        self._db.execute("PRAGMA synchronous=FULL")
        self._db.executescript(_ESQUEMA)

    def cerrar(self) -> None:
        with self._lock:
            self._db.close()

    def agregar(self, cajon: int, adu: int, arranque_id: int, seq: int, tipo: str,
                json_texto: str) -> Asiento:
        return self.agregar_lote(cajon, adu, arranque_id, [(seq, tipo, json_texto)])[0]

    def agregar_lote(self, cajon: int, adu: int, arranque_id: int,
                     eventos: list[tuple[int, str, str]]) -> list[Asiento]:
        """Agrega (seq, tipo, json) en orden, en una sola transacción: un solo fsync por lote."""
        asientos: list[Asiento] = []
        with self._lock:
            self._db.execute("BEGIN IMMEDIATE")
            try:
                fila = self._db.execute("SELECT id, hash FROM asientos ORDER BY id DESC LIMIT 1").fetchone()
                id_nuevo, hash_prev = (fila[0] + 1, fila[1]) if fila else (1, HASH_INICIAL)
                for seq, tipo, json_texto in eventos:
                    ts_local = datetime.now().astimezone().isoformat(timespec="milliseconds")
                    asiento = Asiento(id_nuevo, ts_local, self.carro, cajon, adu, arranque_id, seq, tipo,
                                      json_texto, hash_prev,
                                      calcular_hash(hash_prev, id_nuevo, ts_local, self.carro, cajon, adu,
                                                    arranque_id, seq, tipo, json_texto))
                    self._db.execute(f"INSERT INTO asientos ({_COLUMNAS}) VALUES (?,?,?,?,?,?,?,?,?,?,?)",
                                     (asiento.id, asiento.ts_local, asiento.carro, asiento.cajon, asiento.adu,
                                      asiento.arranque_id, asiento.seq, asiento.tipo, asiento.json,
                                      asiento.hash_prev, asiento.hash))
                    asientos.append(asiento)
                    id_nuevo, hash_prev = id_nuevo + 1, asiento.hash
                self._db.execute("COMMIT")
            except BaseException:
                self._db.execute("ROLLBACK")
                raise
        return asientos

    def ultimo_seq(self, cajon: int, adu: int, arranque_id: int) -> int:
        """Último seq registrado de ese módulo en ese arranque (0 si no hay ninguno)."""
        with self._lock:
            fila = self._db.execute(
                "SELECT MAX(seq) FROM asientos WHERE carro = ? AND cajon = ? AND adu = ? AND arranque_id = ?",
                (self.carro, cajon, adu, arranque_id)).fetchone()
        return fila[0] or 0

    def ultimos(self, n: int) -> list[Asiento]:
        with self._lock:
            filas = self._db.execute(
                f"SELECT {_COLUMNAS} FROM asientos ORDER BY id DESC LIMIT ?", (n,)).fetchall()
        return [Asiento(*f) for f in reversed(filas)]

    def verificar(self) -> tuple[int, int | None]:
        """Recalcula la cadena. Devuelve (asientos revisados, id del primero roto o None)."""
        with self._lock:
            filas = self._db.execute(f"SELECT {_COLUMNAS} FROM asientos ORDER BY id").fetchall()
        hash_esperado = HASH_INICIAL
        id_esperado = 1
        for revisados, fila in enumerate(filas, start=1):
            a = Asiento(*fila)
            recalculado = calcular_hash(a.hash_prev, a.id, a.ts_local, a.carro, a.cajon, a.adu,
                                        a.arranque_id, a.seq, a.tipo, a.json)
            # Un id salteado es un asiento borrado; un hash_prev distinto, un asiento anterior cambiado.
            if a.id != id_esperado or a.hash_prev != hash_esperado or a.hash != recalculado:
                return revisados, a.id
            hash_esperado, id_esperado = a.hash, a.id + 1
        return len(filas), None
