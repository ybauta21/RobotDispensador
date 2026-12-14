#pragma once
// Versiones que el módulo informa en `ping` (Prot. §2.1).
// Cada plan cerrado sube el menor: 0.NN.0 (plan general §4).

#define ARGOS_FW_VERSION        "0.1.0"
#define ARGOS_PROTOCOLO_VERSION "0.2"

// ARGOS_COMPILADO lo define tools/version_compilado.py (fecha ISO de la compilación).
#ifndef ARGOS_COMPILADO
#define ARGOS_COMPILADO "desconocido"
#endif
