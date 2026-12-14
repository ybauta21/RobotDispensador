# 07. Entradas: tambor, cajón y tope

## 1. Objetivo

Leer de forma confiable los microswitches (reposo del tambor, cajón cerrado, "pasó el tope") e informar todo cambio como evento, con `solicitado`.

**Al terminar:**
- La Raspi registra cada apertura y cierre del cajón.
- `estado` muestra las entradas.
- El tambor se lee por interrupción (base del freno en ≤ 10 ms del plan 09).

## 2. Dependencias y referencias

- **Depende de:** 06
- **Hardware:**
  - 3 microswitches KW12 del kit: tambor ADU 1, cajón cerrado, pasó el tope.
  - Pull-up externos de 10 kΩ en GPIO 34 (tambor), 39 (cajón cerrado) y 36 (pasó el tope): son pines solo de entrada, sin pull-up interno.
  - Módulo de la ADU 1 con `rol_cajon = true` (las señales del cajón solo existen ahí, decisión 004).
- **Referencias:**
  - Spec: §3.1, §3.2, §6 (`cajon.*`), §7.5 (sensor de tope), §9.11, §10 (antirrebote, `cajon_abierto_s`)
  - Mapa de pines v0.3 §1 y §2
  - Pruebas de aceptación 18 y 20

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Eventos | `cajon.abierto`, `cajon.cerrado` (S), `cajon.paso_tope` (S), `cajon.abierto_excedido{abierto_ms}`, `error{codigo:"tope_incoherente"}` |
| Estado | `cajon_estado` (`cerrado`/`abierto`/`pasado_tope`), `tambor_en_reposo` por ADU |
| Parámetros | `antirrebote_ms`, `cajon_abierto_s`, `sensor_tope_presente` |
| `servicio.probar` | Entradas `tambor`, `cajon`, `tope` |

`solicitado` se calcula contra las órdenes vigentes. Hasta el plan 13 no hay `cajon.abrir`, así que todo sale con `solicitado:false`. La lógica queda preparada.

## 4. Tareas

### Firmware: lógica
- [ ] `Entradas` con antirrebote por tiempo (estable durante `antirrebote_ms`) y detección de flancos.
- [ ] Cajón:
  - flanco → `cajon.abierto`/`cerrado`, con `solicitado` = hay una apertura vigente;
  - temporizador de abierto excedido, que se emite una vez por apertura.
- [ ] Tope (con `sensor_tope_presente = true`):
  - contacto NC abierto → "pasó el tope";
  - si "pasó" con el cajón cerrado → `error` + `tope_incoherente` y **no** se informa apertura;
  - `cajon.paso_tope` con `solicitado` = hay una orden `total` vigente.
- [ ] Marca de tiempo del **último movimiento del cajón** (la usa `adu.peso_cambio` en el plan 17). Solo en el módulo con `rol_cajon`; para las otras ADU la Raspi la calcula con los eventos `cajon.*`.
- [ ] Tambor: estado de reposo por ADU, guardado para `estado`. El evento `adu.tambor_movido` llega en el plan 17.

### Firmware: driver
- [ ] Interrupción por cambio en GPIO 34 (tambor): la ISR guarda la marca de tiempo del flanco y avisa a la tarea; mide la latencia.
- [ ] Las demás entradas (39 cajón cerrado y 36 tope, solo con `rol_cajon`) se leen por consulta cada 10 ms.
- [ ] Sin `rol_cajon`, las entradas del cajón no se leen y `cajon_estado` va en `null`.

### Simulador
- [ ] Entradas virtuales. Canal de control: `sim usuario.abrir_cajon`, `usuario.cerrar_cajon`, `falla.tope_cortado`, `usuario.forzar_tope`.

### Raspi
- [ ] Manejador de eventos del cajón: registro, y estado del cajón en memoria (`abierto`/`cerrado`/`pasado_tope`), tomado del módulo con `rol_cajon`. Guarda la hora del último movimiento del cajón para las otras ADU (plan 17).
- [ ] Alerta interna "apertura no solicitada" cuando llega `solicitado:false`. En la consola se ve resaltada.
- [ ] Consola: `cajon` (estado actual y último movimiento).

## 5. Pruebas automáticas

**Firmware:**
- Rebotes de 5 ms ignorados.
- Flanco estable informado una sola vez.
- "Pasó el tope" con el cajón cerrado → error sin apertura.
- `abierto_excedido` emitido una vez.

**Raspi:** clasificación de solicitado/no solicitado.

## 6. Validación manual

**Preparación:**
- Microswitch "cajón cerrado" en GPIO 39.
- "Pasó el tope" en GPIO 36, por el contacto NC.
- "Tambor ADU 1" en GPIO 34.
- `rol_cajon=true`.
- `config sensor_tope_presente=true cajon_abierto_s=15`.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Con el switch de cajón apretado (cerrado): `estado` | `cajon_estado: cerrado` | | |
| 2 | Soltar el switch de cajón | Un solo `cajon.abierto` con `solicitado:false` (prueba 18) | | |
| 3 | Apretarlo | Un solo `cajon.cerrado` | | |
| 4 | Accionar el switch de cajón 50 veces a mano, a distintas velocidades | Exactamente 50 `abierto` y 50 `cerrado`, alternados, sin dobles | | |
| 5 | Dejar el cajón abierto 16 s | Un `cajon.abierto_excedido` a los 15 s, uno solo | | |
| 6 | Con el cajón abierto, accionar "pasó el tope" (abrir el NC) | `cajon.paso_tope` con `solicitado:false` | | |
| 7 | Con el cajón cerrado, desconectar el cable del sensor de tope | `error{codigo:"tope_incoherente"}` y **ningún** `cajon.abierto` (prueba 20) | | |
| 8 | Accionar el switch del tambor | `estado` → `tambor_en_reposo` cambia. No hay evento todavía (llega en el plan 17) | | |
| 9 | Medir con el osciloscopio (o con el registro de latencia de la consola) el tiempo entre el flanco del switch del tambor y su detección | < 1 ms con pin directo (deja margen para el freno de ≤ 10 ms) | | |
| 10 | Prueba 34 con eventos reales: `ack off`, abrir y cerrar el cajón 20 veces, después `pendientes` y `ack on` | Llegan los 40 eventos en orden con su `seq`; con `ack` salen de la cola | | |
| 11 | `config sensor_tope_presente=false` y repetir el 7 | No hay error: el sensor se ignora | | |
| 12 | Simulador: `sim usuario.abrir_cajon`, `falla.tope_cortado` | Mismos eventos que en los pasos 2 y 7 | | |
| 13 | `config rol_cajon=false` y `estado` | `cajon_estado: null`; soltar el switch del cajón no genera eventos. Volver a `rol_cajon=true` | | |

**Registro:** `docs/planes/validaciones/07_<fecha>.md`.

## 7. Terminado cuando

Los 13 pasos pasan, y las pruebas 18, 20 y 34 quedan aprobadas en banco.

## 8. Pendientes y riesgos

- Cuál de los 4 microswitches del kit es cuál (`Relevamiento_Kit`): identificarlo en el paso 1 con `probar entrada=...`.
- La leva real del tope se diseña después (§12.3). Hasta entonces se simula con un microswitch a mano.
