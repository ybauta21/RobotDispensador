# Protocolo Raspi ↔ ESP32

Contrato entre los dos programas. **Cualquier cambio se hace acá primero**, y después en el firmware y en la Raspi.

## Formato
- JSON, un mensaje por línea (`\n`), 115200 baudios.
- Toda petición lleva `id`, y la respuesta devuelve el mismo `id`.
- Respuesta: `status` = `ok` | `error`. Si es error, también `code`.

## Comandos (borrador)

| cmd | Parámetros | Respuesta ok | Descripción |
|---|---|---|---|
| `version` | — | `fw`, `board_id` | Versión de firmware e identificador de la placa |
| `ping` | — | — | Verificar que la placa responde |
| `motor_home` | — | — | Llevar el mecanismo a la posición de inicio |
| `motor_to` | `pos` | — | Mover hasta el final de carrera `pos` |
| `solenoid` | `ms` | — | Activar el solenoide `ms` milisegundos (con tope máximo) |
| `relay` | `ch`, `on` | — | Activar o desactivar un canal de relé |
| `read_weight` | — | `grams` | Leer la celda de carga |
| `read_sensors` | — | `limits`, `ir` | Estado de finales de carrera y sensores IR |
| `tare` | — | — | Poner la balanza en cero |

## Códigos de error (borrador)
`UNKNOWN_CMD`, `BAD_PARAMS`, `BUSY`, `LIMIT_TIMEOUT`, `SENSOR_FAIL`, `SAFETY_STOP`

Ver ejemplos en `ejemplos/`.
