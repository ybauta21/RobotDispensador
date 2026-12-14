# 05. Operaciones, estado y estado seguro

## 1. Objetivo

El núcleo que gobierna toda orden con efecto, antes de mover hardware real:
- una operación de movimiento por módulo (por ADU) y, en la Raspi, por cajón (decisión 004);
- `op` idempotente;
- respuesta en dos tiempos;
- `abortar`;
- `estado` como habilitación;
- estado seguro por falta de señal de vida.

**Al terminar:**
- Se prueba con una operación simulada de duración configurable.
- El supervisor de la Raspi mantiene viva la sesión con el módulo.
- Se entrega el **anexo JSON del hito 1** (núcleo).

## 2. Dependencias y referencias

- **Depende de:** 03, 04
- **Hardware:** solo ESP32 por USB.
- **Referencias:**
  - Spec: §4, §5 (`estado`, `abortar`, `modulo.seguro`), §7.6, §9.1, §9.4, §9.6, §9.8
  - Protocolo detallado: §1, §3, §4, §8.2
  - Pruebas de aceptación 2, 3, 27 y 35 (versión lógica)

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `estado`, `modulo.seguro`, `abortar{op_objetivo}`. Solo para pruebas: `servicio.espera{ms, adu}` *(compilada con `-DARGOS_PRUEBAS`)*, una orden larga que "mueve" durante `ms` y termina en `ok` |
| Eventos | `modulo.seguro{motivo, op_abortada}`; resultado final con `seq` |
| Motivos | `estado_no_leido`, `modo_seguro`, `ocupado`, `op_repetida`, `abortada` |
| Parámetros | `senal_vida_ms` |

## 4. Tareas

### Firmware: lógica (`argos_core/operaciones`, `seguridad`)
- [ ] Estados del módulo: `SinEstado`, `Operativo`, `EnMovimiento` y `Seguro` (diseño v0.2 §2).
- [ ] Tabla de aceptación de Prot. §3, aplicada antes de despachar. Dos ranuras: **movimiento del tambor** (una por módulo) y **apertura del cajón** (solo con `rol_cajon`) (`cajon.abrir`, una por vez, compatible con un movimiento en curso: fw §7.5). `modulo.diagnostico` se acepta siempre.
- [ ] Memoria de los últimos 16 `op` con efecto: `op`, hash de los parámetros, estado (en curso o terminada) y resultado. En RAM. Se verifica antes que cualquier otra cosa (Prot. §4):
  - en curso → `aceptada` con `repetida: true`;
  - terminada → el resultado original con `repetida: true`;
  - con otros parámetros → `op_repetida`;
  - los rechazos no se guardan.
- [ ] Orden larga: `aceptada` inmediata y resultado final por la cola de eventos (con `seq`).
- [ ] `abortar`: llama al "detener" de la operación en curso, que termina en `parcial` + `abortada` con el punto donde quedó.
- [ ] Señal de vida: cualquier orden válida reinicia el temporizador. A los `senal_vida_ms` → `Seguro`:
  - aborta la operación (su resultado queda en la cola);
  - llama a `apagar_todo()` del HAL (vacío por ahora, se completa en el plan 06);
  - emite `modulo.seguro{motivo:"senal_vida"}`.
- [ ] `modulo.seguro` por orden: lo mismo, con `motivo:"orden"`.
- [ ] `estado`: devuelve `modo`, `op_en_curso` y la lista de `adus`. Los campos de hardware salen vacíos o `null` hasta su plan; se completan plan a plan. Pasa de `SinEstado` o `Seguro` a `Operativo`.

### Simulador
- [ ] Mismo núcleo. `sim reloj factor=10` para acelerar las pruebas de tiempo.

### Raspi (`placas/supervisor.py`)
- [ ] Por cada módulo:
  - `ping` cada 2 s;
  - si el `arranque_id` cambió → evento interno "módulo reiniciado";
  - se marcan como "interrumpidas" las órdenes de movimiento en vuelo, **sin reintentarlas** (Prot. §8.2);
  - después, `estado` y `eventos.pendientes`.
