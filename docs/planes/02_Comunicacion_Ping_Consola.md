# 02. Comunicación, ping y consola

## 1. Objetivo

El canal controlador ↔ módulo funcionando con el formato de la decisión 003: NDJSON, CRC-16, cruce por `op` y reintentos.

**Al terminar:**
- La consola (en PC o Raspi) habla con la placa real y con el simulador.
- `ping` funciona.
- El módulo anuncia su arranque.
- Los errores de formato se manejan sin colgarse.

## 2. Dependencias y referencias

- **Depende de:** 01
- **Hardware:** solo ESP32 por USB.
- **Referencias:**
  - Spec: §4, §5 (`ping`), §6 (`modulo.arranque`), §9.10
  - Protocolo detallado: §1, §2.1, §8.1, §8.2
  - Decisión 003

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `ping` |
| Eventos | `modulo.arranque` (`version`, `causa`, `arranque_id`). En este plan sale sin cola: la cola llega en el plan 03 |
| Motivos | `orden_desconocida`, `parametro_invalido` |
| Parámetros | `cajon` (fijo en 1 hasta el plan 04), `protocolo_crc` (fijo en `false` hasta el plan 04) |

## 4. Tareas

### Firmware: lógica (`argos_core/protocolo`)
- [x] Buffer de línea de 2048 bytes. Si se llena sin `\n`, se vacía y se resincroniza en el `\n` siguiente.
- [x] Sufijo CRC: separar `*XXXX` y verificar CRC-16/CCITT-FALSE. Con `protocolo_crc = false`, se aceptan líneas sin sufijo.
- [x] Parseo con ArduinoJson.
  - Línea inválida: descartar en silencio y contar en `lineas_descartadas`.
  - Validar `op` (texto de 1 a 32 caracteres), `cmd` y `cajon`.
  - Un mensaje para otro cajón se ignora.
- [x] Despachador: tabla `cmd → manejador`. Sin entrada → `error` + `orden_desconocida`.
- [x] Armado de respuestas: `op`, `cajon`, `estado`, y CRC siempre al emitir.
- [x] Cola de salida con **un único escritor**. Escribe solo lo que entra en el buffer TX, sin bloquear (Prot. §8.4).
- [x] `arranque_id`: contador en NVS que se incrementa en cada arranque.
- [x] Causa del reinicio desde el HAL `Sistema` (plan 01): `encendido`, `watchdog`, `caida_tension` o `reinicio_externo`. En el ESP32 clásico el botón EN da `ESP_RST_POWERON`, igual que un corte de alimentación: los dos se informan como `encendido` (Prot. §6). `reinicio_externo` queda para `ESP_RST_SW`.
- [x] `ping`: devuelve `protocolo`, `fw`, `compilado`, `encendido_ms`, `arranque_id`, `eventos_sin_ack` (0 hasta el plan 03) y `cola_max`.

### Firmware: driver
- [x] `TransporteUart`: `Serial.setRxBufferSize(4096)` y `setTxBufferSize(4096)` antes de `begin(115200)`.
- [x] Ningún `Serial.print` de depuración. Si hace falta depurar, por `Serial2` o con el macro `ARGOS_LOG` apagado en la versión de entrega.

### Simulador
- [x] `TransporteTcp`: servidor TCP de un solo cliente, que acepta reconexiones. Un puerto por módulo (por ADU).
- [x] Opción `--crc-obligatorio`.

### Raspi (`placas/`)
- [x] `ndjson.py`: codificar y decodificar líneas, con CRC-16/CCITT-FALSE. Vector de prueba: `{"op":"a1","cmd":"ping","cajon":1}` → `39FB`.
- [x] `transporte.py`:
  - `TransporteSerie` (pyserial, 115200, `dsrdtr=False`, `rtscts=False`, DTR/RTS en falso antes de abrir).
  - `TransporteTcp`.
- [x] `cliente.py`:
  - Tarea lectora única (asyncio).
  - Clasifica cada línea en evento, respuesta (por `op`) o basura (descartada, con log en DEBUG).
  - `enviar(cmd, **params)` genera el `op` (por ejemplo `uuid4().hex[:12]`), espera 500 ms y reintenta 3 veces con el mismo `op`.
  - Escritor con lock.
