#pragma once
// Transporte TCP del simulador: servidor de un solo cliente que acepta reconexiones.
// Toda la diferencia entre Winsock y POSIX queda en transporte_tcp.cpp.

#include <hal.h>

#include <cstdint>

namespace argos {
namespace sim {

class TransporteTcp : public hal::Transporte {
public:
    TransporteTcp();
    ~TransporteTcp() override;

    // Abre el puerto de escucha en 127.0.0.1. Devuelve false si no pudo.
    bool escuchar(uint16_t puerto);
    // Acepta un cliente si hay uno esperando (no bloquea). Un cliente nuevo reemplaza al anterior.
    void atender();
    bool conectado() const;
    // Falla `falla.desconexion` del canal de control: cierra el cliente actual y, mientras dure,
    // cierra enseguida todo cliente nuevo (el controlador ve la conexión caerse).
    void rechazar(bool si);

    size_t disponibles() override;
    size_t leer(uint8_t* destino, size_t max) override;
    size_t espacioEscritura() override;
    size_t escribir(const uint8_t* datos, size_t n) override;

private:
    void cerrarCliente();

    intptr_t servidor_;
    intptr_t cliente_;
    bool rechazando_ = false;
};

}  // namespace sim
}  // namespace argos