- [ ] Estado del módulo en la Raspi: `conectado`, `sin_respuesta` (3 reintentos fallidos) o `reiniciado`.
- [ ] **Coordinación por cajón (decisión 004):** la Raspi no manda una orden de movimiento a una ADU mientras otra del mismo cajón tiene un movimiento en curso; la rechaza localmente con `ocupado`. Cubre la regla §9.6 entre módulos y mantiene un motor por vez por cajón.
- [ ] **Descubrimiento de módulos:** al arrancar, abre los puertos serie (`/dev/serial/by-id/*`), hace `ping` y arma el mapa (`cajon`, `adu`) → puerto. Alarma si falta un módulo de la configuración, si hay dos con la misma dirección, o si un cajón no tiene módulo con `rol_cajon`.
- [ ] API para la capa de arriba: `ejecutar_larga(cmd, ...)` que devuelve el resultado final (escuchando los eventos con ese `op`), con timeout largo configurable.
- [ ] Consola: barra de estado del módulo (conectado, `arranque_id`, `modo`, `sin_ack`) y `ping auto on|off` (para provocar el estado seguro).
- [ ] **Anexo del hito 1:** JSON Schema de `ping`, `estado`, `config.*`, `eventos.*`, `abortar`, `modulo.seguro` y del sobre común. Pruebas que validan los mensajes de la consola contra el esquema.

## 5. Pruebas automáticas

**Firmware:**
- Matriz de Prot. §3 completa (orden × estado).
- `op` repetido en curso, terminado, con otros parámetros y después de 16 órdenes nuevas (ya olvidado).
- Dos órdenes largas → la segunda recibe `ocupado`.
- Ranura de apertura: con un movimiento en curso, una orden que ocupa la ranura de apertura (en este plan, un manejador falso en la prueba unitaria) se acepta; una segunda apertura → `ocupado`.
- Señal de vida a 5,9 s no dispara; a 6,1 s sí.
- Abortar a mitad.

**Raspi:**
- El supervisor ante un `arranque_id` nuevo no reintenta la orden en vuelo.
- `sin_respuesta` tras 3 reintentos.

## 6. Validación manual

**Preparación:** ESP32 con `-DARGOS_PRUEBAS` y consola.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Pulsar EN y, apenas llega `modulo.arranque`, `servicio.espera ms=3000 adu=1` | `error` + `estado_no_leido` | | |
| 2 | `estado` | `ok` con `modo: operativo` | | |
| 3 | `servicio.espera ms=5000 adu=1` | `aceptada` y, 5 s después, resultado `ok` con `seq` | | |
| 4 | Repetir **el mismo** `op` (consola: `repetir_ultimo`) | Resultado original con `repetida: true`, al instante: no espera de nuevo | | |
| 5 | `servicio.espera ms=10000 adu=1` y, en seguida, `servicio.espera ms=1000 adu=2` | La segunda → `error` + `ocupado` (prueba 27, versión lógica) | | |
| 6 | Durante una espera de 10 s: `ping`, `estado`, `config` | Todas responden al instante | | |
| 7 | `servicio.espera ms=20000 adu=1` y después `abortar op_objetivo=<op>` | `abortar` → `ok`; resultado de la espera `parcial` + `abortada` | | |
| 8 | Mismo `op` con otro `ms` (`crudo` editando el `ms`) | `error` + `op_repetida` | | |
| 9 | `ping auto off` y esperar 7 s sin enviar nada | A los 6 s llega `modulo.seguro{motivo:"senal_vida"}` | | |
| 10 | `servicio.espera ms=1000 adu=1` | `error` + `modo_seguro` | | |
| 11 | `estado` y repetir el 10 | `estado` → `operativo`; la espera se acepta | | |
| 12 | Prueba 3 (lógica): `servicio.espera ms=30000`, cerrar la consola a los 5 s y reabrir a los 15 s | Hubo `modulo.seguro` a los 6 s de cerrar. Al reabrir, `pendientes` trae el resultado `parcial` + `modo_seguro` de la espera y el evento `modulo.seguro` | | |
| 13 | Prueba 35 (lógica): `modulo.seguro` y después `servicio.espera` | `modo_seguro` hasta enviar `estado` | | |
| 14 | Prueba 2 (lógica): tras el paso 3, cerrar y reabrir la consola y reenviar el mismo `op` desde el log | Resultado original, sin ejecutar otra vez | | |
| 15 | Durante una espera, pulsar EN | `modulo.arranque` nuevo. La consola marca la orden "interrumpida" y **no la reenvía** | | |
| 16 | Repetir los pasos 1 a 13 contra el simulador | Mismos resultados | | |

**Registro:** `docs/planes/validaciones/05_<fecha>.md`.

## 7. Terminado cuando

- Los 16 pasos pasan.
- El JSON Schema del núcleo está publicado en `docs/protocolo/esquemas/` y referenciado desde el protocolo detallado.
- El simulador queda listo para que el equipo de la app empiece a integrar.

## 8. Pendientes y riesgos

- A2 (`op` repetido con otros parámetros) y A9 (órdenes permitidas durante un movimiento) son propuestas. Confirmarlas con Synexia junto con el anexo.
- `servicio.espera` es solo de pruebas y no va en la versión de entrega.
