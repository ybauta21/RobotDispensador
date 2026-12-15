"""Pruebas del plan 01: estructura de paquetes y configuración de ejemplo."""

import importlib
from pathlib import Path

import pytest
import yaml


PAQUETES = [
    "dispensador.api",
    "dispensador.config",
    "dispensador.consola",
    "dispensador.modelos",
    "dispensador.placas",
    "dispensador.registro",
]


@pytest.mark.parametrize("paquete", PAQUETES)
def test_paquete_se_importa(paquete):
    assert importlib.import_module(paquete)


def test_config_de_ejemplo_tiene_un_modulo_con_rol_por_cajon():
    archivo = Path(importlib.import_module("dispensador.config").__file__).parent / "ejemplo.yaml"
    config = yaml.safe_load(archivo.read_text(encoding="utf-8"))
    for cajon in config["cajones"]:
        con_rol = [m for m in cajon["modulos"] if m.get("rol_cajon")]
        assert len(con_rol) == 1
        assert con_rol[0]["adu"] == 1
