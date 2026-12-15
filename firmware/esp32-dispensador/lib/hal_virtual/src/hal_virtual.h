#pragma once
// HAL virtual: implementaciones para la PC, usadas por las pruebas (native) y el simulador (sim).
// No se compila para la placa: el entorno esp32dev nunca lo incluye.

#include <hal.h>

#include <deque>
#include <map>
#include <string>

namespace argos {
namespace hal_virtual {

// Reloj controlable: avanza solo cuando se le pide (pruebas) o con el reloj real (simulador).
class RelojVirtual : public hal::Reloj {
public:
    uint32_t ms() const override { return ms_; }
    void avanzar(uint32_t delta_ms) { ms_ += delta_ms; }
    void fijar(uint32_t ms) { ms_ = ms; }

private:
    uint32_t ms_ = 0;
};

// Almacén en memoria, con persistencia opcional en un archivo JSON (simula la NVS entre reinicios).
class AlmacenVirtual : public hal::Almacen {
public:
    AlmacenVirtual() = default;
    // Con archivo: carga lo que haya y guarda en cada escritura.
    explicit AlmacenVirtual(std::string archivo);

    bool leerEntero(const char* clave, int32_t& valor) override;
    bool escribirEntero(const char* clave, int32_t valor) override;
    bool leerTexto(const char* clave, std::string& valor) override;
    bool escribirTexto(const char* clave, const std::string& valor) override;
    bool borrar(const char* clave) override;

private:
    bool cargar();
    bool guardar() const;

    std::string archivo_;
    std::map<std::string, int32_t> enteros_;
    std::map<std::string, std::string> textos_;
};

// Sistema virtual: la causa de arranque se fija desde afuera; reiniciar() solo lo registra.
class SistemaVirtual : public hal::Sistema {
public:
    hal::CausaArranque causaArranque() const override { return causa_; }
    void reiniciar() override { ++reinicios_pedidos_; }

    void fijarCausa(hal::CausaArranque causa) { causa_ = causa; }
    int reiniciosPedidos() const { return reinicios_pedidos_; }

private:
    hal::CausaArranque causa_ = hal::CausaArranque::encendido;
    int reinicios_pedidos_ = 0;
};

// Transporte en memoria para pruebas: lo que se "envía" al módulo y lo que el módulo escribió.
class TransporteMemoria : public hal::Transporte {
public:
    size_t disponibles() override { return entrada_.size(); }
    size_t leer(uint8_t* destino, size_t max) override;
    size_t espacioEscritura() override { return 4096; }
    size_t escribir(const uint8_t* datos, size_t n) override;

    void recibir(const std::string& bytes);
    std::string tomarSalida();

private:
    std::deque<uint8_t> entrada_;
    std::string salida_;
};

}  // namespace hal_virtual
}  // namespace argos
