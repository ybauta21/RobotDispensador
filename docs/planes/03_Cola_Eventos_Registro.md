# 03. Cola de eventos y registro local

## 1. Objetivo

Ningún evento se pierde entre el módulo y el controlador, aunque se corte el cable o se reinicie la Raspi.

**Al terminar:**
- El módulo guarda los eventos con `seq` hasta recibir `ack`, y los reenvía si se los piden.
- La Raspi detecta huecos, descarta duplicados, guarda todo en un registro local inmutable y confirma.

## 2. Dependencias y referencias

- **Depende de:** 02
- **Hardware:** solo ESP32 por USB.
- **Referencias:**
  - Spec: §4 ("Eventos con confirmación"), §5 (`eventos.*`), §6 (`eventos.perdidos`)
  - Protocolo detallado: §2.7, §8.3
  - Spec de software: §16.3 y §18.4 (registro inmutable)
  - Prueba de aceptación 34

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `eventos.pendientes`, `eventos.ack{hasta_seq}`. Solo para pruebas: `servicio.evento_prueba{n}` *(propuesta, compilada solo con `-DARGOS_PRUEBAS`)*, que genera n eventos `prueba` |
| Eventos | `eventos.perdidos{cantidad}`. `modulo.arranque` pasa a ir por la cola con `seq: 1` |
| Campos | `seq` y `t_ms` en todo evento; `eventos_sin_ack` en `ping` |

**Fuente de eventos para la prueba manual:** el botón BOOT (GPIO 0) del DevKit genera un evento `prueba` por pulsación, solo con `-DARGOS_PRUEBAS` *(propuesta)*. Así se prueba la cola antes de tener sensores.

## 4. Tareas

### Firmware: lógica (`argos_core/eventos`)
- [x] Cola circular de 256 eventos (constante de compilación), con el texto del evento ya armado o con una estructura compacta.
- [x] `seq` que arranca en 1 en cada arranque. `t_ms` desde el arranque.
- [x] Al emitir, el evento se agrega a la cola **y** se manda por la salida.
- [x] `eventos.ack{hasta_seq}`: saca de la cola todo lo que tenga `seq` ≤ `hasta_seq`. Responde `sin_ack`.
- [x] `eventos.pendientes`: responde `cantidad` y `arranque_id`, y después reenvía en orden los no confirmados, con su `seq` original. Se reenvían de a poco, intercalados con el ciclo, para no bloquear.
- [x] Desborde: se descarta el más viejo, se acumula la cantidad y se emite `eventos.perdidos`. Este evento nunca se descarta.
  - *Implementado:* `eventos.perdidos` ocupa un lugar de la cola. Si está llena, al emitirlo se descarta un evento más, y ese entra en la misma `cantidad` (con 300 eventos sin `ack`: 255 `prueba` + `eventos.perdidos{cantidad: 45}`). Así la cola nunca pasa de 256 y no se encadenan `perdidos`. Se emite uno por vuelta del ciclo, con lo acumulado.
- [x] `ping` informa `eventos_sin_ack`.

### Firmware: driver
- [x] Botón BOOT como entrada con antirrebote, solo en `-DARGOS_PRUEBAS`.

### Simulador
- [x] Mismo núcleo.
- [x] Canal de control: `sim falla.desconexion seg=10` cierra el socket y sigue generando eventos internos.
  - *Implementado:* el canal de control es un puerto TCP aparte (el del módulo + 1000) con órdenes de texto: `falla.desconexion seg=<n>`, `prueba n=<n>`, `prueba.auto ms=<t>|off`. Los eventos internos salen de `prueba.auto`.

### Raspi
- [x] `registro/`: SQLite en modo WAL, tabla de solo agregado `asientos(id, ts_local, carro, cajon, adu, arranque_id, seq, tipo, json, hash_prev, hash)`. `adu` identifica al módulo emisor (decisión 004): `seq` y `arranque_id` son por módulo.
  - El hash es SHA-256 de `hash_prev` + todos los campos del asiento salvo `hash` (`id`, `ts_local`, `carro`, `cajon`, `adu`, `arranque_id`, `seq`, `tipo`, `json`), serializados en orden fijo. Así también se detecta un cambio en `seq`, `cajon` o `adu`.
  - Prohibidos UPDATE y DELETE, con triggers que fallan.
  - Comando `registro verificar`: recalcula la cadena.
