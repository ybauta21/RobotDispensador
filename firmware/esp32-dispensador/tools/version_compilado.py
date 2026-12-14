# Script previo de PlatformIO: define ARGOS_COMPILADO con la fecha y hora de compilación (ISO 8601).
# Lo usa include/version.h para informarlo en `ping` (campo "compilado").
from datetime import datetime

Import("env")  # noqa: F821  (lo inyecta PlatformIO)

compilado = datetime.now().strftime("%Y-%m-%dT%H:%M:%S")
env.Append(CPPDEFINES=[("ARGOS_COMPILADO", env.StringifyMacro(compilado))])  # noqa: F821
