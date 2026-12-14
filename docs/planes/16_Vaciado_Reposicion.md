# 16. Vaciado y ciclo de reposición

## 1. Objetivo

`adu.vaciar` (§7.3) y el ciclo completo del casete en el controlador (sw §11.2, §11.3):
1. vaciar;
2. comparar con el peso del casete vacío;
3. abrir el cajón total;
4. liberar;
5. retirar e insertar;
6. asentar;
7. verificar la carga;
8. retirar la tapa.

**Al terminar:** la consola guía una reposición de punta a punta con el hardware.

## 2. Dependencias y referencias

- **Depende de:** 13, 14, 15
- **Hardware:** ADU-L completa con casete, ampollas y tapa frontal de traslado; cajón con cerradura y pestillo.
- **Referencias:**
  - Spec: §5 (`adu.vaciar`), §7.3, §7.4
  - Spec de software: §6.3, §11.2 a §11.4
  - Pruebas de aceptación 22 y 23

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.vaciar{adu, color?}` (larga) |
| Resultado | Igual que `adu.entregar`. Termina en `ok` con dos vueltas vacías seguidas |
| Parámetros | `vueltas_vacias_vaciar` (2) |
| Usa | `cajon.abrir total`, `adu.liberar_casete`, `adu.peso`, `adu.casete_*`, `adu.peso_cambio` (retiro de la tapa) |

## 4. Tareas

### Firmware: lógica
- [ ] `adu.vaciar` = la secuencia de entrega sin cantidad: termina con `vueltas_vacias_vaciar` vueltas vacías **seguidas**. Una entrega en el medio reinicia la cuenta.
- [ ] Resultado `ok` con `entregadas` y `peso_final_g`.

### Simulador
- [ ] Casete con tapa: la tapa suma su peso hasta `sim usuario.retirar_tapa adu=1`.
- [ ] Ampolla rota: `sim falla.ampolla_rota adu=1` (residuo menor que una unidad que no sale).

### Raspi (controlador)
- [ ] Datos de catálogo mínimos para estas pruebas (los define la app; acá van en YAML): peso del casete vacío por tamaño de ADU, peso de la tapa, peso unitario y tolerancia de la presentación de prueba, y carga máxima.
- [ ] Flujo `reponer(adu)` (sw §11.2):
  1. si quedan unidades (peso), `adu.vaciar`;
  2. comparar el peso final con el casete vacío ± tolerancia (si queda un residuo menor que una unidad → posible ampolla rota, sw §11.4);
  3. `cajon.abrir total`;
  4. `adu.liberar_casete`;
  5. esperar `casete_ausente` y después `casete_presente` + `casete_asentado`;
  6. pedir el lote y la cantidad;
  7. verificar contra el peso;
  8. pedir el retiro de la tapa y verificarlo por `adu.peso_cambio` (baja igual al peso de la tapa);
  9. LED verde fijo y ADU operativa.
- [ ] Consola: asistente `reponer adu=1`, que guía paso a paso con los mensajes de sw §11.2.

## 5. Pruebas automáticas

**Firmware:** vaciado con 0, 1 y 5 unidades; una entrega entre vueltas vacías reinicia la cuenta.

**Raspi:** flujo `reponer` contra el simulador:
- casete con unidades;
- carga que no coincide;
- tapa no retirada;
- ampolla rota.

## 6. Validación manual

**Preparación:** ADU-L en el cajón, casete con 5 ampollas y otro casete vacío, tapa de traslado, catálogo de prueba cargado.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Prueba 22: `vaciar adu=1` con 5 unidades, retirándolas a medida que salen | 5 entregadas, dos vueltas vacías seguidas y `ok`. Peso final igual al del casete vacío (± tolerancia) | | |
| 2 | `vaciar adu=1` con el casete vacío | Dos vueltas vacías y `ok`, `entregadas:0` | | |
| 3 | `reponer adu=1` con el casete con 3 unidades | El asistente vacía primero; no libera la traba mientras haya peso de ampollas | | |
| 4 | Continúa: casete vacío confirmado | Cajón total, liberación; el LED titila en verde lento | | |
| 5 | Retirar el casete e insertar el nuevo con la tapa puesta (prueba 23 con la ADU-L) | `casete_ausente{solicitado:true}`, `casete_presente`, `casete_asentado` con el peso | | |
| 6 | Declarar lote y cantidad correctos | "Carga verificada" (peso dentro de la tolerancia) | | |
| 7 | Repetir el 5 y el 6 declarando 2 unidades de más | Alarma "carga no coincide"; la ADU no se habilita | | |
| 8 | Retirar la tapa | `adu.peso_cambio` con una baja ≈ peso de la tapa. El asistente la confirma; LED verde fijo y ADU operativa | | |
| 9 | Ampolla rota (simulada con un peso extra menor que una unidad pegado al casete): `vaciar` | `ok` con dos vueltas vacías, pero el peso final queda por encima del vacío. El controlador lo marca como posible ampolla rota (sw §11.4) | | |
| 10 | Simulador: `reponer` con `falla.ampolla_rota` | Mismo resultado que en el paso 9 | | |

**Registro:** `docs/planes/validaciones/16_<fecha>.md`.

## 7. Terminado cuando

Los 10 pasos pasan. Las pruebas 22 y 23 quedan aprobadas con la ADU-L.

## 8. Pendientes y riesgos

- La lógica de catálogo, lote y tolerancias es de la app (sw §6). Acá se usa una versión mínima en YAML solo para validar el flujo del hardware.
- Peso de la tapa por tamaño de ADU: dato de Synexia.
