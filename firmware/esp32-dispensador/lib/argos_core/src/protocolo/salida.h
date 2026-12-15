#pragma once
// Cola de salida con un único escritor (Prot. §8.4): respuestas y eventos salen por acá,
// línea completa por línea completa, sin bloquear el ciclo.

#include <hal.h>

#include <string>

namespace argos {
namespace protocolo {

class Salida {
public:
    // Máximo de bytes pendientes. Si no hay quien lea (simulador sin cliente), las líneas que no
    // entran se descartan: los eventos se recuperan por la cola de eventos (plan 03).
    static constexpr size_t PENDIENTE_MAX = 16384;

    explicit Salida(hal::Transporte& transporte) : transporte_(transporte) {}

    // Encola un JSON ya serializado; le agrega el sufijo de CRC y el '\n'.
    void enviar(const std::string& json);
    // Escribe lo que entre en el transporte. Se llama en cada tick.
    void vaciar();

    size_t pendientes() const { return pendiente_.size() - enviado_; }
    uint32_t descartadas() const { return descartadas_; }

private:
    hal::Transporte& transporte_;
    std::string pendiente_;
    size_t enviado_ = 0;
    uint32_t descartadas_ = 0;
};

}  // namespace protocolo
}  // namespace argos
