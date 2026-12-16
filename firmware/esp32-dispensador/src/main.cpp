// Punto de entrada del firmware en la placa.
// setup(): radios apagadas, watchdog, HAL y núcleo. loop(): un tick del núcleo, sin bloquear.
// Ningún texto propio sale por el puerto serie: es solo del protocolo (§4).
#include <Arduino.h>
#include <esp_bt.h>
#include <esp_log.h>
#include <esp_task_wdt.h>
#include <esp_wifi.h>

#include <nucleo.h>

#include "hal_esp32/hal_esp32.h"
#include "version.h"

namespace {

constexpr uint32_t WATCHDOG_MS = 1000;      // ciclo principal colgado más de 1 s → reinicio (§9.3)
constexpr uint32_t SERIE_BAUDIOS = 115200;  // §4
constexpr size_t SERIE_BUFFER = 4096;       // RX y TX, para no perder bytes con el ciclo ocupado (Prot. §8.4)

argos::hal_esp32::RelojEsp32 reloj;
argos::hal_esp32::TransporteUart transporte(Serial);
argos::hal_esp32::AlmacenNvs almacen;
argos::hal_esp32::SistemaEsp32 sistema;
argos::hal::Hal hal{reloj, transporte, almacen, sistema};
argos::Nucleo nucleo(hal);

// WiFi y BT no se inicializan nunca (§9.10). Se detienen igual por si algo los arrancó;
// si no estaban iniciados, estas llamadas devuelven error y no hacen nada.
void apagarRadios() {
    esp_wifi_stop();
    esp_bt_controller_disable();
}

// Watchdog de tareas sobre el ciclo principal. El brownout queda activo por la configuración
// del framework (CONFIG_ESP_BROWNOUT_DET).
void iniciarWatchdog() {
    esp_task_wdt_config_t config = {};
    config.timeout_ms = WATCHDOG_MS;
    config.idle_core_mask = 0;
    config.trigger_panic = true;
    if (esp_task_wdt_reconfigure(&config) != ESP_OK) {
        esp_task_wdt_init(&config);
    }
    esp_task_wdt_add(nullptr);  // setup() y loop() corren en la misma tarea
}

#ifdef ARGOS_PRUEBAS
// Botón BOOT del DevKit (GPIO 0, a masa al pulsar): un evento `prueba` por pulsación, para probar
// la cola de eventos sin sensores (plan 03). Solo con -DARGOS_PRUEBAS: no va en la entrega.
constexpr uint8_t PIN_BOOT = 0;
constexpr uint32_t ANTIRREBOTE_MS = 50;

void atenderBotonBoot() {
    static bool estable_pulsado = false;
    static bool ultimo_leido = false;
    static uint32_t desde_ms = 0;
    const bool pulsado = digitalRead(PIN_BOOT) == LOW;
    const uint32_t ahora = millis();
    if (pulsado != ultimo_leido) {
        ultimo_leido = pulsado;
        desde_ms = ahora;
    } else if (pulsado != estable_pulsado && ahora - desde_ms >= ANTIRREBOTE_MS) {
        estable_pulsado = pulsado;
        if (pulsado) {
            nucleo.eventoPrueba("boton");
        }
    }
}
#endif

}  // namespace

void setup() {
    // El framework imprime sus propios mensajes por el mismo UART (por ejemplo, task_wdt cuando
    // el watchdog no estaba iniciado). Se silencian todos: el puerto es solo del protocolo (§4).
    esp_log_level_set("*", ESP_LOG_NONE);
    apagarRadios();
    iniciarWatchdog();
    Serial.setRxBufferSize(SERIE_BUFFER);  // antes de begin()
    Serial.setTxBufferSize(SERIE_BUFFER);
    Serial.begin(SERIE_BAUDIOS);
    almacen.iniciar();
    nucleo.iniciar();  // sube arranque_id y emite modulo.arranque
#ifdef ARGOS_PRUEBAS
    pinMode(PIN_BOOT, INPUT_PULLUP);
#endif
}

void loop() {
#ifdef ARGOS_PRUEBAS
    atenderBotonBoot();
#endif
    nucleo.tick();
    esp_task_wdt_reset();
}
