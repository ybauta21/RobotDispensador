# Argos: plan general de desarrollo incremental (firmware + Raspi)

Armado el 12/12/2026. Orquesta los planes `01` a `19` de esta carpeta. CONFIDENCIAL.

**Fuentes**
- Spec de firmware v1.5 ("§")
- Spec funcional de software v2.3 ("sw §")
- `Argos_Protocolo_Detallado_v0.2` ("Prot. §")
- `Argos_Diseno_Firmware_v0.2`
- `Argos_Mapa_Pines_v0.3` (MVP; la v0.2 queda como variante de un ESP32 por cajón)
- `docs/decisiones/003` y `004`

Este plan reemplaza el orden por etapas de `Argos_Plan_Desarrollo_v1.5` (simulador primero) por un orden **funcionalidad por funcionalidad, probada en el hardware**. La lista de requisitos de ese plan sigue siendo válida como referencia.

**Decisión 004 (13/12/2026): un ESP32 por ADU en el MVP.** Cada módulo controla una ADU; el de la ADU 1 maneja además el cajón (`rol_cajon`). Cada módulo es un USB propio en la Raspi, y la Raspi coordina las ADU de un mismo cajón. Se aparta de la spec v1.5 y falta acordarlo con Synexia.

## 1. Enfoque

**Rebanadas verticales.** Cada plan entrega una funcionalidad completa y usable de punta a punta:

```
Raspi: consola / controlador  ⇄  protocolo NDJSON+CRC  ⇄  ESP32: lógica (HAL) ⇄ driver ⇄ hardware
                                                        ⇄  Simulador: misma lógica ⇄ HAL virtual
```

Cada plan incluye los cuatro frentes:

| Frente | Qué se hace en cada plan |
|---|---|
| **Firmware: lógica** | Órdenes, eventos y secuencias en C++ portable, sobre interfaces HAL. Con pruebas unitarias en PC (`pio test -e native`) |
| **Firmware: driver** | La implementación ESP32 del HAL para ese hardware (`hal_esp32`) |
| **Simulador** | La implementación virtual del HAL (`hal_virtual`) y las fallas que se pueden provocar de esa funcionalidad. Al terminar los planes, el simulador del hito 1 está completo |
| **Raspi** | Lo que el controlador necesita para usar la funcionalidad: cliente, manejo de eventos, registro, y comandos de la **consola de pruebas** |

**Regla de avance:** un plan se cierra cuando pasa su validación manual en el hardware (o en el simulador, si el hardware todavía no llegó; queda anotado). Se avanza al siguiente recién entonces.

**Alcance de la Raspi en estos planes:** solo la capa de controlador que habla con los módulos, más la consola. La app clínica de la spec v2.3 (pantallas, usuarios, backend, portal) queda fuera. Esta capa es la base sobre la que se construye esa app.

## 2. Arquitectura de código objetivo

### Firmware (`firmware/esp32-dispensador/`)

```
platformio.ini          envs: esp32dev (placa), native (pruebas), sim (ejecutable simulador)
lib/argos_core/         lógica portable, sin Arduino.h
  protocolo/            NDJSON, CRC-16, parseo y armado de mensajes
  operaciones/          op, una operación por módulo, abortar, tabla de aceptación
  eventos/              cola con seq, ack, pendientes
  config/               parámetros §10, esquema y validación
  seguridad/            señal de vida, estado seguro, tiempos máximos §9.12
  adu/ cajon/ entrega/ vigilancia/ ...   secuencias §7 (se suman plan a plan)
lib/hal/                interfaces: Transporte, Reloj, Almacen, Salidas, Entradas, Motor, Balanza, Barrera, Luces
src/                    main.cpp + hal_esp32/ (drivers reales)
sim/                    main_sim.cpp + hal_virtual/ (modelo físico + canal de control de fallas)
test/                   pruebas unitarias native
```

### Raspi (`raspi/src/dispensador/`)

```
placas/                 comunicación con los módulos
  transporte.py         serie (pyserial) y TCP (simulador), DTR/RTS inactivas; un transporte por módulo
  ndjson.py             framing + CRC-16 (mismos vectores de prueba que el firmware)
  cliente.py            lector único, cruce por op, timeout de 500 ms + 3 reintentos (Prot. §8.2)
  eventos.py            seq, huecos, duplicados, ack periódico (Prot. §8.3)
  supervisor.py         ping cada 2 s, arranque_id, estado tras arranque, módulo sin respuesta
  modulos.py            descubrimiento (cajon, adu) → puerto, coordinación de movimientos por cajón
registro/               registro local append-only (SQLite + encadenamiento de hash) de órdenes y eventos
modelos/                tipos pydantic de órdenes, respuestas y eventos
config/                 carros, cajones y módulos por ADU (YAML)
consola/                consola de pruebas interactiva (sirve también en PC: entregable §11.1)
api/                    FastAPI: /health y, más adelante, endpoints de diagnóstico
```

