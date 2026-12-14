# RobotDispensador — Especificación del firmware ESP32 (v0.1)

Dec 6, 2026 · @Yunior

## Objetivo y alcance

El firmware convierte cada placa ESP32 en un controlador de dispositivo: ejecuta pasos físicos atómicos (abrir, cerrar, pesar, detectar) de forma segura y los expone por un protocolo de comandos. **El ESP32 sabe cómo mover el hardware; la Raspberry Pi decide qué hacer y cuándo.**

| Responsabilidad | Dónde vive |
| --- | --- |
| Reglas de negocio (a quién, cuándo, qué medicamento) | Aplicación que invoca la API de la Raspi |
| Secuencias de operación (p. ej. "dispensar gaveta 1") y cálculo de unidades retiradas | Raspi |
| Mapeo gaveta → placa → canales | Raspi (configuración) y ESP32 (perfil de hardware recibido en `SET_CONFIG`) |
| Control de motores, fines de carrera, lectura de balanza, infrarrojo, debounce | ESP32 |
| Seguridad local (timeouts, obstrucción, estado seguro ante pérdida de conexión) | ESP32 |

Stack: C++ sobre Arduino (PlatformIO). Placa de referencia: ESP32-WROOM-32 DevKit, con USB-serie en UART0.

Esta versión 0.1 define el protocolo, la configuración y los comandos base; las operaciones de hardware quedan abiertas hasta tener la especificación de la placa.

## Arquitectura

El firmware recibe comandos por USB o por TCP y los entrega a un único procesador de comandos; el transporte no cambia el protocolo ni las acciones.

&#91;embedded content: arquitectura del firmware · 2 transportes, 1 procesador\]

Cada respuesta vuelve por el mismo canal por el que llegó el comando. El USB es el canal principal y el único que puede configurar la placa; el TCP es opcional, queda deshabilitado por defecto y se activa desde `SET_CONFIG`.

Modos de operación:

- **Solo USB** (por defecto): la Raspi o una PC con Windows (p. ej. COM3) envían comandos por el cable.
- **USB + TCP**: la placa además se conecta a una de las redes WiFi configuradas, se anuncia por mDNS (`<hostname>.local`) y acepta un cliente TCP autenticado.

## Protocolo

Mensajes JSON de una línea terminados en `\n` (UTF-8, máximo 1024 bytes), idénticos por USB y por TCP. Hay tres tipos: request, respuesta y evento.

**Request** (host → ESP32): `id` entero que el host elige y no repite mientras el request esté pendiente.

```json
{"id": 42, "cmd": "OPEN", "args": {"drawer": "g1"}}
```

**Respuesta** (ESP32 → host): siempre una por request, con el mismo `id`, en menos de 200 ms. Las acciones largas responden `ack` al aceptarse y terminan con un evento.

```json
{"id": 42, "ok": true, "data": {"accepted": true}}
{"id": 43, "ok": false, "err": {"code": "BUSY", "msg": "g1 en movimiento"}}
```

**Evento** (ESP32 → host, sin request): campo `evt`; si cierra una acción, incluye el `id` que la inició.

```json
{"evt": "done", "id": 42, "data": {"elapsed_ms": 1240}}
```

Reglas:

- El host descarta toda línea que no sea JSON válido (mensajes del ROM y bootloader al arrancar) y no envía comandos hasta recibir el evento `ready`.
- El firmware no imprime nada por `Serial` fuera del protocolo; los logs salen como evento `log`. Compilación con `-DCORE_DEBUG_LEVEL=0`.
- USB: 115200 8N1. El host abre el puerto con DTR y RTS en falso para no resetear la placa. Es el canal de confianza: no requiere autenticación.
- TCP: puerto configurable (por defecto 3333), un cliente a la vez. Es un canal no confiable: al conectarse, la placa envía el evento `hello` con un nonce aleatorio y el cliente debe responder `AUTH` con HMAC-SHA256(key, nonce) antes de cualquier otro comando.

### Códigos de error

