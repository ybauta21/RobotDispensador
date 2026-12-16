#include "hal_esp32.h"

#include <driver/uart.h>
#include <esp_system.h>

namespace argos {
namespace hal_esp32 {

// ---- TransporteUart ----

// Margen para los encabezados que el driver agrega en el ring buffer de TX por cada write.
constexpr size_t TX_MARGEN = 128;
// Tope por write: acota cuánto puede tardar uno si el cálculo del margen quedara corto.
constexpr size_t TX_MAX_POR_WRITE = 256;

size_t TransporteUart::espacioEscritura() {
    // No se usa availableForWrite(): con el ring buffer lleno devuelve el espacio del FIFO de
    // hardware en lugar de 0, y el write siguiente bloquea hasta que el buffer se vacía. Con una
    // ráfaga grande eso trabó el ciclo más de 1 s y disparó el watchdog (validación del plan 03).
    size_t libre = 0;
    if (uart_get_tx_buffer_free_size(UART_NUM_0, &libre) != ESP_OK || libre <= TX_MARGEN) {
        return 0;
    }
    libre -= TX_MARGEN;
    return libre < TX_MAX_POR_WRITE ? libre : TX_MAX_POR_WRITE;
}

size_t TransporteUart::escribir(const uint8_t* datos, size_t n) {
    // Nunca bloquea: escribe solo lo que entra en el buffer de TX (Prot. §8.4).
    const size_t espacio = espacioEscritura();
    const size_t a_escribir = n < espacio ? n : espacio;
    return a_escribir == 0 ? 0 : serie_.write(datos, a_escribir);
}

// ---- AlmacenNvs ----

bool AlmacenNvs::iniciar() {
    return preferencias_.begin("argos", false);
}

bool AlmacenNvs::leerEntero(const char* clave, int32_t& valor) {
    if (!preferencias_.isKey(clave)) {
        return false;
    }
    valor = preferencias_.getInt(clave, 0);
    return true;
}

bool AlmacenNvs::escribirEntero(const char* clave, int32_t valor) {
    return preferencias_.putInt(clave, valor) == sizeof(int32_t);
}

bool AlmacenNvs::leerTexto(const char* clave, std::string& valor) {
    if (!preferencias_.isKey(clave)) {
        return false;
    }
    valor = preferencias_.getString(clave, "").c_str();
    return true;
}

bool AlmacenNvs::escribirTexto(const char* clave, const std::string& valor) {
    return preferencias_.putString(clave, valor.c_str()) == valor.size();
}

bool AlmacenNvs::borrar(const char* clave) {
    return preferencias_.remove(clave);
}

// ---- SistemaEsp32 ----

hal::CausaArranque SistemaEsp32::causaArranque() const {
    switch (esp_reset_reason()) {
        case ESP_RST_TASK_WDT:
        case ESP_RST_INT_WDT:
        case ESP_RST_WDT:
        // Un panic (excepción) no tiene causa propia en el protocolo: se informa como watchdog,
        // que es el reinicio anormal más cercano (propuesta).
        case ESP_RST_PANIC:
            return hal::CausaArranque::watchdog;
        case ESP_RST_BROWNOUT:
            return hal::CausaArranque::caida_tension;
        case ESP_RST_SW:
            return hal::CausaArranque::reinicio_externo;
        default:
            // El ESP32 clásico no distingue el botón EN de un encendido (Prot. §6).
            return hal::CausaArranque::encendido;
    }
}

void SistemaEsp32::reiniciar() {
    esp_restart();
}

}  // namespace hal_esp32
}  // namespace argos
