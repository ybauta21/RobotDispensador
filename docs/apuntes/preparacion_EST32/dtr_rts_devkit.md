# DevKit ESP32: grabación, DTR/RTS y reinicios

Comportamiento medido el 14/12/2026 con la placa de desarrollo (HW-395, ESP32-32D, puente USB **Silicon Labs CP210x**, `VID:PID=10C4:EA60`, COM3 en Windows). Lo pide la spec §4 y el plan 02 §7.

## Botones

| Botón | Otro nombre | Qué hace |
|---|---|---|
| EN | RST, RESET | Reinicia la placa |
| BOOT | IO0 | Solo actúa al arrancar: apretado durante el reinicio, la placa entra en modo de grabación |

## Grabar el firmware

- El reinicio automático a modo de grabación **no funciona** en esta placa: esptool falla con `Wrong boot mode detected (0x13)` o `No more data to read from the serial port`.
- Solución: correr `scripts\flash.bat`, y cuando aparece `Connecting....` mantener apretado **BOOT** hasta que salga `Writing at ...`.
- Al terminar, esptool reinicia la placa por RTS (`Hard resetting via RTS pin`) y arranca el firmware nuevo.
- "Acceso denegado" al grabar = otro programa tiene el puerto abierto (monitor serie o consola). Cerrarlo primero.

## Abrir el puerto: ¿reinicia la placa?

| Cómo se abre | ¿Reinicia? |
|---|---|
| `pio device monitor` con los valores por defecto (DTR y RTS activos) | **Sí**, y queda trabada a mitad del texto del ROM (RTS activo mantiene EN bajo) |
| DTR y RTS en falso antes de abrir (`--rts 0 --dtr 0`, `TransporteSerie` de la Raspi, la consola) | **No** |

- `platformio.ini` fija `monitor_rts = 0` y `monitor_dtr = 0`: el monitor de VS Code ya no reinicia la placa.
- Con la consola (plan 02): al abrir el puerto llega la respuesta al `ping` con `encendido_ms` de varios segundos y sin `modulo.arranque`, es decir, la placa no se reinició.

## Qué se ve al reiniciar

- **EN:** primero el texto del ROM (`ets Jul 29 2019 ...`, `rst:0x1 (POWERON_RESET)`, `entry 0x...`), que la consola descarta como basura, y unos 200 ms después `modulo.arranque` con `causa: encendido` y `arranque_id` + 1. El ESP32 clásico no distingue EN de un encendido (Prot. §6).
- **Desenchufar y enchufar el USB:** la placa arranca en ~0,7 s, antes de que Windows vuelva a crear COM3 y la consola reabra el puerto. Por eso `modulo.arranque` se pierde; el reinicio se ve en el `arranque_id` + 1 del `ping`. La cola de eventos del plan 03 lo resuelve.