`raspi/sim/` (placeholder del simulador en Python) se elimina en el plan 01: el simulador es el firmware compilado para PC.

### Consola de pruebas (definida en el plan 02, usada en todas las validaciones)

```
python -m dispensador.consola --serie COM5            # o /dev/ttyUSB0 en la Raspi
python -m dispensador.consola --serie COM5 --serie COM6 --serie COM7   # un módulo por ADU
python -m dispensador.consola --tcp localhost:7011 --tcp localhost:7012 --tcp localhost:7013   # simulador, cajón de 3 ADU
> ping
> estado
> adu.peso adu=1 muestras=20                          # cualquier orden: nombre + k=v
> crudo {"op":"x1","cmd":"ping","cajon":1}            # línea cruda, sin CRC, para probar errores
> sim falla.atasco adu=1                               # canal de control del simulador
```

La consola genera `op`, agrega `cajon` y CRC, rutea cada orden al módulo de su ADU (`cajon.*` al de la ADU 1), muestra respuestas y eventos con color y hora, y confirma eventos automáticamente (se puede desactivar con `ack off`).

## 3. Mapa de planes

| # | Plan | Depende de | Hardware para validar | Disponible hoy | Pruebas de aceptación (§11.3) | Hito |
|---|---|---|---|---|---|---|
| 01 | Base del proyecto y entorno | – | ESP32 por USB | Sí | – | H1 |
| 02 | Comunicación, ping y consola | 01 | ESP32 por USB | Sí | – | H1 |
| 03 | Cola de eventos y registro local | 02 | ESP32 por USB | Sí | 34 | H1 |
| 04 | Configuración persistente | 02 | ESP32 por USB | Sí | – | H1 |
| 05 | Operaciones, estado y estado seguro | 03, 04 | ESP32 por USB | Sí | 2, 3, 27, 35 | H1 |
| 06 | Salidas seguras y modo servicio | 05 | ESP32 sin el MCP (recableado mapa v0.3), LED de prueba, relé | Sí, **tras corregir el kit** | 28 (parcial) | H2 |
| 07 | Entradas: tambor, cajón y tope | 06 | Microswitches KW12 | Sí | 18, 20 | H2 |
| 08 | Balanza | 05 | HX711 y célula del kit, patrón | Sí | 26 | H2 |
| 09 | Motor y vuelta del tambor | 06, 07 | N20, L298N, 12 V, microswitch | Sí, **tras corregir el L298N** | 36 | H2 |
| 10 | Atasco y fuera de servicio | 09 | Ídem 09 | Sí | 4, 5, 6 | H2 |
| 11 | Barrera IR del puerto | 06 | TSAL4400, TSSP4038/58038, 74AHCT125, cupón | **No** (§11.2) | 29 a 33 | H2 |
| 12 | Luces del puerto y del frente | 04 | 2 tiras SK6812 | **No** | 11 | H2 |
| 13 | Cajón: cerradura y tope | 06, 07 | Cerradura 12 V, pestillo 12 V | **No** (se valida antes con LED o relé) | 19, 21, 28 | H2 |
| 14 | Casete: Hall y traba | 06, 08 | DRV5032 + imán, solenoide 24 V | **No** (solenoide B1) | 23, 24, 25 | H2 |
| 15 | Entrega de unidades | 08 a 12 | ADU-L o "ADU de banco" | Parcial | 1, 7, 8, 9, 10, 12, 13, 14 | H2 |
| 16 | Vaciado y ciclo de reposición | 13, 14, 15 | ADU-L completa | No | 22, 23 | H2 |
| 17 | Vigilancia en reposo | 07, 08, 11 | Ídem | Parcial | 15, 16, 17 | H2 |
| 18 | Diagnóstico, contadores y actualización de firmware | 05 a 17 | Raspi + módulo | Sí (por partes) | 37 | H2 |
| 19 | Integración con 3 ADU y aceptación | todos | Cajón de 3 ADU en el carro, 3 ESP32 y hub USB | No | las 37 | H3 |

### Orden de ejecución recomendado

```
01 → 02 → 03 → 04 → 05            (solo ESP32 por USB: hito 1 en su parte lógica)
           ↓
          06 → 07 → 09 → 10        (kit actual, tras la corrección eléctrica)
           ↓    ↓
          08    └→ 13 (con LED/relé hasta que llegue la cerradura)
           ↓
   11, 12, 14 apenas llegue el material (independientes entre sí)
           ↓
          15 → 16 → 17 → 18 → 19
```

**Paralelizable:** 08 con 06/07. 11, 12 y 14 entre sí. El simulador avanza con cada plan, así el equipo de la app puede integrar desde el plan 05.

### Hitos de la spec

