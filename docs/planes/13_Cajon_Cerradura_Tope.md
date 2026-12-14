# 13. Cajón: cerradura y tope

## 1. Objetivo

Abrir el cajón por orden según §7.5:
- **parcial:** solo la cerradura; el tope frena a unos 110 mm;
- **total:** cerradura + pestillo del tope.

Siempre con vencimiento, con cerradura por pulso o por nivel, y con el corte del pestillo apenas pasa el tope.

**Al terminar:** la Raspi abre el cajón y los eventos de apertura salen como `solicitado:true`.

## 2. Dependencias y referencias

- **Depende de:** 06, 07
- **Hardware:**
  - Cerradura de 12 V y pestillo Adafruit 1512 de 12 V (por llegar).
  - MOSFET con diodo para cada uno (mapa v0.3: cerradura en GPIO 23, pestillo en GPIO 17), en el módulo de la ADU 1 con `rol_cajon`.
  - Microswitches del cajón y del tope del plan 07.
  - **Hasta que lleguen:** LED o el relé del kit en lugar de cerradura y pestillo.
- **Referencias:**
  - Spec: §3.2, §5 (`cajon.abrir`), §7.5, §9.5, §9.12, §10
  - Protocolo detallado: §2.5
  - Pruebas de aceptación 19, 21 y 28

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `cajon.abrir{modo:"parcial"|"total", ttl_s}` (larga *(propuesta, C7)*) |
| Resultado | `ok` con `abierto:true`, o `parcial` + `vencida` si no se abrió dentro de `ttl_s` |
| Eventos | `cajon.abierto`/`cerrado`/`paso_tope` con `solicitado` correcto |
| Motivos | `parametro_invalido` (`ttl_s` > máximo), `ocupado` |
| Parámetros | `cerradura_modo`, `cerradura_pulso_ms`, `ttl_max_cerradura_s`, `tope_presente`, `sensor_tope_presente`, `tope_max_ms` |
| Estado | `tope` (`puesto`/`liberado`/`no_presente`) |

## 4. Tareas

### Firmware: lógica (`argos_core/cajon`)
- [ ] **Parcial:** energizar la cerradura (por pulso de `cerradura_pulso_ms` o por nivel) hasta `cajon.abierto` o hasta vencer `ttl_s`. El tope no se energiza.
- [ ] **Total:** cerradura y, si `tope_presente`, pestillo hasta "pasó el tope" o hasta `tope_max_ms`; apenas pasa, se corta el pestillo. Sin sensor de tope, se corta por tiempo.
- [ ] Sin tope presente: los dos modos liberan solo la cerradura.
- [ ] **Apertura vigente:** desde la orden hasta abrir o vencer. Hace que `cajon.abierto` y `paso_tope` salgan con `solicitado:true`. "Pasó el tope" con una apertura `parcial` vigente → `solicitado:false`.
- [ ] Rechazar `ttl_s` > `ttl_max_cerradura_s`. Vigilante §9.12 sobre cerradura y pestillo.
- [ ] **Concurrencia:** `cajon.abrir` usa la ranura de apertura implementada en el plan 05 (Prot. §3): no ocupa la ranura de movimiento del tambor, porque §7.5 la pide mientras el tambor entrega. Una segunda apertura con otra vigente → `ocupado`. Agregar a la validación: `servicio.espera ms=10000 adu=1` y, durante la espera, `abrir modo=parcial ttl=10` → aceptada.

### Firmware: driver
- [ ] Compuertas de los MOSFET de la cerradura (GPIO 23) y del pestillo (GPIO 17), con pull-down. Solo con `rol_cajon`; sin el rol, `cajon.abrir` → `no_soportada`.
- [ ] **Raspi:** las órdenes `cajon.*` van al módulo con `rol_cajon` del cajón, aunque la entrega en curso sea de otra ADU (decisión 004).

