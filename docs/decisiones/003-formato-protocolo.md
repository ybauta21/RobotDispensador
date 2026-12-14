# 003. Formato y confiabilidad del protocolo controlador ↔ módulo

**Estado:** propuesta (12/12/2026). Pendiente de acordar con Synexia: CRC (C4) y política de reintentos.

## Decisión

**1. Framing NDJSON:** un JSON por línea, UTF-8, terminado en `\n`. Es lo que pide la spec v1.5 §4, y se mantiene por mérito propio, no solo por contrato.

**2. Integridad: CRC-16 como sufijo de línea**, estilo NMEA:
```
{"op":"a1","cmd":"ping","cajon":1}*39FB\n
```
- `*` seguido de 4 dígitos hexadecimales en mayúscula.
- El CRC se calcula con CRC-16/CCITT-FALSE (polinomio 0x1021, valor inicial 0xFFFF) sobre los bytes que van antes del `*`.
- Va como sufijo y no como campo `crc` dentro del JSON, para no tener que re-serializar sin ese campo al verificar.
- Si una línea tiene el CRC mal, le falta el CRC estando activo o no es JSON válido, **se descarta en silencio**. Equivale a un NACK implícito.
- `protocolo_crc` es un parámetro: con `false` el CRC es opcional, para depurar con un terminal a mano; con `true` es obligatorio. En RS-485 va siempre en `true`.

**3. Esquema:** un JSON Schema por orden, respuesta y evento, publicado con el anexo del hito 1. Lo usan las pruebas de contrato del firmware, el simulador y la app. Lo desconocido se ignora, así los campos nuevos no rompen a nadie.

**4. Versión del protocolo:** `ping` informa `protocolo` (por ejemplo `"0.2"`). Si la versión mayor no coincide, el controlador no opera ese módulo.

**5. Largo máximo de línea:** 2048 bytes. Si el buffer se llena sin recibir `\n`, se vacía y se resincroniza en el `\n` siguiente.

**6. Confiabilidad de punta a punta** (detalle en `Argos_Protocolo_Detallado_v0.2` §8), sin ACK/NAK por trama:

| Mecanismo | Equivale en TCP a |
|---|---|
| `op` único e idempotente (§9.1): reenviar el mismo `op` nunca repite la acción | Número de secuencia del emisor, con idempotencia |
| Respuesta inmediata `aceptada`/`error` | ACK de cada orden |
| Timeout de respuesta + reenvío con el mismo `op` | Retransmisión por timeout |
| `seq` en todo evento + `eventos.ack{hasta_seq}` | ACK acumulativo |
| Hueco en `seq` → `eventos.pendientes` | NACK / retransmisión selectiva pedida por el receptor |
| Duplicados descartados por (`arranque_id`, `seq`) | Descarte de segmentos repetidos |

## Motivo

- **NDJSON:**
  - El volumen es bajo: unos 50 mensajes/s de capacidad a 115200 baudios contra unos pocos por segundo de uso real.
  - Se lee a ojo en banco y en los logs de auditoría.
  - La integración en Python es directa para el equipo de la app.
  - Funciona igual por TCP en el simulador, permite agregar campos sin romper compatibilidad y se resincroniza fácil tras basura (por ejemplo, el texto del ROM al arrancar).
- **Confiabilidad de punta a punta:**
  - Un ACK de enlace dice "la trama llegó", no "la orden se ejecutó una sola vez" ni "el controlador guardó el evento".
  - Ante un reinicio de cualquiera de los extremos se pierde el estado del enlace y hacen falta `op` y `seq` igual.
  - Con mensajes asíncronos, un NAK genérico no sirve: no se sabe a qué `op` correspondía la línea corrupta.
  - El USB ya tiene CRC y retransmisión propios. El tramo débil es la UART entre el chip puente y el ESP32, y se cubre con buffers bien dimensionados más el CRC.
- **CRC:** casi no hace falta por USB, pero es imprescindible en RS-485, con cable largo y motores cerca. Se incorpora desde ahora para no cambiar el formato después.

## Alternativas consideradas

- **Binario (Protobuf con nanopb, MessagePack) + COBS:** más compacto, pero ilegible, con esquemas compilados en los dos lados y más fricción para el otro equipo. Si algún día hace falta comprimir, la salida es **CBOR + COBS**: mismo modelo de datos que JSON, cambio solo en la capa de serialización.
- **JSON-RPC 2.0:** muy parecido (`op` ≈ `id`, eventos ≈ notificaciones). No cubre la respuesta en dos tiempos ni la cola con `ack`, y la spec ya fija los nombres. Se toma como referencia conceptual.
- **ACK/NAK por trama (STX/ETX/LRC, estilo POS):** redundante por USB, por lo explicado arriba. En RS-485, la consulta maestro/esclavo con reintentos ya da el mismo resultado (parada y espera).
- **TCP real sobre serie (PPP/SLIP + lwIP):** una pila TCP/IP entera para un enlace punto a punto. Igual pierde la conexión en un reinicio, no sirve para un bus multipunto y complica la depuración.
- **Modbus RTU para RS-485:** sin eventos, todo por registros. Fuerza el modelo de órdenes de alto nivel.

## Consecuencias

- Firmware, simulador y app implementan el CRC, la validación y la política de reintentos de `Argos_Protocolo_Detallado_v0.2` §8.
- Cambiar la codificación más adelante toca solo los módulos `transporte` y `protocolo` (diseño v0.2).
