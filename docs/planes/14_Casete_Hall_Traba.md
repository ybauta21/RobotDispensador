# 14. Casete: presencia (Hall) y traba

## 1. Objetivo

Saber si cada casete está presente y asentado, liberarlo solo por orden y detectar un retiro sin permiso (§7.4).

**Al terminar:** la Raspi ve insertar y retirar el casete, con el peso al asentar, y puede liberar la traba.

## 2. Dependencias y referencias

- **Depende de:** 06, 08
- **Hardware (por llegar):**
  - Sensor Hall DRV5032AJ con imán de neodimio, pull-up de 10 kΩ a 3,3 V.
  - Solenoide de traba de 24 V, 0,57 A, con MOSFET y diodo 1N4007 (B1: confirmar el modelo).
  - Calza de 3 mm.
- **Referencias:**
  - Spec: §3.1, §5 (`adu.liberar_casete`), §6 (`adu.casete_*`, `liberacion_vencida`), §7.4, §8, §10
  - Pruebas de aceptación 23, 24 y 25

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.liberar_casete{adu, ttl_s}` (larga *(propuesta, C7)*) |
| Eventos | `adu.casete_presente` / `adu.casete_ausente` (S), `adu.casete_asentado{peso_g}`, `adu.liberacion_vencida{op}` |
| Motivos | `casete_ausente`, `ocupado` (operación en curso en esa ADU), `parametro_invalido` (`ttl_s` > `ttl_max_solenoide_s`) |
| Parámetros | `hall_activo_bajo`, `hall_antirrebote_ms`, `ttl_max_solenoide_s` |
| Estado | `casete` por ADU |

## 4. Tareas

### Firmware: lógica (`argos_core/casete`)
- [ ] Hall con antirrebote de 100 ms.
  - Flanco a presente → `casete_presente` y después espera de una lectura estable de la balanza → `casete_asentado{peso_g}`.
  - Flanco a ausente → `casete_ausente`, con `solicitado` = liberación vigente.
- [ ] `adu.liberar_casete`:
  - se rechaza si hay una operación en esa ADU;
  - energiza el solenoide;
  - al detectar `casete_ausente`, lo corta **en el momento**;
  - al vencer `ttl_s`, lo corta → `adu.liberacion_vencida` + resultado `parcial` + `vencida`.
- [ ] Mientras el solenoide de una ADU está energizado, no se pesa en esa ADU (§7.4, §8). Las lecturas en curso se marcan como no vigentes.
- [ ] Condición previa de la entrega (plan 15): casete presente.
- [ ] Contador de liberaciones (plan 18).

### Firmware: driver
- [ ] Hall en GPIO 35 (solo entrada, pull-up externo de 10 kΩ).
- [ ] Solenoide en GPIO 16 (MOSFET, pull-down).

### Simulador
- [ ] Casete virtual: `sim usuario.insertar_casete adu=1 unidades=20 [calza=true]`, `usuario.retirar_casete adu=1`.
  - Retirar el casete sin liberación vigente → `ausente` con `solicitado:false` (traba rota simulada).

### Raspi
- [ ] Estado del casete por ADU en el controlador.
- [ ] Alerta interna "casete retirado sin orden" (alarma de integridad, sw §17.2).
- [ ] Consola: `liberar adu=1 ttl=20`.

## 5. Pruebas automáticas

**Firmware:**
- Inserción → presente → asentado con el peso.
- Liberación cortada por ausencia.
- Vencimiento.
- Retiro sin orden.
- Rechazo con una operación en curso.
- No se pesa con el solenoide activo.

## 6. Validación manual

**Preparación:**
- Hall montado en el asiento del casete, o en una maqueta con el imán en la base de una caja.
- Solenoide montado.
- Balanza del plan 08 bajo el asiento.

**Seguridad:** el solenoide de 24 V calienta. Medir la temperatura en el paso de `ttl_s` máximo.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Sin casete: `estado` | `casete: false` | | |
| 2 | Prueba 23a: insertar el casete cargado bien asentado | `adu.casete_presente` y, al estabilizarse, `adu.casete_asentado` con el peso correcto (±0,5 g contra el plan 08) | | |
| 3 | Prueba 23b: retirarlo y volver a insertarlo con una calza de 3 mm | **No** se informa presente | | |
| 4 | Prueba 24: `liberar adu=1 ttl=20` sin sacar el casete | El solenoide se energiza 20 s y se corta; `adu.liberacion_vencida`; el casete sigue presente | | |
| 5 | `liberar adu=1 ttl=20` y sacar el casete a los 3 s | `adu.casete_ausente{solicitado:true}`; el solenoide se corta en ese momento (verificar con el tester o con un LED en paralelo) | | |
| 6 | Prueba 25: con la traba puesta y sin orden, levantar el casete (en la maqueta, retirar el imán) | `adu.casete_ausente{solicitado:false}`. La consola lo marca como alarma de integridad | | |
| 7 | `liberar adu=1 ttl=60` | `parametro_invalido` (máximo 30) | | |
| 8 | Durante `vuelta adu=1 n=5`: `liberar adu=1 ttl=10` | `ocupado` | | |
| 9 | Durante la liberación: `peso adu=1` | Lectura marcada como no vigente o diferida (no se pesa con el solenoide activo) | | |
| 10 | `liberar adu=1 ttl=30` sin sacar el casete. Medir la temperatura del solenoide al final | Dentro de su hoja de datos | | |
| 11 | Pulsar EN durante una liberación | El solenoide se corta en el acto (traba sin corriente) | | |
| 12 | Simulador: insertar con y sin calza, retirar sin orden | Mismos eventos | | |

**Registro:** `docs/planes/validaciones/14_<fecha>.md`.

## 7. Terminado cuando

Los 12 pasos pasan y las pruebas 23, 24 y 25 quedan aprobadas. El peso correcto de la 23 se confirma con la ADU-L en el plan 16.

## 8. Pendientes y riesgos

- B1: el solenoide del kit podría ser de 12 V. No conectar uno de 12 V a 24 V.
- La demora del DRV5032 (hasta ~75 ms) más el antirrebote (100 ms): el corte "en el momento" del paso 5 puede tardar unos 200 ms. Confirmar que alcanza.
