#include "hal_virtual.h"

#include <ArduinoJson.h>

#include <fstream>
#include <sstream>
#include <utility>

namespace argos {
namespace hal_virtual {

// ---- AlmacenVirtual ----

AlmacenVirtual::AlmacenVirtual(std::string archivo) : archivo_(std::move(archivo)) {
    cargar();
}

bool AlmacenVirtual::leerEntero(const char* clave, int32_t& valor) {
    auto it = enteros_.find(clave);
    if (it == enteros_.end()) {
        return false;
    }
    valor = it->second;
    return true;
}

bool AlmacenVirtual::escribirEntero(const char* clave, int32_t valor) {
    textos_.erase(clave);
    enteros_[clave] = valor;
    return guardar();
}

bool AlmacenVirtual::leerTexto(const char* clave, std::string& valor) {
    auto it = textos_.find(clave);
    if (it == textos_.end()) {
        return false;
    }
    valor = it->second;
    return true;
}

bool AlmacenVirtual::escribirTexto(const char* clave, const std::string& valor) {
    enteros_.erase(clave);
    textos_[clave] = valor;
    return guardar();
}

bool AlmacenVirtual::borrar(const char* clave) {
    const bool habia = enteros_.erase(clave) + textos_.erase(clave) > 0;
    if (habia) {
        guardar();
    }
    return habia;
}

// Formato del archivo: {"enteros":{"clave":1},"textos":{"clave":"valor"}}
bool AlmacenVirtual::cargar() {
    if (archivo_.empty()) {
        return true;
    }
    std::ifstream entrada(archivo_);
    if (!entrada) {
        return false;  // Todavía no existe: almacén vacío.
    }
    std::stringstream contenido;
    contenido << entrada.rdbuf();

    JsonDocument doc;
    if (deserializeJson(doc, contenido.str())) {
        return false;
    }
    for (JsonPair par : doc["enteros"].as<JsonObject>()) {
        enteros_[par.key().c_str()] = par.value().as<int32_t>();
    }
    for (JsonPair par : doc["textos"].as<JsonObject>()) {
        textos_[par.key().c_str()] = par.value().as<std::string>();
    }
    return true;
}

bool AlmacenVirtual::guardar() const {
    if (archivo_.empty()) {
        return true;
    }
    JsonDocument doc;
    JsonObject enteros = doc["enteros"].to<JsonObject>();
    for (const auto& par : enteros_) {
        enteros[par.first] = par.second;
    }
    JsonObject textos = doc["textos"].to<JsonObject>();
    for (const auto& par : textos_) {
        textos[par.first] = par.second;
    }
    std::ofstream salida(archivo_, std::ios::trunc);
    if (!salida) {
        return false;
    }
    serializeJsonPretty(doc, salida);
    return static_cast<bool>(salida);
}

// ---- TransporteMemoria ----

size_t TransporteMemoria::leer(uint8_t* destino, size_t max) {
    size_t n = 0;
    while (n < max && !entrada_.empty()) {
        destino[n++] = entrada_.front();
        entrada_.pop_front();
    }
    return n;
}

size_t TransporteMemoria::escribir(const uint8_t* datos, size_t n) {
    salida_.append(reinterpret_cast<const char*>(datos), n);
    return n;
}

void TransporteMemoria::recibir(const std::string& bytes) {
    entrada_.insert(entrada_.end(), bytes.begin(), bytes.end());
}

std::string TransporteMemoria::tomarSalida() {
    std::string salida;
    salida.swap(salida_);
    return salida;
}

}  // namespace hal_virtual
}  // namespace argos
