#include "cola.h"

#include <cstring>

namespace argos {
namespace eventos {

bool Cola::agregar(uint32_t seq, const char* texto, size_t largo, bool protegido) {
    if (largo > TEXTO_MAX) {
        return false;
    }
    hacerLugar();
    Entrada& e = lugares_[(inicio_ + cantidad_) % CAPACIDAD];
    e.seq = seq;
    e.largo = static_cast<uint16_t>(largo);
    e.protegido = protegido;
    std::memcpy(e.texto, texto, largo);
    ++cantidad_;
    return true;
}

void Cola::confirmar(uint32_t hasta_seq) {
    while (cantidad_ > 0 && lugares_[inicio_].seq <= hasta_seq) {
        inicio_ = (inicio_ + 1) % CAPACIDAD;
        --cantidad_;
    }
}

void Cola::descartarMasViejo() {
    // El más viejo sin proteger. Si todos están protegidos (el controlador no confirma nunca),
    // se descarta el más viejo igual: la cola no puede crecer.
    size_t victima = 0;
    while (victima < cantidad_ && en(victima).protegido) {
        ++victima;
    }
    if (victima == cantidad_) {
        victima = 0;
    }
    // Corre una posición los anteriores a la víctima (normalmente ninguno o uno).
    for (size_t i = victima; i > 0; --i) {
        lugares_[(inicio_ + i) % CAPACIDAD] = lugares_[(inicio_ + i - 1) % CAPACIDAD];
    }
    inicio_ = (inicio_ + 1) % CAPACIDAD;
    --cantidad_;
    ++perdidos_;
}

}  // namespace eventos
}  // namespace argos
