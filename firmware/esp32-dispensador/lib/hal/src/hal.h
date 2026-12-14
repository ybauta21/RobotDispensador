#pragma once
// Interfaces HAL: lo único que la lógica (argos_core) sabe del hardware.
// Implementaciones: src/hal_esp32 (placa) y lib/hal_virtual (pruebas y simulador).
// Sin Arduino.h: se compila igual para el ESP32 y para la PC.

#include <cstddef>
#include <cstdint>
#include <string>

namespace argos {
namespace hal {

// Tiempo monotónico en milisegundos desde el arranque.
class Reloj {
public:
    virtual ~Reloj() = default;
    virtual uint32_t ms() const = 0;
};

// Canal de bytes con el controlador (USB serie, TCP en el simulador). Nunca bloquea.
class Transporte {
public:
    virtual ~Transporte() = default;
    // Bytes que se pueden leer sin esperar.
    virtual size_t disponibles() = 0;
    // Lee hasta `max` bytes; devuelve cuántos leyó.
    virtual size_t leer(uint8_t* destino, size_t max) = 0;
    // Bytes que se pueden escribir sin bloquear.
    virtual size_t espacioEscritura() = 0;
    // Escribe hasta `n` bytes sin bloquear; devuelve cuántos escribió.
    virtual size_t escribir(const uint8_t* datos, size_t n) = 0;
};

// Almacenamiento persistente clave-valor (NVS en el ESP32). Las claves tienen hasta 15 caracteres.
class Almacen {
public:
    virtual ~Almacen() = default;
    virtual bool leerEntero(const char* clave, int32_t& valor) = 0;
    virtual bool escribirEntero(const char* clave, int32_t valor) = 0;
    virtual bool leerTexto(const char* clave, std::string& valor) = 0;
    virtual bool escribirTexto(const char* clave, const std::string& valor) = 0;
    virtual bool borrar(const char* clave) = 0;
};

// Causa del último arranque, ya traducida a los valores del evento modulo.arranque (Prot. §6).
enum class CausaArranque {
    encendido,
    watchdog,
    caida_tension,
    reinicio_externo,
};

// Servicios del sistema que la lógica necesita sin depender del SDK.
class Sistema {
public:
    virtual ~Sistema() = default;
    virtual CausaArranque causaArranque() const = 0;
    virtual void reiniciar() = 0;
};

// Conjunto de HAL que recibe el núcleo. Se suman interfaces plan a plan.
struct Hal {
    Reloj& reloj;
    Transporte& transporte;
    Almacen& almacen;
    Sistema& sistema;
};

}  // namespace hal
}  // namespace argos