### Simulador
- [ ] Cajón virtual con cerradura y tope:
  - `sim usuario.abrir_cajon` solo funciona si la cerradura está liberada (o si se fuerza con `forzar=true`);
  - el cajón se frena en el tope si el pestillo no está energizado.

### Raspi
- [ ] Consola: `abrir modo=parcial ttl=30`, `abrir modo=total ttl=10`.
- [ ] El controlador marca la apertura vigente para interpretar los eventos (doble control con el `solicitado` del módulo).

## 5. Pruebas automáticas

**Firmware:**
- Parcial y total, con y sin tope presente, con y sin sensor de tope.
- Pulso o nivel.
- Vencimiento con resultado `vencida`.
- `solicitado` en cada combinación.
- El pestillo nunca pasa `tope_max_ms`.

## 6. Validación manual

**Preparación:**
- **Fase A (ya):** LED en lugar de la cerradura y del pestillo. Microswitches a mano para "cajón cerrado" y "pasó el tope".
- **Fase B:** cerradura y pestillo reales montados en el carro o en una maqueta.

**Seguridad:**
- El pestillo es de uso intermitente: no forzar tiempos largos.
- Medir la temperatura de la cerradura en el paso de 30 s.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | `config tope_presente=true sensor_tope_presente=true cerradura_modo=nivel` y `abrir modo=parcial ttl=30` | La cerradura se energiza y el pestillo **no** | | |
| 2 | Soltar el switch "cajón cerrado" (abrir) | `cajon.abierto{solicitado:true}`; la cerradura se corta; resultado `ok` | | |
| 3 | `abrir modo=parcial ttl=10` sin abrir | A los 10 s se corta la cerradura; resultado `parcial` + `vencida` | | |
| 4 | `abrir modo=total ttl=10`, abrir y después accionar "pasó el tope" | El pestillo se energiza y se corta al pasar el tope; `cajon.paso_tope{solicitado:true}` | | |
| 5 | `abrir modo=total` sin pasar el tope | El pestillo se corta a los 10 s (`tope_max_ms`) aunque la orden siga vigente | | |
| 6 | Prueba 21: `abrir modo=parcial`, abrir y forzar "pasó el tope" | `cajon.paso_tope{solicitado:false}` | | |
| 7 | `abrir modo=parcial ttl=60` | `parametro_invalido` (máximo 30) | | |
| 8 | `config cerradura_modo=pulso cerradura_pulso_ms=500` y `abrir modo=parcial ttl=30` | La cerradura recibe un pulso de 500 ms | | |
| 9 | `config tope_presente=false` y `abrir modo=total` | Solo se libera la cerradura | | |
| 10 | **Fase B** – Prueba 19: con la cerradura y el pestillo reales, parcial y total | En parcial el cajón se frena en el tope; en total pasa y se emite `cajon.paso_tope`. El pestillo nunca queda energizado más de su máximo | | |
| 11 | **Fase B** – Prueba 28: cortar la alimentación con la cerradura energizada | Todo queda trabado; al volver, arranque limpio con la causa del reinicio | | |
| 12 | **Fase B**: `abrir modo=parcial ttl=30` sin abrir. Medir la temperatura de la cerradura al final | Dentro de su hoja de datos (punto abierto §12.2) | | |
| 13 | Simulador: abrir con y sin liberar, y tope | Mismos eventos | | |

**Registro:** `docs/planes/validaciones/13_<fecha>.md`. Indicar si se hizo en fase A o en fase B.

## 7. Terminado cuando

- Fase A: pasos 1 a 9 y 13.
- Fase B: pasos 10 a 12 con el hardware real. Pruebas 19, 21 y 28 aprobadas.

## 8. Pendientes y riesgos

- §12.2 y B11: si la cerradura abre por pulso o por nivel, si traba sin corriente y su polaridad. Si es por nivel, cuánto puede quedar energizada.
- §12.3: montaje del pestillo y de la leva del tope.
- Ranura propia de `cajon.abrir` (Prot. §3, propuesta): confirmar con Synexia junto con el anexo del hito 1.
