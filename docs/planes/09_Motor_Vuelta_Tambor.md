# 09. Motor y vuelta del tambor

## 1. Objetivo

Girar el tambor exactamente **una vuelta** y frenarlo en el reposo:
- un motor por vez por cajón (cada módulo maneja el suyo; la Raspi no gira dos a la vez en el mismo cajón, decisión 004);
- PWM por ADU;
- freno en ≤ 10 ms desde el microswitch;
- regulación de velocidad opcional;
- `adu.reposo` para un tambor que quedó a mitad.

**Al terminar:** la consola gira el tambor vuelta por vuelta, con su duración informada.

## 2. Dependencias y referencias

- **Depende de:** 06, 07
- **Hardware:**
  - N20 con sinfín (del kit o el de 400 rpm de §11.2).
  - L298N **corregido**, alimentado con 12 V.
  - Microswitch del tambor en GPIO 34 con interrupción (pull-up externo).
  - Un disco o leva en el eje que pulse el switch una vez por vuelta: maqueta de tambor.
- **Referencias:**
  - Spec: §3.1, §3.4 (10 ms), §5 (`adu.reposo`), §7.1 (giro), §7.6, §10
  - Mapa de pines v0.3 §2 (freno)
  - Prueba de aceptación 36

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.reposo{adu}` (larga). Solo para pruebas: `servicio.vuelta{adu, n}` *(compilada con `-DARGOS_PRUEBAS`)*: n vueltas sin la lógica de entrega |
| Resultado | `adu.reposo` → `llego_al_puerto` (siempre `false` hasta el plan 11), `t_vuelta_ms`. `servicio.vuelta` → lista de `t_vuelta_ms` y `pwm` |
| Motivos | `tambor_fuera_de_reposo` (preparado para el plan 15) |
| Parámetros | `motor_pwm_pct` (ADU), `regulacion_vuelta`, `vuelta_objetivo_ms`, `pwm_min_pct`, `pwm_max_pct`, `arranque_max_ms`, `vuelta_max_ms` |
| Estado | `tambor_en_reposo` por ADU |

## 4. Tareas

### Firmware: lógica (`argos_core/tambor`)
- [ ] Máquina de estados de una vuelta:
  1. verificar que no haya otro motor girando (§3.2);
  2. IN1/IN2 en sentido de entrega;
  3. PWM al valor de la ADU;
  4. esperar que el switch **se libere**, hasta `arranque_max_ms`;
  5. esperar que **se vuelva a pulsar**, hasta `vuelta_max_ms`;
  6. frenar y registrar la duración.
  Un vencimiento en el paso 4 o 5 → resultado "atasco" (el manejo es del plan 10; en este plan se frena y se informa).
- [ ] Regulación: con `regulacion_vuelta = true`, después de cada vuelta corrige el PWM un paso (±2 %, *propuesta*) hacia `vuelta_objetivo_ms`, entre el mínimo y el máximo. Persiste el PWM resultante por ADU.
- [ ] `adu.reposo`:
  - con el tambor en reposo → `ok` sin moverlo;
  - si no, completa la vuelta en sentido de entrega hasta el switch.
  - El puerto libre se exige desde el plan 11.
- [ ] Estado al arrancar: lee el switch de cada ADU y guarda `tambor_en_reposo`. Nunca mueve nada por iniciativa propia (§7.6).

### Firmware: driver (`MotorL298n`)
- [ ] Freno en la ISR o la tarea de interrupción del tambor:
  1. PWM a 0 de inmediato (GPIO 25);
  2. después IN1 = IN2 = 1 (GPIO 18 y 19) y PWM al 100 % durante 100 ms (*propuesta*): freno dinámico;
  3. después todo a 0.
- [ ] Medición de la latencia del switch al PWM a 0 en cada vuelta, informada en el modo de pruebas.

### Simulador
- [ ] Tambor virtual: velocidad proporcional al PWM, con 20 rpm al 100 % y carga variable.
- [ ] `sim tambor.carga adu=1 pct=130` (más lento), `sim tambor.a_mitad adu=1`.

### Raspi
- [ ] Consola: `vuelta adu=1 n=10` (`servicio.vuelta`), `reposo adu=1`.
- [ ] Estadística de duraciones: media, desvío, mínimo y máximo.

## 5. Pruebas automáticas

**Firmware:**
- Secuencia de una vuelta con tiempos virtuales.
- Vencimiento del arranque y de la vuelta.
- Regulación que converge a 4,3 s con carga variable.
- `adu.reposo` con el tambor ya en reposo.
- Dos ADU a la vez → la segunda espera o se rechaza.

## 6. Validación manual

**Preparación:**
- Maqueta del tambor fija a la mesa.
- `config motor_pwm_pct=[70,...] regulacion_vuelta=false`.
- Fuente de 12 V medida.

**Seguridad:** el tambor se frena **solo con una pinza o un freno mecánico**. No acercar los dedos al sinfín.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Con el tambor en reposo: `estado` | `tambor_en_reposo: true` | | |
| 2 | `vuelta adu=1 n=1` | Una sola vuelta. Frena con el switch apretado. Informa `t_vuelta_ms` | | |
| 3 | Marcar la posición del eje con un trazo y hacer `vuelta adu=1 n=20` | Termina siempre en el mismo lugar (±2°, a ojo). Anotar el desvío | | |
| 4 | Osciloscopio: CH1 en el switch y CH2 en GPIO 25 (PWM) | Del flanco del switch al PWM en 0: **≤ 10 ms** en 20 de 20 vueltas (§3.4). Anotar el máximo | | |
| 5 | Ajustar `motor_pwm_pct` hasta 4,3 s por vuelta (con carga, si hay casete) | Anotar el PWM que da 4,3 s | | |
| 6 | Prueba 36: `vuelta adu=1 n=50` con el PWM del paso 5 | Duraciones dentro de 4,3 ± 0,4 s | | |
| 7 | `config regulacion_vuelta=true`, bajar la fuente del motor de 12 a 11 V y `vuelta adu=1 n=30` | Después de unas vueltas vuelve a 4,3 ± 0,4 s (prueba 36, segunda parte) | | |
| 8 | Girar el tambor a mano (o con `servicio.probar`) hasta dejarlo a mitad de vuelta y pulsar EN; después `estado` | `tambor_en_reposo: false`; el motor **no** se movió solo al arrancar | | |
| 9 | `reposo adu=1` | Completa la vuelta y frena en el reposo. Resultado `ok` con `t_vuelta_ms` < una vuelta | | |
| 10 | `reposo adu=1` otra vez | `ok` inmediato, sin movimiento | | |
| 11 | Durante `vuelta n=10`: `abortar` | El motor frena en el acto. Resultado `parcial` con las vueltas hechas | | |
| 12 | Durante `vuelta n=10`: pulsar EN | El motor se detiene (el reset apaga todo) | | |
| 13 | Durante `vuelta n=10`: `ping auto off` | A los 6 s, el motor frenado y `modulo.seguro` | | |
| 14 | Simulador: `vuelta`, `tambor.a_mitad` + `reposo` | Mismos resultados | | |

**Registro:** `docs/planes/validaciones/09_<fecha>.md`, con la tabla de las 50 duraciones y la captura del osciloscopio.

## 7. Terminado cuando

Los 14 pasos pasan. La prueba 36 queda aprobada con la maqueta (se repite con la ADU-L y el casete lleno).

## 8. Pendientes y riesgos

- B5 (12 V) y el L298N mal cableado: sin resolverlos, no se energiza.
- El freno dinámico con un sinfín autobloqueante puede ser innecesario. Si el paso 3 da bien solo con PWM a 0, simplificar.
- La caída de tensión del L298N (~2 V) reduce la velocidad: considerarla al ajustar el PWM (B9).
