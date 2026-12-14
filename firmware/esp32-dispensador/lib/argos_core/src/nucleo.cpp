#include "nucleo.h"

#include <cstring>

#include "version.h"

namespace argos {

namespace {

constexpr size_t OP_MAX = 32;              // largo máximo de `op` (Prot. §1)
constexpr size_t BYTES_POR_TICK = 512;     // límite de lectura por vuelta, para no frenar el ciclo
constexpr int32_t CAJON_IDENTIFICACION = 0;

const char* textoCausa(hal::CausaArranque causa) {
    switch (causa) {
        case hal::CausaArranque::watchdog:
            return "watchdog";
        case hal::CausaArranque::caida_tension:
            return "caida_tension";
        case hal::CausaArranque::reinicio_externo:
            return "reinicio_externo";
        case hal::CausaArranque::encendido:
        default:
            return "encendido";
    }
}

}  // namespace

// Tabla de órdenes: cmd → manejador. Se suman órdenes plan a plan.
const Nucleo::Orden Nucleo::ORDENES[] = {
    {"ping", &Nucleo::ordenPing, true},
};

Nucleo::Nucleo(hal::Hal& hal, ConfigNucleo config)
    : hal_(hal), config_(config), salida_(hal.transporte) {}

void Nucleo::iniciar() {
    // Dirección del módulo (decisión 004). Hasta el plan 04 no se escribe por protocolo:
    // la fija el simulador por argumentos o queda el valor por defecto (cajón 1, ADU 1).
    int32_t valor = 0;
    if (hal_.almacen.leerEntero("cajon", valor)) cajon_ = valor;
    if (hal_.almacen.leerEntero("adu", valor)) adu_ = valor;
    rol_cajon_ = hal_.almacen.leerEntero("rol_cajon", valor) ? valor != 0 : adu_ == 1;

    int32_t anterior = 0;
    hal_.almacen.leerEntero("arranque_id", anterior);
    arranque_id_ = static_cast<uint32_t>(anterior) + 1;
    hal_.almacen.escribirEntero("arranque_id", static_cast<int32_t>(arranque_id_));

    JsonDocument evento;
    encabezadoEvento(evento, "modulo.arranque");
    evento["version"] = ARGOS_FW_VERSION;
    evento["causa"] = textoCausa(hal_.sistema.causaArranque());
    evento["arranque_id"] = arranque_id_;
    enviar(evento);
}

void Nucleo::tick() {
    ++vueltas_;

    uint8_t bloque[64];
    size_t leidos_total = 0;
    while (leidos_total < BYTES_POR_TICK && hal_.transporte.disponibles() > 0) {
        const size_t leidos = hal_.transporte.leer(bloque, sizeof(bloque));
        if (leidos == 0) {
            break;
        }
        leidos_total += leidos;
        for (size_t i = 0; i < leidos; ++i) {
            if (receptor_.agregar(bloque[i])) {
                procesarLinea(receptor_.linea(), receptor_.largo());
            }
        }
    }

    salida_.vaciar();
}

void Nucleo::procesarLinea(const char* linea, size_t largo) {
    if (largo == 0) {
        return;  // Línea vacía: no es un mensaje ni cuenta como error.
    }
    size_t largo_json = 0;
    if (!protocolo::verificarMarco(linea, largo, config_.crc_obligatorio, largo_json)) {
        ++lineas_descartadas_;
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, linea, largo_json) || !doc.is<JsonObjectConst>()) {
        ++lineas_descartadas_;
        return;
    }
    JsonObjectConst orden = doc.as<JsonObjectConst>();

    // Sin un `op` válido no hay a quién responder: se descarta en silencio (Prot. §8.1).
    const char* op = orden["op"].as<const char*>();
    if (op == nullptr || op[0] == '\0' || std::strlen(op) > OP_MAX) {
        ++lineas_descartadas_;
        return;
    }

    if (!orden["cajon"].is<int32_t>()) {
        responderError(op, "parametro_invalido", "cajon");
        return;
    }
    const int32_t cajon = orden["cajon"].as<int32_t>();
    if (cajon != cajon_ && cajon != CAJON_IDENTIFICACION) {
        return;  // Mensaje para otro cajón: se ignora (Prot. §1).
    }

    const char* cmd = orden["cmd"].as<const char*>();
    if (cmd == nullptr) {
        responderError(op, "parametro_invalido", "cmd");
        return;
    }
    const Orden* entrada = buscarOrden(cmd);
    if (entrada == nullptr) {
        responderError(op, "orden_desconocida");
        return;
    }
    if (cajon == CAJON_IDENTIFICACION && !entrada->acepta_cajon_cero) {
        responderError(op, "parametro_invalido", "cajon");
        return;
    }
    (this->*(entrada->manejador))(orden, op);
}

const Nucleo::Orden* Nucleo::buscarOrden(const char* cmd) const {
    for (const Orden& orden : ORDENES) {
        if (std::strcmp(orden.cmd, cmd) == 0) {
            return &orden;
        }
    }
    return nullptr;
}

void Nucleo::ordenPing(JsonObjectConst, const char* op) {
    JsonDocument respuesta;
    encabezado(respuesta, op);
    respuesta["rol_cajon"] = rol_cajon_;
    respuesta["estado"] = "ok";
    respuesta["protocolo"] = ARGOS_PROTOCOLO_VERSION;
    respuesta["fw"] = ARGOS_FW_VERSION;
    respuesta["compilado"] = ARGOS_COMPILADO;
    respuesta["encendido_ms"] = hal_.reloj.ms();
    respuesta["arranque_id"] = arranque_id_;
    respuesta["eventos_sin_ack"] = 0;  // la cola de eventos llega en el plan 03
    respuesta["cola_max"] = COLA_EVENTOS_MAX;
    enviar(respuesta);
}

void Nucleo::encabezado(JsonDocument& doc, const char* op) const {
    doc["op"] = op;
    doc["cajon"] = cajon_;
    doc["adu"] = adu_;
}

void Nucleo::responderError(const char* op, const char* motivo, const char* clave) {
    JsonDocument respuesta;
    encabezado(respuesta, op);
    respuesta["estado"] = "error";
    respuesta["motivo"] = motivo;
    if (clave != nullptr) {
        respuesta["clave"] = clave;
    }
    enviar(respuesta);
}

void Nucleo::encabezadoEvento(JsonDocument& doc, const char* evento) {
    doc["evento"] = evento;
    doc["cajon"] = cajon_;
    doc["adu"] = adu_;
    doc["seq"] = ++seq_;
    doc["t_ms"] = hal_.reloj.ms();
}

void Nucleo::enviar(const JsonDocument& doc) {
    std::string json;
    serializeJson(doc, json);
    salida_.enviar(json);
}

}  // namespace argos