- [x] `modelos/`: `Orden`, `Respuesta` y `Evento` con pydantic. Campos extra permitidos.
- [x] Consola (`consola/`):
  - Conexión `--serie <puerto>` o `--tcp <host:puerto>`, repetibles: con un ESP32 por ADU (decisión 004) la consola abre varios módulos a la vez. Al conectar hace `ping` a cada uno y los nombra por su `cajon.adu` (por ejemplo `1.2`).
  - Ruteo: las órdenes con `adu=` van al módulo de esa ADU; las demás, al módulo activo (`usar 1.2`). Las órdenes `cajon.*` van al módulo con `rol_cajon` de ese cajón.
  - `modulos`: lista de módulos conectados con su puerto, `cajon`, `adu`, `rol_cajon` y estado.
  - Comandos: `ping`, `<cmd> k=v ...` genérico (convierte números y listas JSON), `crudo <línea>` (envía tal cual, sin CRC ni `op` automático), `crc on|off`, `salir`.
  - `repetir <comando> <n>`: lo envía n veces seguidas e informa respuestas, reintentos, pérdidas y tiempo medio de respuesta.
  - `ping auto on|off [ms]`: `ping` periódico (2 s por defecto). Lo usan el paso 15 y, desde el plan 05, las pruebas de estado seguro.
  - Reconexión: si el transporte se cierra, informa "transporte cerrado" y reintenta abrir cada 2 s sin colgarse.
  - Muestra hora, sentido (→ / ←) y el JSON formateado. Los eventos van en otro color.
  - Opción `--log archivo.jsonl` para guardar todo el tráfico.

## 5. Pruebas automáticas

**Firmware (native):**
- CRC con vectores conocidos.
- Línea partida en dos lecturas, dos líneas en una sola lectura, línea de 3000 bytes, JSON roto, CRC malo, `cajon` ajeno, `cmd` inexistente.

**Raspi:**
- `ndjson` con los mismos vectores.
- Cliente contra un transporte falso:
  - respuesta perdida → reintento con el mismo `op`;
  - 3 reintentos fallidos → excepción "sin respuesta";
  - respuesta y eventos intercalados;
  - basura entre líneas.

## 6. Validación manual

**Preparación:**
- ESP32 por USB, firmware del plan grabado.
- Consola en la PC: `python -m dispensador.consola --serie COMx --log val02.jsonl`.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Abrir la consola | La placa **no** se reinicia al abrir el puerto, o, si se reinicia, llega `modulo.arranque`. Anotar el comportamiento del DevKit (§4 lo pide documentado) | | |
| 2 | Pulsar EN (reset) en la placa | Llega `modulo.arranque` con `causa: encendido` (el ESP32 no distingue EN de un encendido) y `arranque_id` = anterior + 1 | | |
| 3 | Desenchufar y volver a enchufar el USB, y reconectar la consola | `modulo.arranque` con `causa: encendido` y `arranque_id` = anterior + 1 | | |
| 4 | `ping` | Respuesta `ok` con `protocolo`, `fw`, `arranque_id` y `encendido_ms` creciente | | |
| 5 | `crudo {"op":"x1","cmd":"ping","cajon":1}` | Responde `ok` (CRC opcional por ahora) | | |
| 6 | `crudo {"op":"x2","cmd":"ping","cajon":1}*0000` | **No responde** (CRC malo, descarte silencioso) | | |
| 7 | `crudo {"op":"x3","cmd":"ping"` (JSON roto) | No responde y la placa sigue viva: el `ping` siguiente funciona | | |
| 8 | `crudo {"op":"x4","cmd":"volar","cajon":1}` | `error` + `orden_desconocida` | | |
| 9 | `crudo {"op":"x5","cmd":"ping","cajon":7}` | No responde: es otro cajón | | |
| 10 | Pegar una línea de unos 3000 caracteres sin `\n` y después `ping` | La línea larga se descarta y el `ping` siguiente funciona | | |
| 11 | `repetir ping 1000` (comando de la consola) | 1000 respuestas, 0 reintentos y 0 pérdidas. Anotar el tiempo medio de respuesta (debe ser < 50 ms) | | |
| 12 | Desenchufar el USB con la consola abierta | La consola informa "transporte cerrado" y reintenta conectar sin colgarse | | |
| 13 | `python -m dispensador.consola --tcp localhost:7001` contra el simulador | Mismos resultados en los pasos 4 a 9 | | |
| 14 | En la Raspi: consola con `--serie /dev/ttyUSB0` | Pasos 2 y 4 OK desde la Raspi | | |
| 15 | Dejar la consola abierta 1 hora con `ping` automático cada 2 s | Sin reintentos ni desconexiones | | |

**Registro:** `docs/planes/validaciones/02_<fecha>.md`, con `val02.jsonl` adjunto.

## 7. Terminado cuando

Los 15 pasos pasan, y el comportamiento de DTR/RTS del DevKit queda documentado en `docs/apuntes/preparacion_EST32/`.

## 8. Pendientes y riesgos

- Aprobación de la decisión 003 (CRC como sufijo). Si Synexia lo rechaza, solo cambia `ndjson` en los dos lados.
- La spec §6 lista "reinicio externo" como causa; con el ESP32 clásico no se puede separar del encendido. Observación para Synexia (plan general §5).
- Algunos puentes CH340 en Windows reinician igual la placa al abrir el puerto, aunque DTR/RTS estén en falso. Si pasa, documentarlo. El protocolo ya lo tolera: el módulo emite `modulo.arranque` y exige `estado`.
