#include "nucleo.h"

namespace argos {

Nucleo::Nucleo(hal::Hal& hal) : hal_(hal) {}

void Nucleo::tick() {
    ++vueltas_;

    // Hasta el plan 02 no hay protocolo: se descarta lo que llegue para no llenar el buffer.
    uint8_t descarte[64];
    while (hal_.transporte.disponibles() > 0) {
        if (hal_.transporte.leer(descarte, sizeof(descarte)) == 0) {
            break;
        }
    }
}

}  // namespace argos
