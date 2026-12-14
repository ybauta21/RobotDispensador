# 06. Salidas seguras y modo servicio

## 1. Objetivo

Antes de mover cualquier actuador, probar que **todo se apaga**: en el arranque, en un reset, en un cuelgue, por un tiempo máximo vencido y en el estado seguro.

**Al terminar:**
- Existe el HAL real de salidas (GPIO directos + PWM + habilitación general; mapa v0.3, decisión 004).
- `servicio.probar` acciona salidas sueltas con tiempo máximo y lee entradas.

## 2. Dependencias y referencias

- **Depende de:** 05
- **Hardware:**
  - ESP32 del kit con el MCP23017 **desconectado** (mapa v0.3: sin expansores).
  - LED comunes con resistencia de 330 Ω en lugar de los actuadores.
  - Relé del kit, canal 2, como **corte general** en GPIO 26.
  - Pull-down de 10 kΩ.
- **Referencias:**
  - Spec: §3.4, §5 (`servicio.probar`), §9.3, §9.5, §9.12
  - Mapa de pines v0.3: §1, §4, §5 (recableado)
  - Prueba de aceptación 28 (parcial)

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `servicio.probar{salida, adu?, ttl_ms}` y `servicio.probar{entrada, adu?}` |
| Salidas | `in1`, `in2`, `solenoide`, `emisor`, `habilitacion`; con `rol_cajon`, además `cerradura` y `tope`. Para `pwm`: `pct` |
| Eventos | – (sin expansores no hay `error` de I2C) |
| Parámetros | Los máximos de §9.12 usados por `servicio.probar`: `ttl_max_solenoide_s`, `ttl_max_cerradura_s`, `tope_max_ms`, `vuelta_max_ms` (motor) |

## 4. Tareas

### Preparación eléctrica (obligatoria, sin código)
- [ ] Completar `Argos_Planilla_Mediciones_E0.md`.
- [ ] Corregir lo que marca `Argos_Relevamiento_Kit.md`:
  - L298N (reemplazar o recablear, sacar el jumper de 5 V);
  - tierra de la fuente;
  - masa común entre el conversor y el ESP32;
  - jumper del relé en High.
- [ ] Recablear IN1/IN2 del L298N del MCP a GPIO 18/19 y desconectar el MCP (mapa v0.3 §5).
- [ ] Pull-down de 10 kΩ en cada salida de actuador: GPIO 25 (PWM), 18 y 19 (IN1/IN2), 13 (portador IR), 16 (solenoide), 26 (habilitación) y, en el módulo con `rol_cajon`, 23 (cerradura) y 17 (pestillo).
- [ ] Cablear el corte general: GPIO 26 → canal 2 del relé → alimentación de los actuadores. En este plan, el relé alimenta los LED de prueba.

### Firmware: lógica
- [ ] `apagar_todo()`, en este orden: PWM a 0, todas las salidas de actuadores a 0 y habilitación general a 0. Se llama en el arranque, en el estado seguro y al abortar.
- [ ] **Vigilante de salidas** (§9.12): cada salida encendida guarda su vencimiento. El ciclo principal la corta al vencer, sin importar qué operación la encendió. También en modo servicio.
- [ ] `servicio.probar`:
  - Valida `ttl_ms` ≤ el máximo de esa salida → `parametro_invalido`.
  - Rechaza con `ocupado` si hay una operación de movimiento.
  - Como orden larga: `aceptada` y resultado `ok` al vencer.
- [ ] Watchdog: si el ciclo principal se cuelga más de 1 s, la placa se reinicia y el arranque deja todo apagado.

### Firmware: driver
- [ ] `SalidasGpio`:
  - Inicializa todas las salidas en 0 **antes** de habilitar el corte general.
  - Las salidas de cajón (23, 17) se configuran solo con `rol_cajon`; sin el rol, `servicio.probar salida=cerradura|tope` → `no_soportada`.