- [x] `eventos.py`: procesador por módulo (`cajon`, `adu`).
  - Último `seq` y `arranque_id` vigentes.
  - Hueco → pide `eventos.pendientes` de inmediato.
  - Duplicado por (`arranque_id`, `seq`) → se descarta.
  - Un `arranque_id` nuevo reinicia la secuencia esperada.
  - Un evento cuenta como procesado **cuando quedó en el registro**.
- [x] `ack` periódico: cada 1 s o cada 10 eventos, con el último `seq` registrado (Prot. §8.3).
  - *Implementado:* lo manda una sola tarea, con un solo `ack` en vuelo; un `ack` lento no frena el registro. Los eventos consecutivos que ya llegaron se registran en una sola transacción (un fsync por ráfaga). Un hueco que no se completa en 3 s (el módulo ya no los tiene) se acepta con un aviso. Como los eventos no traen `arranque_id`, se toma de `modulo.arranque`, de `ping` y de la respuesta a `pendientes`.
- [x] Al conectar: pedir `eventos.pendientes`.
- [x] Cuando `ping` informa `eventos_sin_ack` > 0 sin eventos en tránsito, pedir `pendientes`.
- [x] Consola: `ack on|off` (para acumular adrede), `pendientes`, `registro ultimos 20` y `registro verificar`.

## 5. Pruebas automáticas

**Firmware:**
- Emitir 10, confirmar hasta 5 y pedir pendientes: llegan del 6 al 10.
- Desborde con 300 eventos: quedan los últimos 256 y se emite `eventos.perdidos` con 44.
- Un `ack` con `seq` futuro no rompe nada.

**Raspi:**
- Hueco 412 → 414: se pide `pendientes` y se procesa en orden.
- Duplicados descartados.
- Un `arranque_id` nuevo se procesa bien.
- La cadena de hash detecta la modificación de un asiento hecha a mano, tanto en `json` como en `seq` o `cajon`.

## 6. Validación manual

**Preparación:**
- ESP32 por USB con firmware `-DARGOS_PRUEBAS` (`scripts\flash.bat COM3 pruebas`).
- Consola con `--log val03.jsonl`.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Conectar la consola | `modulo.arranque` con `seq: 1` (pendiente desde el arranque) y `ack` automático | | |
| 2 | Pulsar BOOT 3 veces | 3 eventos `prueba` con `seq` consecutivos. La consola confirma | | |
| 3 | `ping` | `eventos_sin_ack: 0` | | |
| 4 | `ack off` y pulsar BOOT 5 veces | 5 eventos. `ping` informa `eventos_sin_ack: 5` | | |
| 5 | Cerrar la consola, pulsar BOOT 20 veces y reabrir la consola | Al conectar, la consola pide `pendientes` y llegan los 25 (5 + 20) en orden y sin repetir en el registro | | |
| 6 | `registro ultimos 30` | Los 25 eventos, una sola vez cada uno | | |
| 7 | `servicio.evento_prueba n=300` con `ack off` | Llegan 300 eventos y después `eventos.perdidos` con `cantidad: 45` (o según lo pendiente; ver §4) | | |
| 8 | `ack on` | `ping` → `eventos_sin_ack: 0` | | |
| 9 | Prueba 34 (versión de banco): con `ack off`, pulsar BOOT 40 veces sin mirar; después `pendientes` | Llegan 40 en orden con su `seq`. Con `ack` salen de la cola | | |
| 10 | Pulsar EN con eventos sin confirmar | `modulo.arranque` con `arranque_id` nuevo y `seq: 1`. Los no confirmados del arranque anterior se perdieron, como define la spec. La consola lo marca | | |
| 11 | `registro verificar` | Cadena íntegra | | |
| 12 | Abrir el `.sqlite` con un editor, cambiar un asiento y volver a `registro verificar` | Informa ruptura de la cadena en ese asiento | | |
| 13 | Simulador: `sim falla.desconexion seg=10` mientras genera eventos | Al reconectar se recuperan todos, sin huecos en el registro | | |

**Registro:** `docs/planes/validaciones/03_<fecha>.md`.

## 7. Terminado cuando

Los 13 pasos pasan. La prueba 34 queda cubierta en su parte lógica; se repite con eventos reales de cajón en el plan 07.

## 8. Pendientes y riesgos

- La cola vive en RAM: un reinicio pierde lo no confirmado (§4, aceptado). Con `ack` cada 1 s, la ventana de pérdida es chica.
- `servicio.evento_prueba` y el botón BOOT **no van en la versión de entrega**. Verificar que el entorno `esp32dev` de release no los compile.
