#pragma once
// HAL de la placa ESP32 (framework Arduino).

#include <Arduino.h>
#include <Preferences.h>
#include <hal.h>

namespace argos {
namespace hal_esp32 {

class RelojEsp32 : public hal::Reloj {
public:
    uint32_t ms() const override { return millis(); }
};

// USB serie (UART0). El framing y el CRC llegan en el plan 02.
class TransporteUart : public hal::Transporte {
public:
    explicit TransporteUart(HardwareSerial& serie) : serie_(serie) {}
    size_t disponibles() override { return static_cast<size_t>(serie_.available()); }
    size_t leer(uint8_t* destino, size_t max) override { return serie_.read(destino, max); }
    size_t espacioEscritura() override { return static_cast<size_t>(serie_.availableForWrite()); }
    size_t escribir(const uint8_t* datos, size_t n) override;

private:
    HardwareSerial& serie_;
};

// NVS por la librería Preferences, en el espacio de nombres "argos".
class AlmacenNvs : public hal::Almacen {
public:
    bool iniciar();
    bool leerEntero(const char* clave, int32_t& valor) override;
    bool escribirEntero(const char* clave, int32_t valor) override;
    bool leerTexto(const char* clave, std::string& valor) override;
    bool escribirTexto(const char* clave, const std::string& valor) override;
    bool borrar(const char* clave) override;

private:
    Preferences preferencias_;
};

class SistemaEsp32 : public hal::Sistema {
public:
    hal::CausaArranque causaArranque() const override;
    void reiniciar() override;
};

}  // namespace hal_esp32
}  // namespace argos
