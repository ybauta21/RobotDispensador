#pragma once
// Núcleo de la lógica del módulo: un único ciclo sin esperas bloqueantes.
// Plan 02: framing NDJSON + CRC, despacho de órdenes, `ping` y evento `modulo.arranque`.
// Plan 03: cola de eventos con `seq`, `eventos.ack` y `eventos.pendientes`.
// La configuración y las secuencias se suman plan a plan.

#include <ArduinoJson.h>
#include <hal.h>

#include <string>

#include "eventos/cola.h"
#include "protocolo/marco.h"
#include "protocolo/salida.h"

namespace argos {

// Opciones fijas hasta que exista la configuración en NVS (plan 04).
struct ConfigNucleo {
    bool crc_obligatorio = false;  // `protocolo_crc` (Prot. §8.1): false por USB en banco
};

class Nucleo {
public:
    static constexpr uint32_t COLA_EVENTOS_MAX = eventos::Cola::CAPACIDAD;  // se informa en `ping`

    explicit Nucleo(hal::Hal& hal, ConfigNucleo config = {});

    // Arranque: lee la dirección del módulo, incrementa `arranque_id` en NVS y emite
    // `modulo.arranque`. Se llama una vez, antes del primer tick.
    void iniciar();
    // Se llama en cada vuelta del ciclo principal. Nunca bloquea.
    void tick();

    uint32_t vueltas() const { return vueltas_; }
    uint32_t arranqueId() const { return arranque_id_; }
    int32_t cajon() const { return cajon_; }
    int32_t adu() const { return adu_; }
    bool rolCajon() const { return rol_cajon_; }
    uint32_t eventosSinAck() const { return static_cast<uint32_t>(cola_.cantidad()); }
#ifdef ARGOS_PRUEBAS
    // Evento `prueba` para probar la cola sin sensores (botón BOOT, simulador). No va en la entrega.
    void eventoPrueba(const char* origen);
#endif
    // Líneas inválidas descartadas en silencio (CRC, JSON, largo, `op` ilegible). Prot. §8.1.
    uint32_t lineasDescartadas() const {
        return lineas_descartadas_ + receptor_.descartadasPorLargo();
    }

private:
    using Manejador = void (Nucleo::*)(JsonObjectConst orden, const char* op);
    struct Orden {
        const char* cmd;
        Manejador manejador;
        bool acepta_cajon_cero;  // `cajon: 0` solo para identificar un módulo nuevo (Prot. §1)
    };

    void procesarLinea(const char* linea, size_t largo);
    const Orden* buscarOrden(const char* cmd) const;

    void ordenPing(JsonObjectConst orden, const char* op);
    void ordenEventosAck(JsonObjectConst orden, const char* op);
    void ordenEventosPendientes(JsonObjectConst orden, const char* op);
#ifdef ARGOS_PRUEBAS
    void ordenEventoPrueba(JsonObjectConst orden, const char* op);
#endif

    // Respuesta con el encabezado común: op, cajon, adu.
    void encabezado(JsonDocument& doc, const char* op) const;
    void responderError(const char* op, const char* motivo, const char* clave = nullptr);
    void enviar(const JsonDocument& doc);
    // Evento con el encabezado común: evento, cajon, adu, seq, t_ms.
    void encabezadoEvento(JsonDocument& doc, const char* evento);
    // Guarda el evento en la cola (con el seq que le dio encabezadoEvento) y lo manda.
    void emitir(const JsonDocument& evento, bool protegido = false);
    // Si hubo desborde, emite `eventos.perdidos` (Prot. §6). Se llama una vez por tick.
    void emitirPerdidos();
    // Reenvía de a poco lo pedido con `eventos.pendientes`, sin llenar la salida.
    void reenviar();

    static const Orden ORDENES[];

    hal::Hal& hal_;
    ConfigNucleo config_;
    protocolo::ReceptorLineas receptor_;
    protocolo::Salida salida_;

    int32_t cajon_ = 1;
    int32_t adu_ = 1;
    bool rol_cajon_ = true;
    uint32_t arranque_id_ = 0;
    eventos::Cola cola_;
    uint32_t seq_ = 0;  // arranca en 1 en cada arranque (modulo.arranque)
    bool reenviando_ = false;
    uint32_t reenvio_desde_seq_ = 0;  // próximo seq a reenviar
    uint32_t vueltas_ = 0;
    uint32_t lineas_descartadas_ = 0;
};

}  // namespace argos
