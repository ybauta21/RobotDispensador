# 15. Entrega de unidades

## 1. Objetivo

La funcionalidad central: `adu.entregar` completa según §7.1. Entrega de a una:
- confirmada por los sensores (microswitch + barrera);
- con espera de retiro, vuelta vacía y discrepancia;
- con luz automática;
- combinada con la apertura del cajón desde la Raspi.

**Al terminar:**
- El controlador resuelve un pedido "n unidades de esta ADU" de punta a punta, registrando solo lo que midió.
- El simulador soporta el flujo de entrega de la spec de software (sw §3.2).

## 2. Dependencias y referencias

- **Depende de:** 08, 09, 10, 11, 12 (13 y 14 para el flujo completo con cajón y casete)
- **Hardware:**
  - **Fase A, "ADU de banco":** la maqueta del tambor (plan 09) + el cupón con la barrera (plan 11). Una unidad que se pone o se saca a mano del puerto, sincronizada con la vuelta (o un mecanismo simple que la deje caer).
  - **Fase B:** ADU-L completa con casete y ampollas de propofol y etomidato (§11.2).
- **Referencias:**
  - Spec: §2, §5 (`adu.entregar`), §6, §7.1, §7.5 ("cómo se combina con la entrega"), §8, §9.1, §9.2, §9.9
  - Spec de software: §3.2 a §3.5, §8.1 R7
  - Diseño v0.2 §3
  - Pruebas de aceptación 1, 7, 8, 9, 10, 12, 13 y 14

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.entregar{adu, cantidad, color?}` (larga) |
| Eventos | `adu.unidad_en_puerto{n, t_vuelta_ms, pwm, delta_g}`, `adu.unidad_entregada{n, t_retiro_ms}`, `adu.retiro_tardio{op, t_retiro_ms}`, `adu.vuelta_vacia`, `adu.discrepancia{tipo, ...}`, `adu.fuera_de_servicio{motivo:"discrepancia"}` |
| Resultado | `ok`/`parcial`/`error` con `entregadas`, `en_puerto`, `vueltas_vacias`, `peso_inicial_g`, `peso_final_g`, `motivo` |
| Motivos | Condiciones previas (`casete_ausente`, `puerto_ocupado`, `fuera_de_servicio`, `tambor_fuera_de_reposo`, `sensor_falla`, `ocupado`); finales (`sin_entrega`, `retiro_pendiente`, `discrepancia`, `atasco`, `abortada`, `modo_seguro`, `casete_retirado` *(propuesta)*) |
| Parámetros | `asentamiento_ms`, `espera_retiro_s`, `espera_puerto_libre_ms`, `reposo_pesada_ms`, `vueltas_vacias_entregar`, `parpadeo_puerto_ms` |

## 4. Tareas

### Firmware: lógica (`argos_core/entrega`)
- [ ] Máquina de estados de §7.1, según el diagrama del diseño v0.2 §3:
  1. condiciones previas;
  2. autoprueba;
  3. P0;
  4. luz fija;
  5. giro con registro de transiciones del puerto, desde el arranque hasta `asentamiento_ms`;
  6. P1;
  7. evaluación con la tabla de 5 casos;
  8. espera de retiro con la luz titilando;
  9. `unidad_entregada`;
  10. 1 s y puerto libre confirmado → siguiente.
- [ ] Vuelta vacía: reposo, nuevo P0 y reintento hasta `vueltas_vacias_entregar` → `sin_entrega`. Punto de extensión "acción entre reintentos", vacío.
- [ ] Discrepancia:
  - `doble_transicion` (ocupado → libre → ocupado);
  - `ocupado_en_reposo` (ocupado con el switch todavía en reposo).
  En los dos casos: detener, fuera de servicio y `parcial`.
- [ ] Retiro durante el asentamiento (ocupado → libre en la ventana): informar llegada y retiro; no es discrepancia.
- [ ] Vence la espera de retiro → `parcial` + `retiro_pendiente`, `en_puerto: 1`, la luz sigue titilando. Retiro posterior → `adu.retiro_tardio` con el `op` original, y apagar la luz.
- [ ] El peso es informativo: P0, P1 y `delta_g`, sin decidir nada.
- [ ] Casete quitado en mitad de la entrega → detener con `casete_retirado` *(propuesta, A12)*.
- [ ] Integración con atasco (plan 10), con la regla §9.9 (plan 11) y con `abortar` y el estado seguro (plan 05).
- [ ] Contadores de vueltas y vueltas vacías (plan 18).

### Simulador
- [ ] Modelo de ADU con casete de N unidades y probabilidad de vuelta vacía configurable.
- [ ] Usuario virtual con retiro automático a los X s (`sim usuario.auto_retiro seg=3`) o manual (`sim usuario.retirar adu=1`).
- [ ] Fallas:
  - `sim falla.vuelta_vacia adu=1 n=2`;
  - `falla.doble_entrega adu=1`;
  - `falla.mano_en_puerto adu=1`;
  - `falla.no_retira adu=1`.

### Raspi
- [ ] **Orquestación de entrega por cajón** (sw §3.2, fw §7.5): `pedido_cajon(cajon, [(adu, cantidad, color)])`:
  1. `adu.entregar` al módulo de esa ADU, con el cajón cerrado;
  2. al llegar la primera `unidad_en_puerto` → `cajon.abrir parcial` + `cajon.led` titilando en el color del cajón, al módulo con `rol_cajon` (ADU 1, decisión 004);
  3. se siguen las `unidad_entregada`;
  4. si el usuario cierra con unidades pendientes → reabrir con su luz;
  5. ADU de izquierda a derecha, una por vez: la siguiente ADU recién recibe `adu.entregar` cuando terminó la anterior (coordinación por cajón del plan 05).
- [ ] Al abrirse el cajón → `cajon.led apagado` (sw §3.2, paso 4).
- [ ] Registro: lo entregado según `unidad_entregada`; `en_puerto` y `retiro_tardio` aparte. **Nunca lo pedido** (sw §8.1).
- [ ] Consola:
  - `entregar adu=1 cantidad=2 color=amarillo`;
  - `pedido cajon=1 adu=1:2,adu=2:1` (orquestación completa);
  - progreso en vivo "Entregadas 1 de 2".

## 5. Pruebas automáticas

**Firmware:** cada fila de la tabla de §7.1, el retiro rápido, la vuelta vacía con reintento, `sin_entrega`, el retiro pendiente con retiro tardío, las condiciones previas, abortar a mitad y el estado seguro a mitad.

**Raspi:** orquestación contra el simulador:
- pedido de 3 con el cajón cerrado;
- cierre del cajón con pendientes;
- dos ADU del mismo cajón;
- registro igual a lo entregado.

## 6. Validación manual

**Preparación:**
- **Fase A:** ADU de banco. El operador pone la "unidad" en el puerto en el momento en que el tambor completa la vuelta (o deja que caiga) y la retira a mano.
- **Fase B:** ADU-L con el casete cargado con 20 ampollas, sobre la balanza, en el cajón con cerradura (plan 13).

**Seguridad:**
- No meter la mano en el puerto mientras el tambor gira (§12.9: la fuerza en la periferia no está limitada).
- Retirar solo con el tambor detenido.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | `entregar adu=1 cantidad=1 color=amarillo` y retirar la unidad a los 3 s | `aceptada` → `unidad_en_puerto{n:1}` → `unidad_entregada{n:1, t_retiro_ms≈3000}` → `ok, entregadas:1`. Luz fija → titilando → apagada | | |
| 2 | Prueba 7: con algo en el puerto, `entregar adu=1 cantidad=1` | `error` + `puerto_ocupado`; el tambor no se mueve | | |
| 3 | Prueba 8: `entregar cantidad=2` y **no** retirar (`config espera_retiro_s=20` para acortar) | A los 20 s: `parcial`, `entregadas:0`, `en_puerto:1`, `retiro_pendiente`; la luz sigue titilando. Retirarla → `adu.retiro_tardio` con ese `op` | | |
| 4 | Prueba 9 (con cajón): `pedido cajon=1 adu=1:3` con el cajón cerrado | `unidad_en_puerto` con el cajón cerrado → la Raspi abre en parcial y la luz del frente titila → abrir → las tres salen con el cajón abierto, cada una después del retiro de la anterior y 1 s de espera. Tres `unidad_entregada` | | |
| 5 | Prueba 10: `entregar cantidad=2 color=verde` | La luz del puerto queda fija mientras gira, titila con la unidad en el puerto y se apaga al terminar | | |
| 6 | Prueba 12: durante un giro, tapar el haz, destaparlo y volver a taparlo | `adu.discrepancia{tipo:"doble_transicion"}`, ADU fuera de servicio, resultado `parcial` | | |
| 7 | Tapar el haz antes de que el switch se libere (al arrancar) | `discrepancia{tipo:"ocupado_en_reposo"}` (o rechazo previo por puerto ocupado, según el momento) | | |
| 8 | Prueba 13: casete vacío (o sin poner la unidad en la fase A), `entregar cantidad=1` | Tres `adu.vuelta_vacia` y resultado `parcial` + `sin_entrega` con el peso final | | |
| 9 | Prueba 14: no poner la unidad en la primera vuelta y sí en la segunda | `adu.vuelta_vacia`, reintento y entrega. `vueltas_vacias:1` en el resultado | | |
| 10 | Retiro rapidísimo: retirar la unidad antes de que termine el asentamiento (0,8 s) | Llegada y retiro informados; no es discrepancia | | |
| 11 | Durante `entregar cantidad=3`: `abortar` | El motor frena; `parcial` + `abortada` con lo entregado hasta ahí | | |
| 12 | Durante `entregar`: `ping auto off` | A los 6 s, estado seguro. Al reconectar, `pendientes` trae el resultado `parcial` + `modo_seguro` | | |
| 13 | Prueba 2: tras una entrega `ok`, reenviar el mismo `op` | Devuelve el resultado original; no entrega | | |
| 14 | Prueba 4 (completa): pulsar EN a mitad de giro; `estado`; `entregar` | `tambor_fuera_de_reposo`. `reposo` informa si llegó algo al puerto. Después `entregar` funciona | | |
| 15 | **Fase B** – Prueba 1: 100 entregas consecutivas (5 cargas de 20), de a una y de a varias | El conteo de entregadas coincide con el real en todas. Cada unidad trae su llegada (con la duración de la vuelta) y su retiro. El registro de la Raspi coincide | | |
| 16 | **Fase B**: anotar `delta_g` de cada entrega | Datos para Synexia (salto de peso variable; el peso no decide) | | |
| 17 | Simulador: `pedido` con `auto_retiro` y cada falla | Mismos resultados que en los pasos 3, 6, 8 y 9 | | |

**Registro:** `docs/planes/validaciones/15_<fecha>.md`. Para la prueba 1, planilla con las 100 entregas.

## 7. Terminado cuando

- Fase A: pasos 1 a 14 y 17.
- Fase B: pasos 15 y 16.
- Pruebas 1, 2, 4, 7, 8, 9, 10, 12, 13 y 14 aprobadas.

## 8. Pendientes y riesgos

- Sincronizar la unidad a mano en la fase A es impreciso: algunos casos (doble transición, retiro rápido) son más fáciles de forzar en el simulador primero.
- Fuerza del tambor sobre una mano en el puerto (§12.9): no hay protección por corriente. La regla de "no girar con el puerto ocupado" es la principal.