| Hito (§11.1) | Se cumple al cerrar |
|---|---|
| **H1** (sin hardware): protocolo cerrado, simulador, consola | 05 para el núcleo. El simulador queda completo para todas las funcionalidades al cerrar 17, porque cada plan suma su parte. El anexo JSON (Prot. v0.2 + JSON Schema) se entrega con el 05 y se actualiza en cada plan |
| **H2** (una ADU en banco): firmware, pines, circuitos, instrucciones | 18 |
| **H3** (cajón de 3 ADU): 37 pruebas aprobadas | 19 |

Si Synexia exige el H1 completo antes de tocar hardware, se adelanta el simulador de los planes 06 a 17. Las tareas de "Simulador" de cada plan son independientes del driver, así que se pueden hacer primero.

## 4. Convenciones comunes a todos los planes

### Estructura de cada plan

1. Objetivo y qué queda funcionando
2. Dependencias, hardware y referencias
3. Alcance de protocolo: órdenes, eventos, parámetros
4. Tareas de firmware (lógica y driver), de simulador y de Raspi (con casillas)
5. Pruebas automáticas
6. **Validación manual:** preparación, seguridad, pasos con resultado esperado y casilla de pasó/no pasó, y registro
7. Terminado cuando
8. Pendientes con Synexia y riesgos

### Formato de la validación manual

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|

Al terminar cada validación se completa el **registro de la sesión**:

```
Plan NN — fecha — versión de firmware (ping) — commit — hardware usado — resultado (pasó / pasó con observaciones / no pasó) — observaciones
```

Las sesiones se guardan en `docs/planes/validaciones/NN_AAAA-MM-DD.md`.

### Seguridad en el banco (aplica a todos los planes con hardware)

- **No enchufar el kit** hasta corregir lo que señala `Argos_Relevamiento_Kit.md`:
  - L298N alimentado con 24 V en el borne de +5 V y con el jumper puesto;
  - fuente sin tierra;
  - masa común faltante;
  - jumper del relé en Low.
- **Antes del plan 06,** completar la `Argos_Planilla_Mediciones_E0.md`.
- Cambiar cables siempre con todo desenchufado. La fuente tiene 220 V en sus borneras.
- El tambor y los motores se frenan **solo con una pinza o un freno mecánico, nunca con los dedos**.
- Solenoides y cerraduras: medir la temperatura en las pruebas de tiempo máximo.

### Versionado

- El firmware informa su versión en `ping` (`fw`) y la del protocolo (`protocolo`). Cada plan cerrado sube el menor (`0.NN.0`).
- La Raspi expone `__version__` en `/health` y en la consola.
- Cada plan cerrado se commitea en su rama y se integra a `main` por PR.

### Definición de terminado (todos los planes)

- Pruebas automáticas en verde: `pio test -e native` y `pytest`.
- Validación manual pasada y registrada.
- Simulador con la funcionalidad y sus fallas.
- `Argos_Protocolo_Detallado` y el JSON Schema al día si cambió algún mensaje.
- Sin parámetros fijos en el código (§10).

## 5. Pendientes con Synexia que bloquean planes

| Plan | Pendiente |
|---|---|
| Todos | Aprobación de la decisión 004 (un ESP32 por ADU) y envío de 3 ESP32, hub USB y un L298N por ADU (mapa v0.3 §5) |
| 05, 19 | Pruebas que esperan `ocupado` con dos ADU del mismo cajón: con la decisión 004 el rechazo lo hace la Raspi, no el módulo. Acordar cómo se evalúan |
| 06 | Corte general en el equipo final (B2 ya no hace falta sin expansores). En el banco, corte general con el relé |
| 09, 10 | 12 V del kit (B5); reemplazo del L298N mal cableado |
| 11 | Envío de TSAL4400, TSSP4038/58038 y cupón; receptor y modo (§12.1) |
| 12 | Tiras SK6812; fuente de 5 V (B10) |
| 13 | Cerradura (pulso o nivel, polaridad: B11, §12.2); pestillo y leva (§12.3) |
| 14 | Solenoide de 24 V (B1); Hall DRV5032 con imán |
| 15, 16 | ADU-L con casete y ampollas de prueba (§11.2) |
| 02 en adelante | Aprobación de la decisión 003 (CRC, reintentos) y del formato de colores |
| 02 | Causa `reinicio_externo` de §6: el ESP32 clásico no distingue el botón EN de un encendido; se informa `encendido` (Prot. §6) |
| 05, 13, 15 | Ranura propia de `cajon.abrir`, compatible con un movimiento en curso, como pide §7.5 (Prot. §3). Sin eso, la prueba 9 no puede pasar |
| 18 | `modulo.diagnostico` durante un movimiento: se atiende, con la última autoprueba de la barrera que entrega (Prot. §3) |
| Todos | Con este orden, el H1 completo (simulador de todas las funcionalidades) recién llega con el plan 17. Acordar la fecha del H1 o adelantar las tareas de simulador de 06 a 17 (§3) |
