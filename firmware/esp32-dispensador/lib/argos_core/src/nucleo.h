#pragma once
// Núcleo de la lógica del módulo: un único ciclo sin esperas bloqueantes.
// El protocolo, la cola de eventos y las secuencias se suman plan a plan.

#include <hal.h>

namespace argos {

class Nucleo {
public:
    explicit Nucleo(hal::Hal& hal);

    // Se llama en cada vuelta del ciclo principal. Nunca bloquea.
    void tick();

    // Vueltas del ciclo desde el arranque (diagnóstico y pruebas).
    uint32_t vueltas() const { return vueltas_; }

private:
    hal::Hal& hal_;
    uint32_t vueltas_ = 0;
};

}  // namespace argos
