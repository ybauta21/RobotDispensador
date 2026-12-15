# Script de PlatformIO para el entorno `sim`: en Windows, enlaza Winsock.
import sys

Import("env")  # noqa: F821  (lo inyecta PlatformIO)

if sys.platform.startswith("win"):
    env.Append(LIBS=["ws2_32"])  # noqa: F821

# Nombre del ejecutable: argos_sim(.exe) en lugar de program(.exe).
env.Replace(PROGNAME="argos_sim")  # noqa: F821