| Código | Significado |
| --- | --- |
| `BAD_REQUEST` | JSON inválido, falta `id` o `cmd`, o argumentos con tipo incorrecto |
| `UNKNOWN_CMD` | Comando no soportado por esta versión de firmware |
| `NOT_CONFIGURED` | La placa no tiene configuración válida; solo acepta comandos de configuración y diagnóstico |
| `NOT_ALLOWED` | Comando no permitido por este canal (p. ej. `SET_CONFIG` por TCP) o sin `AUTH` |
| `BUSY` | El recurso ya está ejecutando una acción |
| `UNKNOWN_CHANNEL` | El canal o la gaveta no existen en la configuración |
| `TIMEOUT` | La acción superó su tiempo máximo |
| `OBSTRUCTION` | Se detectó obstrucción durante el movimiento |
| `SENSOR_FAULT` | Lectura imposible o fuera de rango (balanza, IR, fin de carrera) |
| `FAULT` | La placa está en estado de falla; requiere `CLEAR_FAULT` |

## Configuración: SET\_CONFIG

Una placa recién flasheada arranca en estado `UNCONFIGURED` y solo opera después de recibir `SET_CONFIG` **por USB**. La configuración se valida completa, se guarda en NVS y sobrevive a reinicios, cortes de luz y actualizaciones de firmware (salvo `erase_flash`).

```json
{
  "id": 1,
  "cmd": "SET_CONFIG",
  "args": {
    "schema": 1,
    "device": { "name": "estante-a-placa-1" },
    "comms": {
      "usb": { "baud": 115200 },
      "tcp": { "enabled": false, "port": 3333, "key": "<secreto de 32 bytes en base64>" },
      "wifi": {
        "networks": [
          { "ssid": "RedCliente", "pass": "<clave>" },
          { "ssid": "RedTaller", "pass": "<clave>" }
        ],
        "hostname": "dispensador-a1",
        "static_ip": null
      }
    },
    "safety": { "heartbeat_timeout_ms": 5000, "max_action_ms": 10000 },
    "hardware": {
      "drawers": [
        { "id": "g1", "motor": { "pin_a": 25, "pin_b": 26 },
          "endstop_open": 34, "endstop_closed": 35, "ir": 32, "scale": "b1",
          "open_timeout_ms": 4000, "close_timeout_ms": 4000 }
      ],
      "scales": [
        { "id": "b1", "type": "hx711", "dout": 16, "sck": 17 }
      ]
    }
  }
}
```

Los pines del ejemplo son ilustrativos; el bloque `hardware` se cerrará cuando exista la especificación de la placa.

| Bloque | Contenido | Notas |
| --- | --- | --- |
| `schema` | Versión del formato de configuración | El firmware rechaza versiones que no conoce con `BAD_REQUEST` |
| `device` | Nombre lógico de la placa | Se devuelve en `INFO` y se usa como hostname mDNS si no se indica otro |
| `comms.tcp` | Habilitación del canal TCP, puerto y clave HMAC | Deshabilitado por defecto; la clave es única por placa y nunca se devuelve |
| `comms.wifi` | Lista de redes (`WiFiMulti`), hostname, IP fija opcional | Se conecta a la mejor red disponible y reconecta solo |
| `safety` | Timeout del heartbeat y tiempo máximo por acción | Ver sección de seguridad |
| `hardware` | Gavetas, balanzas y sus pines | Mapeo canal lógico → GPIO; la Raspi solo usa los ids (`g1`, `b1`) |

Comportamiento:

1. Valida todo el documento; si algo falla responde `BAD_REQUEST` con el campo en `err.msg` y no cambia nada.
2. Guarda en NVS junto con un hash de la configuración.
3. Responde `ok` con el hash y reinicia la placa; al volver emite `ready` con ese hash, para que la Raspi verifique que aplicó lo enviado.
4. Por TCP, `SET_CONFIG` y `RESET_CONFIG` responden `NOT_ALLOWED`.

La calibración de balanzas no va en `SET_CONFIG`: la generan `TARE` y `CALIBRATE` en la placa y se guarda aparte en NVS, para que reenviar la configuración no la pierda.

