# 17. Vigilancia en reposo

## 1. Objetivo

Que todo cambio físico sin orden quede informado (§7.7, §9.11):
- tambor movido;
- peso cambiado o inestable;
- puerto;
- autoprueba periódica del sensor.

Es la base de las alarmas de integridad de la app (sw §17.2).

**Al terminar:** la Raspi recibe y registra cada evento de integridad con los datos que necesita para no dar falsas alarmas.

## 2. Dependencias y referencias

- **Depende de:** 07, 08, 11 (y 14 para el casete)
- **Hardware:** ADU de banco o ADU-L, con balanza, barrera, switch del tambor y del cajón.
- **Referencias:**
  - Spec: §6, §7.7, §8, §9.11
  - Spec de software: §3.6, §17.2
  - Pruebas de aceptación 15, 16 y 17

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Eventos | `adu.tambor_movido` (+ `adu.fuera_de_servicio{motivo:"tambor_movido"}`), `adu.peso_cambio{antes_g, ahora_g, desde_mov_cajon_ms}`, `adu.peso_inestable{duracion_ms}`, `adu.puerto_ocupado` / `adu.puerto_libre` (S=false) |
| Parámetros | `umbral_peso_cambio_g` (ADU), `peso_inestable_s`, `ir_autoprueba_s` |

## 4. Tareas

### Firmware: lógica (`argos_core/vigilancia`)
- [ ] Activa por ADU **solo sin operación en curso** en esa ADU.
- [ ] **Tambor:** cambio del switch → `tambor_movido` + fuera de servicio.
- [ ] **Peso:**
  - referencia = la última lectura estable;
  - una nueva lectura estable que difiere más que el umbral → `peso_cambio` con `desde_mov_cajon_ms` (marca del plan 07; `null` en un módulo sin `rol_cajon`), y pasa a ser la nueva referencia;
  - sin lectura estable durante más de `peso_inestable_s` → `peso_inestable`, una vez hasta volver a estable.
- [ ] **Suspensión:** mientras la ADU gira o tiene el solenoide energizado. Se retoma con la primera lectura estable posterior, que pasa a ser la nueva referencia (§7.7).
- [ ] **Puerto:** todo cambio fuera de una entrega sale con `solicitado:false`.
- [ ] **Autoprueba** cada `ir_autoprueba_s` con el puerto libre (plan 11).

### Simulador
- [ ] `sim usuario.sacar_unidad_con_llave adu=1` (baja de un peso unitario), `usuario.manipular adu=1 seg=15` (ruido grande), `usuario.mover_tambor adu=1`.

### Raspi
- [ ] Manejo de eventos de integridad:
  - `peso_cambio` con `desde_mov_cajon_ms` < 10000 → registrar sin alarma (sw §3.6). Si viene en `null` (módulo sin `rol_cajon`, decisión 004), la Raspi lo calcula con la hora del último evento `cajon.*` de ese cajón (plan 07);
  - en otro caso → alarma de integridad;
  - `tambor_movido` y `puerto_ocupado` no solicitado → alarma;
  - toda alarma va al registro inmutable.
- [ ] Umbral por ADU: el controlador lo calcula (por ejemplo, la mitad de una unidad de la presentación asignada) y lo envía con `config.escribir` al configurar la ADU.
- [ ] Consola: `alarmas` (lista de las alarmas de integridad recientes).

## 5. Pruebas automáticas

**Firmware:**
- Cambio por encima y por debajo del umbral.
- Inestable una sola vez.
- Suspensión durante el giro y nueva referencia después.
- Tambor movido → fuera de servicio.

**Raspi:** filtro de 10 s desde el último movimiento del cajón.

## 6. Validación manual

**Preparación:**
- ADU en reposo con el casete y unidades.
- `config adu=1 umbral_peso_cambio_g=3 peso_inestable_s=10`.
- Llave del casete (o acceso a las unidades en la maqueta).

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Prueba 15: con la ADU en reposo, sacar una unidad con la llave (con el cajón cerrado hace más de 10 s) | `adu.peso_cambio` con el peso anterior, el actual y `desde_mov_cajon_ms` > 10000. La Raspi levanta una alarma | | |
| 2 | Abrir y cerrar el cajón y, en seguida, apoyar 4 g sobre el casete | `peso_cambio` con `desde_mov_cajon_ms` < 10000. La Raspi lo registra **sin** alarma | | |
| 3 | Apoyar 2 g (por debajo del umbral) | Ningún evento | | |
| 4 | Prueba 16: manipular el casete sin parar durante 15 s | `adu.peso_inestable` **una sola vez** | | |
| 5 | Dejarlo quieto | Vuelve a estable (sin evento extra, o un `peso_cambio` si quedó distinto) | | |
| 6 | Prueba 17: accionar a mano el switch del tambor con la ADU en reposo | `adu.tambor_movido` y la ADU fuera de servicio | | |
| 7 | `entregar adu=1 cantidad=1` | Durante el giro no hay `peso_cambio` ni `tambor_movido`; al terminar se toma una nueva referencia | | |
| 8 | Fuera de una entrega, poner algo en el puerto | `adu.puerto_ocupado{solicitado:false}` → alarma en la Raspi | | |
| 9 | Dejar la ADU en reposo 5 minutos con la consola en `ack on` | Autoprueba cada 60 s, sin eventos falsos | | |
| 10 | Simulador: `sacar_unidad_con_llave`, `manipular`, `mover_tambor` | Mismos eventos | | |

**Registro:** `docs/planes/validaciones/17_<fecha>.md`.

## 7. Terminado cuando

Los 10 pasos pasan y las pruebas 15, 16 y 17 quedan aprobadas.

## 8. Pendientes y riesgos

- El movimiento del cajón mueve el peso entre 5 y 12 g (sw §3.6). Si el umbral de una presentación liviana (fentanilo, unos 5 g) es menor que ese ruido, la vigilancia depende del filtro de 10 s. Medir en el carro real.
- Deriva térmica de la célula: puede generar `peso_cambio` lentos en horas. Medir en el plan 19 durante una noche.
