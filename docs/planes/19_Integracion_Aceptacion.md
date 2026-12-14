# 19. Integración con 3 ADU y aceptación

## 1. Objetivo

El cajón del prototipo con tres ADU en el carro, con las **37 pruebas de aceptación** de §11.3 aprobadas. Es el hito 3 y el piloto del Hospital Maciel.

## 2. Dependencias y referencias

- **Depende de:** todos los planes anteriores.
- **Hardware:**
  - Cajón con 3 ADU (al menos propofol; fentanilo si se llega), cada una con casete, balanza, barrera, luz, Hall y solenoide.
  - Cerradura, pestillo y sensor de tope.
  - Luz del frente.
  - Carro con la Raspi y la UPS.
- **Referencias:**
  - Spec: §1, §11.3
  - Spec de software: §3.2 a §3.5 (flujo de pedido), §15 (energía)

## 3. Alcance

No hay órdenes nuevas. Integración:
- calibración de las 3 ADU;
- umbrales por ADU;
- niveles IR;
- verificación de diafonía;
- flujos completos desde la Raspi.

## 4. Tareas

### Firmware
- [ ] 3 módulos (decisión 004): `cajon=1` y `adu=1..3` en cada uno, `rol_cajon=true` solo en la ADU 1. Calibración de balanza y barrera por ADU. PWM por ADU para 4,3 s con el casete lleno.
- [ ] Diafonía IR: con las 3 barreras encendidas a la vez, cada puerto ocupado se sigue leyendo ocupado (mapa v0.3 §3).
- [ ] Revisión del uso de CPU y RAM con todo activo: tiempo del ciclo principal, cola de eventos, buffers.

### Simulador
- [ ] Configuración del cajón del prototipo (3 ADU con sus presentaciones y pesos), como escenario por defecto para el equipo de la app.

### Raspi
- [ ] Orquestación de un pedido multi-ADU dentro del cajón (de izquierda a derecha) y, con un segundo cajón (o el simulador como cajón 2), pre-despacho con un cajón abierto por vez (sw §3.4).
- [ ] Escenario de corte de energía: `modulo.seguro` cuando la UPS informa unos 5 minutos de batería, y verificación de gramos contra gramos al volver (sw §15.2). Con la UPS real si está, o simulando su señal.
- [ ] Informe de aceptación generado desde el registro: cada prueba con su evidencia (`op`, eventos y resultado).

## 5. Pruebas automáticas

Regresión completa: `pio test -e native`, `pytest` y los escenarios del simulador para todas las funcionalidades.

## 6. Validación manual: las 37 pruebas

**Preparación:**
- Cajón montado en el carro.
- 3 ADU calibradas.
- Casetes con unidades de prueba (propofol de 20 mL y etomidato).
- Consola con `--log aceptacion.jsonl`.
- Planilla firmada.

Se ejecutan **todas** en el carro, aunque ya hayan pasado en banco. Después de cualquier corrección, se repiten las afectadas.

| # | Prueba (§11.3) | Primera validación | ✔/✘ | Evidencia (op / seq) |
|---|---|---|---|---|
| 1 | 100 entregas consecutivas (5 cargas de 20), de a una y de a varias | Plan 15 | | |
| 2 | Reenviar una orden de entrega con el mismo `op` | 05, 15 | | |
| 3 | Desconectar el controlador durante una entrega | 05, 15 | | |
| 4 | Reiniciar el módulo en mitad de un giro | 10, 15 | | |
| 5 | Frenar el tambor durante el giro (**con una pinza**) | 10 | | |
| 6 | Desenchufar el motor y ordenar una entrega | 10 | | |
| 7 | Ordenar una entrega con el puerto ocupado | 15 | | |
| 8 | Entrega de 2 sin retirar la primera | 15 | | |
| 9 | Entrega de 3 con el cajón cerrado al empezar | 15 | | |
| 10 | Entrega de 2 con color | 15 | | |
| 11 | `cajon.led` en parpadeo y después apagado | 12 | | |
| 12 | Tapar, destapar y volver a tapar el haz durante un mismo giro | 15 | | |
| 13 | Casete vacío: ordenar una entrega | 15 | | |
| 14 | Frenar la pila para forzar una vuelta vacía | 15 | | |
| 15 | Sacar una unidad del casete con la llave, en reposo | 17 | | |
| 16 | Manipular el casete sin parar durante 15 s | 17 | | |
| 17 | Accionar a mano el microswitch del tambor en reposo | 17 | | |
| 18 | Abrir el cajón sin orden previa | 07 | | |
| 19 | `cajon.abrir` parcial y total con el tope instalado | 13 | | |
| 20 | Desconectar el sensor de tope con el cajón cerrado | 07 | | |
| 21 | Forzar el cajón más allá del tope con una orden parcial | 13 | | |
| 22 | `adu.vaciar` con 5 unidades | 16 | | |
| 23 | Insertar un casete cargado; repetir con una calza de 3 mm | 14, 16 | | |
| 24 | `adu.liberar_casete` sin sacar el casete | 14 | | |
| 25 | Levantar el casete con la traba puesta y sin orden | 14 | | |
| 26 | Pesar 20 veces un mismo patrón | 08 | | |
| 27 | Dos órdenes de movimiento simultáneas a ADU distintas | 05 | | |
| 28 | Cortar la alimentación con la cerradura energizada | 06, 13 | | |
| 29 | Barrera: propofol y etomidato, dos orientaciones, ±2 mm, 50 veces | 11 | | |
| 30 | Barrera con luz fuerte y las luces encendidas en blanco | 11, 12 | | |
| 31 | Desconectar el emisor; el receptor; receptor a masa | 11 | | |
| 32 | Dos ADU pegadas: sin diafonía | 11 | | |
| 33 | `servicio.calibrar_puerto` 5 veces seguidas | 11 | | |
| 34 | 20 aperturas sin leer y después `eventos.pendientes` | 03, 07 | | |
| 35 | `modulo.seguro` por orden | 05 | | |
| 36 | 50 vueltas con el casete lleno: 4,3 ± 0,4 s; con regulación a 11 V | 09 | | |
| 37 | Actualizar el firmware desde la Raspi con el cajón cerrado | 18 | | |

**Pruebas de integración adicionales (no están en §11.3):**

| # | Prueba | Resultado esperado | ✔/✘ |
|---|---|---|---|
| I1 | Pedido de 2 ADU del mismo cajón (sw §3.2, paso 6) | Se despacha de izquierda a derecha con el cajón abierto, sin cerrar entre ADU | |
| I2 | Pedido de 2 cajones (con el simulador como cajón 2) | Pre-despacho del segundo con el cajón cerrado; un solo cajón abierto por vez | |
| I3 | Corte de energía: aviso de 5 minutos de la UPS → `modulo.seguro` → corte → vuelta | Todo trabado; al volver, verificación de gramos contra gramos | |
| I4 | 8 horas en reposo con la consola conectada (una noche) | Sin eventos falsos de peso ni de puerto. Anotar la deriva | |

**Registro:**
- `docs/planes/validaciones/19_<fecha>.md`;
- planilla de aceptación firmada por Synexia;
- `aceptacion.jsonl` adjunto.

## 7. Terminado cuando

Synexia acepta las 37 pruebas (y las I1 a I4 acordadas).

## 8. Pendientes y riesgos

- Disponibilidad de la ADU de fentanilo (opcional según §1).
- Las pruebas 29 y 30 en el carro real pueden diferir del cupón (reflejos de la caja). Hacer la calibración IR con la ADU montada.
- Seguridad de producción (§12.13) y RS-485 (§12.12): fuera de este hito.
