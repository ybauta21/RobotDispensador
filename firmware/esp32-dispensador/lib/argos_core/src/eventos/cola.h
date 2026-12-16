#pragma once
// Cola de eventos sin confirmar (fw §4, Prot. §2.7 y §8.3).
// Lugares fijos en RAM estática: sin memoria dinámica, no se fragmenta en un equipo 24/7.
// Un reinicio la borra; el controlador lo detecta por el `arranque_id` nuevo.

#include <cstddef>
#include <cstdint>

namespace argos {
namespace eventos {

class Cola {
public:
    static constexpr size_t CAPACIDAD = 256;   // mínimo de la spec (fw §4)
    static constexpr size_t TEXTO_MAX = 256;   // JSON del evento, sin CRC ni '\n'

    struct Entrada {
        uint32_t seq;
        uint16_t largo;
        bool protegido;  // `eventos.perdidos`: nunca se descarta por desborde
        char texto[TEXTO_MAX];
    };

    // Guarda un evento ya serializado. Si la cola está llena, descarta el más viejo que no esté
    // protegido y lo suma a perdidos(). Devuelve false si el texto no entra en un lugar.
    bool agregar(uint32_t seq, const char* texto, size_t largo, bool protegido = false);
    // Saca todo lo que tenga seq <= hasta_seq. Un seq futuro vacía la cola sin error.
    void confirmar(uint32_t hasta_seq);
    // Si está llena, descarta ya el más viejo sin proteger (y lo suma a perdidos()).
    void hacerLugar() {
        if (cantidad_ == CAPACIDAD) descartarMasViejo();
    }

    size_t cantidad() const { return cantidad_; }
    // i = 0 es el más viejo.
    const Entrada& en(size_t i) const { return lugares_[(inicio_ + i) % CAPACIDAD]; }

    // Eventos descartados por desborde desde la última vez que se tomaron.
    uint32_t perdidos() const { return perdidos_; }
    uint32_t tomarPerdidos() {
        const uint32_t n = perdidos_;
        perdidos_ = 0;
        return n;
    }

private:
    void descartarMasViejo();

    Entrada lugares_[CAPACIDAD];
    size_t inicio_ = 0;
    size_t cantidad_ = 0;
    uint32_t perdidos_ = 0;
};

}  // namespace eventos
}  // namespace argos