## Catálogo de comandos v0.1

La versión 0.1 cubre sistema, configuración y diagnóstico; las operaciones de gaveta y balanza son una propuesta inicial a confirmar con el hardware. Canal: USB = solo cable; Ambos = USB o TCP autenticado.

### Sistema y configuración

| Comando | Canal | Args | Respuesta `data` |
| --- | --- | --- | --- |
| `PING` | Ambos | — | `{}`; también cuenta como heartbeat |
| `INFO` | Ambos | — | `chip_id`, `fw_version`, `board`, `device.name`, `config_hash`, `reset_reason` |
| `STATUS` | Ambos | — | `state`, estado por gaveta, `uptime_ms`, `wifi` resumido |
| `SET_CONFIG` | USB | configuración completa | `config_hash`; luego reinicia |
| `GET_CONFIG` | Ambos | — | configuración vigente sin `pass` ni `key` |
| `RESET_CONFIG` | USB | — | borra configuración y vuelve a `UNCONFIGURED` |
| `AUTH` | TCP | `mac = HMAC-SHA256(key, nonce)` | `{}`; obligatorio por TCP antes de cualquier otro comando; 5 fallos seguidos cierran la conexión y bloquean nuevos intentos 60 s |
| `WIFI_STATUS` | Ambos | — | `connected`, `ssid`, `ip`, `rssi` |
| `REBOOT` | USB | — | `{}`; reinicia tras responder |
| `CLEAR_FAULT` | USB | — | sale de `FAULT` si la causa desapareció |
| `SET_LOG_LEVEL` | Ambos | `level`: `off`, `error`, `warn`, `info`, `debug` | `{}` |

### Operaciones de hardware (propuesta)

| Comando | Args | Respuesta | Fin |
| --- | --- | --- | --- |
| `OPEN` | `drawer` | `accepted` | evento `done` o `error` (`TIMEOUT`, `OBSTRUCTION`) |
| `CLOSE` | `drawer` | `accepted` | evento `done` o `error`; ante obstrucción frena y reabre |
| `STOP` | `drawer` o ninguno (todas) | detiene motores de inmediato | — |
| `WEIGH` | `scale`, `samples` opcional | `accepted` | evento `weight` con `grams` y `stable` |
| `TARE` | `scale` | `accepted` | evento `done`; guarda el offset en NVS |
| `CALIBRATE` | `scale`, `known_grams` | `accepted` | evento `done` con el factor; guarda en NVS |
| `READ_IR` | `drawer` | `blocked` (true/false) | — |
| `READ_INPUTS` | `drawer` | estado de fines de carrera e IR | — |

Las acciones que mueven hardware rechazan con `BUSY` si la misma gaveta ya está en acción. Gavetas distintas pueden moverse en paralelo, salvo que `hardware` declare un recurso compartido (pendiente).

## Eventos asíncronos

Los eventos se envían por el canal que inició la acción; los de sistema (`ready`, `fault`, `wifi`) salen por USB y por el cliente TCP autenticado, si lo hay.

| Evento | Cuándo | `data` |
| --- | --- | --- |
| `ready` | Al terminar el arranque | `fw_version`, `config_hash` (o `null`), `state`, `reset_reason` |
| `hello` | Al aceptar una conexión TCP (solo por ese canal) | `nonce` aleatorio de 16 bytes, `fw_version` |
| `done` | Una acción terminó bien | `id` del request, `elapsed_ms`, datos propios de la acción |
| `error` | Una acción terminó mal | `id` del request, `code`, `msg` |
| `weight` | Resultado de `WEIGH` | `id`, `scale`, `grams`, `stable` |
| `input` | Cambió un IR o fin de carrera (con debounce) | `drawer`, `input`, `value` |
| `wifi` | Conectó, se desconectó o cambió de red | `status`, `ssid`, `ip`, `rssi` |
| `fault` | Entró en estado `FAULT` | `code`, `msg` |
| `log` | Mensaje de diagnóstico según `SET_LOG_LEVEL` | `level`, `msg` |

