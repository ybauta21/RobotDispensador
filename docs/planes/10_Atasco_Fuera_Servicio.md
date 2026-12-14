# 10. Atasco y fuera de servicio

## 1. Objetivo

Detectar y manejar un tambor atascado según §7.2:
- los dos tipos de atasco;
- reversa configurable;
- un reintento;
- ADU fuera de servicio;
- `adu.rehabilitar`.

**Al terminar:** la Raspi sabe qué ADU está fuera de servicio y por qué, y puede rehabilitarla.

## 2. Dependencias y referencias

- **Depende de:** 09
- **Hardware:** igual que el plan 09. Freno mecánico o pinza para trabar el eje.
- **Referencias:**
  - Spec: §5 (`adu.rehabilitar`), §6 (`adu.atasco`, `adu.fuera_de_servicio`), §7.2, §10
  - Diseño v0.2 §4
  - Pruebas de aceptación 4, 5 y 6

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.rehabilitar{adu}` |
| Eventos | `adu.atasco{tipo:"no_arranco"|"no_volvio_al_reposo", reintento}`, `adu.fuera_de_servicio{motivo:"atasco"}` |
| Motivos | `fuera_de_servicio` (órdenes de movimiento sobre una ADU fuera de servicio), `atasco` (resultado `parcial`) |
| Parámetros | `reversa`, `reversa_ms`, `reintentos_atasco` |
| Estado | `en_servicio`, `motivo_fuera` por ADU |

## 4. Tareas

### Firmware: lógica
- [ ] Secuencia de atasco (diseño v0.2 §4):
  1. frenar y emitir `adu.atasco` con el tipo;
  2. si `reversa`, girar al revés `reversa_ms` y frenar;
  3. reintentar el giro de entrega, ignorando la primera pulsación si la reversa pasó por el reposo;
  4. si falla otra vez → `adu.atasco` con `reintento: 1` + `adu.fuera_de_servicio` + resultado `parcial` + `atasco`.
- [ ] Verificación del puerto antes de la reversa y del reintento: se completa en el plan 11 (A5).
- [ ] Fuera de servicio:
  - estado por ADU con su motivo;
  - persistido en NVS *(propuesta, diseño v0.2 §2)*;
  - toda orden de movimiento sobre esa ADU → `fuera_de_servicio`.
- [ ] `adu.rehabilitar`: vuelve a poner en servicio **sin mover** el tambor. Si queda fuera de reposo, `estado` lo dice y la entrega exigirá `adu.reposo`.
- [ ] Contador de atascos por ADU (lo persiste el plan 18).

### Simulador
- [ ] `sim falla.atasco adu=1 tipo=no_volvio [persistente=true|false]`.
  - Con `persistente=false`, el reintento funciona: prueba de recuperación.
- [ ] `sim falla.motor_desconectado adu=1`.

### Raspi
- [ ] Estado por ADU en el controlador: `en_servicio`, `fuera_de_servicio` (motivo) y `tambor_fuera_de_reposo`.
- [ ] Alerta interna "ADU fuera de servicio" (sw §17.4: Coordinador y Jefe; acá solo se registra y se muestra).
- [ ] Consola: `adus` (tabla de estado por ADU), `rehabilitar adu=1`.

## 5. Pruebas automáticas

**Firmware:**
- Atasco del tipo `no_arranco` y del tipo `no_volvio`.
- Reintento exitoso → continúa.
- Reintento fallido → fuera de servicio.
- Reversa deshabilitada.
- Rehabilitar no mueve el tambor.
- Fuera de servicio persiste tras un reinicio.

## 6. Validación manual

**Preparación:** maqueta del plan 09. Pinza o freno mecánico listo. `config reversa=true reversa_ms=1000 reintentos_atasco=1`.

**Seguridad:** trabar el eje **solo con la pinza o el freno**. El motor tiene poca fuerza, pero el sinfín puede pellizcar.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Prueba 6: desenchufar el motor y `vuelta adu=1 n=1` | A 1,5 s, `adu.atasco{tipo:"no_arranco"}`, reintento, otro atasco y después `adu.fuera_de_servicio`. Resultado `parcial` + `atasco` | | |
| 2 | `estado` | ADU 1 con `en_servicio: false` y `motivo_fuera: atasco` | | |
| 3 | `vuelta adu=1 n=1` | `error` + `fuera_de_servicio`; el motor no se mueve | | |
| 4 | Pulsar EN y `estado` | Sigue fuera de servicio (persistido) | | |
| 5 | Reconectar el motor y `rehabilitar adu=1` | `ok`; el tambor **no** se movió | | |
| 6 | Prueba 5: durante una vuelta, trabar el eje con la pinza a mitad del giro y mantenerlo | A 7 s, `atasco{tipo:"no_volvio_al_reposo"}`, se ve la reversa de 1 s, el reintento y, con el eje todavía trabado, `fuera_de_servicio` | | |
| 7 | Soltar la pinza: `estado` | `tambor_en_reposo: false` | | |
| 8 | `rehabilitar adu=1` y después `reposo adu=1` | Rehabilita sin mover; `reposo` lleva el tambor al reposo | | |
| 9 | Trabar el eje y **soltarlo durante la reversa** | El reintento completa la vuelta. Resultado `ok`, con un `adu.atasco` registrado, sin fuera de servicio | | |
| 10 | `config reversa=false` y repetir el 6 | Sin reversa: atasco, reintento directo y fuera de servicio | | |
| 11 | Prueba 4: durante `vuelta n=5`, pulsar EN a mitad de giro; después `estado` y `vuelta adu=1 n=1` | Arranca sin mover nada y rechaza con `estado_no_leido`. Tras `estado`, informa el tambor fuera de reposo. `reposo` lo lleva al reposo (la parte de `tambor_fuera_de_reposo` en la entrega se valida en el plan 15) | | |
| 12 | Simulador: `falla.atasco persistente=false` y `true` | Recupera en un caso; fuera de servicio en el otro | | |

**Registro:** `docs/planes/validaciones/10_<fecha>.md`.

## 7. Terminado cuando

Los 12 pasos pasan. Las pruebas 4, 5 y 6 quedan aprobadas con la maqueta.

## 8. Pendientes y riesgos

- Validar la reversa con el mecanismo real (§12.8): con el sinfín y la corona definitivos, la reversa puede ser innecesaria o peligrosa para la ampolla del puerto.
- El sensado de corriente (§12.9) detectaría el atasco antes que el tiempo. Queda opcional.
- Si Synexia no acepta persistir el fuera de servicio, se quita el paso 4.