- [ ] PWM con LEDC en GPIO 25 a 20 kHz *(propuesta: inaudible y válido para el L298N)*.
- [ ] Brownout activo.

### Simulador
- [ ] `SalidasVirtuales`: registro de cada cambio con la hora.
- [ ] `sim salidas` muestra el estado.

### Raspi
- [ ] Consola:
  - `probar salida=solenoide adu=1 ttl_ms=500`;
  - `probar entrada=tambor adu=1`;
  - atajo `probar todo`, que recorre las salidas de a una con 300 ms cada una para verificar el cableado.

## 5. Pruebas automáticas

**Firmware:**
- El vigilante corta al vencer cada salida.
- `apagar_todo` en el arranque, en el estado seguro y al abortar.
- `ttl_ms` excesivo → rechazo.
- `servicio.probar` durante un movimiento → `ocupado`.

## 6. Validación manual

**Preparación:**
- Kit corregido, con los actuadores reales **desconectados**.
- Módulo de la ADU 1, con `rol_cajon = true`.
- LED de prueba en: IN1/IN2, solenoide, cerradura y PWM.
- El relé (canal 2) alimenta a los LED.

**Seguridad:** desenchufar para cablear. Verificar la masa común antes de energizar.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Encender el sistema y mirar los LED durante el arranque | **Ningún LED se enciende**, ni siquiera un destello. El relé no se activa | | |
| 2 | `estado` y `probar salida=solenoide adu=1 ttl_ms=2000` | El relé se activa, el LED del solenoide se enciende 2 s y se apaga solo. Resultado `ok` | | |
| 3 | `probar salida=solenoide adu=1 ttl_ms=999999` | `parametro_invalido`; nada se enciende | | |
| 4 | `probar salida=pwm pct=50 ttl_ms=3000` | El LED del PWM brilla a media intensidad 3 s | | |
| 5 | `probar todo` | Cada LED se enciende en orden, de a uno. Coincide con el mapa de pines | | |
| 6 | Durante un `probar ... ttl_ms=20000`: pulsar EN | Todo se apaga **en el acto** y, al arrancar, sigue apagado | | |
| 7 | Durante un `probar ... ttl_ms=20000`: desenchufar el USB y la fuente | Todo se apaga. Al volver, arranque limpio con `causa` (prueba 28, parcial) | | |
| 8 | Durante un `probar ... ttl_ms=20000`: `ping auto off` | A los 6 s, `modulo.seguro` y todo apagado | | |
| 9 | Durante un `probar ... ttl_ms=20000`: `modulo.seguro` | Todo apagado al instante | | |
| 10 | Firmware de prueba con `servicio.colgar` (bucle infinito, solo en `-DARGOS_PRUEBAS`) durante un `probar` | A ≤ 1 s, reinicio por watchdog (`causa: watchdog`) y todo apagado | | |
| 11 | `config rol_cajon=false` y `probar salida=cerradura ttl_ms=500` | `no_soportada`; nada se enciende. Volver a `rol_cajon=true` | | |
| 12 | Medir con el tester GPIO 25, 26, 16 y 23 con la placa en reset (EN apretado) | 0 V en todas (pull-down) | | |
| 13 | Repetir los pasos 6 a 9, 5 veces cada uno | 5/5 en cada caso | | |

**Registro:** `docs/planes/validaciones/06_<fecha>.md`, con las fotos del cableado.

## 7. Terminado cuando

Los 13 pasos pasan. En particular, el 1, el 6 y el 13 sin excepciones.

## 8. Pendientes y riesgos

- B2 deja de aplicar en el MVP: sin expansores, los pull-down cumplen §9.3 solos. Synexia decide si el equipo final mantiene el corte general (mapa v0.3 §4).
- El relé tiene latencia mecánica (~10 ms): aceptable para cortar, pero no para frenar el motor (el freno es por PWM, plan 09).