## Seguridad, watchdog y estados

Ante cualquier pérdida de control, la placa detiene los motores y queda en estado seguro sin esperar a la Raspi.

| Estado | Significado | Comandos aceptados |
| --- | --- | --- |
| `UNCONFIGURED` | Sin configuración válida en NVS | Sistema y configuración; el resto responde `NOT_CONFIGURED` |
| `IDLE` | Configurada, sin acciones en curso | Todos |
| `BUSY` | Al menos una acción en curso | Todos; la misma gaveta responde `BUSY` |
| `FAULT` | Falla que impide operar (sensor, timeout repetido, watchdog) | Sistema, diagnóstico y `CLEAR_FAULT` |

Mecanismos:

- **Heartbeat:** si no llega ningún mensaje en `heartbeat_timeout_ms` (5 s por defecto), detiene todos los motores. Una acción cortada así termina con evento `error` y código `TIMEOUT`.
- **Tiempo máximo por acción:** ninguna acción supera `max_action_ms` ni el timeout propio de la gaveta.
- **Obstrucción al cerrar:** frena, reabre y reporta `OBSTRUCTION`. El método de detección (corriente, tiempo, sensor) depende del hardware.
- **Watchdog de hardware** del ESP32 activo; si dispara, el siguiente `ready` informa `reset_reason`.
- **Arranque seguro:** al encender, motores apagados hasta que la placa esté en `IDLE`.
- **WiFi no bloqueante:** si no hay red, la placa sigue operando por USB.

### Modelo de confianza

El USB es un canal de confianza porque solo es accesible dentro del gabinete, conectado a la Raspi; el TCP es un canal no confiable. La protección principal frente a ataques remotos está en la Raspi, no en el firmware.

| Vía de ataque | Protección |
| --- | --- |
| Acceso físico a placas y cables | Gabinete con cerradura; opcionalmente sensor de apertura que genere una alarma |
| Red → ESP32 por TCP | TCP apagado por defecto; `AUTH` con desafío HMAC-SHA256 y nonce por conexión (el secreto nunca viaja); clave única por placa; comparación en tiempo constante; bloqueo tras 5 fallos; sin comandos de configuración |
| Red → Raspi | Responsabilidad de la Raspi: autenticación en la API, firewall, SSH solo con clave o deshabilitado, sistema actualizado, mínimos servicios expuestos |
| Regrabar el firmware de la placa | Requiere acceso físico; Secure Boot y Flash Encryption solo si el riesgo físico lo justifica |

- Las contraseñas WiFi y la clave HMAC nunca se devuelven ni se escriben en logs.
- Aun con la Raspi comprometida, el firmware mantiene los límites físicos (timeouts, obstrucción, una acción por gaveta): no se puede dañar el hardware ni lastimar a alguien, aunque sí abrir gavetas. La protección del contenido depende de la Raspi y del gabinete.

## Pendientes y decisiones abiertas

- [ ] Especificación de la placa: tipo de motor y driver, fines de carrera, sensor IR, celda de carga y pines definitivos.
- [ ] Método de detección de obstrucción al cerrar.
- [ ] Recursos compartidos entre gavetas (una balanza para varias, un driver para varios motores) y cómo se declaran en `hardware`.
- [ ] Lista final de operaciones de hardware y sus eventos.
- [ ] Actualización de firmware: por USB desde la Raspi con `esptool` comparando `fw_version`; definir si se habilita OTA por WiFi.
- [ ] Si el canal TCP queda solo para desarrollo y mantenimiento o también para producción.
- [ ] Política de reintentos y límite de tamaño de la configuración en NVS.
- [ ] Documento de seguridad de la Raspi (API, red, SSH, actualizaciones).
- [ ] Gabinete: cerradura y si se agrega sensor de apertura.
- [ ] Decidir si se activan Secure Boot y Flash Encryption en producción (eFuses irreversibles; verificar revisión del chip). Si se activan, la actualización por `esptool` deja de servir y hace falta un comando `UPDATE` con imagen firmada.
