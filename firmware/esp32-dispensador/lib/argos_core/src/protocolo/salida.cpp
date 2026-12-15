#include "salida.h"

#include "marco.h"

namespace argos {
namespace protocolo {

void Salida::enviar(const std::string& json) {
    const std::string linea = conSufijo(json);
    if (pendientes() + linea.size() > PENDIENTE_MAX) {
        ++descartadas_;
        return;
    }
    pendiente_ += linea;
}

void Salida::vaciar() {
    while (pendientes() > 0) {
        const size_t espacio = transporte_.espacioEscritura();
        if (espacio == 0) {
            break;
        }
        const size_t a_escribir = pendientes() < espacio ? pendientes() : espacio;
        const size_t escritos = transporte_.escribir(
            reinterpret_cast<const uint8_t*>(pendiente_.data() + enviado_), a_escribir);
        if (escritos == 0) {
            break;
        }
        enviado_ += escritos;
    }
    if (enviado_ == pendiente_.size()) {
        pendiente_.clear();
        enviado_ = 0;
    } else if (enviado_ >= PENDIENTE_MAX / 2) {
        // Compacta lo ya enviado para que el buffer no crezca con envíos parciales.
        pendiente_.erase(0, enviado_);
        enviado_ = 0;
    }
}

}  // namespace protocolo
}  // namespace argos
