# Contexto del proyecto — Argos (RobotDispensador)

> Actualizado el 11/12/2026 con las specs del cliente **Firmware Módulo Cajón v1.5** y **Funcional de Software v2.3** (10/12/2026). CONFIDENCIAL (NDA con Synexia).

## Qué es
**Argos**, de Synexia (Uruguay; responsable de producto Gastón Duarte): carro dispensador seguro de medicación hospitalaria (estupefacientes en block quirúrgico). Piloto: **Hospital Maciel**, cajón de 3 ADU (propofol y, si se llega, fentanilo).

Rol del desarrollador en este repo: **programador externo del firmware del módulo de cajón** (ESP32). La app del controlador queda fuera de ese encargo; se construye contra el simulador que entrega el firmware.

## Documentos fuente (`docs/componentes/`)
| Doc | Gobierna |
|---|---|
| `Argos_Especificacion_Firmware_Modulo_Cajon_v1.5.docx` (+ `.md` convertido) | **Vigente.** Interfaz con el módulo y firmware |
| `ARGOS_Especificacion_Funcional_Software_v2.3.docx` (+ `.md` convertido) | **Vigente.** App de la Raspi, backend y portal web |
| `Argos_Plan_Desarrollo_v1.5`, `Argos_Protocolo_Detallado_v0.2`, `Argos_Diseno_Firmware_v0.2`, `Argos_Mapa_Pines_v0.3` (MVP; la v0.2 es la variante de 1 ESP32 por cajón), `Argos_Relevamiento_Kit`, `Argos_Planilla_Mediciones_E0` | Docs de trabajo propios **al día con la v1.5** (11/12/2026). Lo marcado "(propuesta)" falta acordarlo con Synexia |
| `Argos_Especificacion_Firmware_Modulo_Cajon_v1.1.md`, `Argos_Observaciones_v1.1`, `Argos_Consultas_Synexia`, `*_v0.1`, `Plan_Desarrollo_v1.1` | Históricos (sobre la v1.1) |

Nota: la fw v1.5 cita la "funcional v2.1"; la vigente es la v2.3.

## Arquitectura
```
Backend + portal web (nube) ⇄ Controlador: Raspberry Pi + pantalla táctil (1 por carro)
                                   │ USB serie 115200 8N1, JSON por línea (después RS-485)
                                   ▼
                         Módulo de cajón: ESP32 DevKit 38 pines (spec: 1 por cajón; MVP: 1 por ADU)
                                   │ conector Micro-Fit de 16 vías por ADU
                                   ▼
                         ADU (hasta 6 por cajón, 3 en el prototipo; sin MCU) + casete removible
```
- **Regla de frontera:** el firmware no conoce drogas, pacientes, usuarios, permisos ni pesos de presentaciones. Solo conoce posiciones (cajón, ADU 1–6 de izq. a der.), gramos y tiempos. Las decisiones clínicas y de autorización las toma el controlador.
- La UPS (APC BR900MI, por USB) y el acelerómetro ADXL343 van al controlador, no al módulo.
- Sin energía, todo queda trabado: no hay apertura de emergencia (decisión de producto).

### Visión general del producto (`docs/arquitectura/Arquitectura general.txt`, nota propia)
Argos es un **ADM** (Automated Dispensing Machine) para blocks quirúrgicos. Cada ADM (máquina/carro) tiene **6 gavetas** (cajones) con **4 o 6 ADU** cada una.

| Componente | Dónde corre | Responsabilidades |
|---|---|---|
| **Argos-Firmware** | ESP32 | Controla el hardware, abre cajones, reporta estado a la Raspi, mantiene el hardware en estado seguro |
| **Argos-Raspi** | Raspberry Pi, una por ADM | Interfaz de la máquina. Habla con los ESP32 y controla el estado de cada ADU. Médicos/enfermeros piden medicación; encargados reponen. Sabe qué medicamento hay en cada ADU. Se configura desde Argos-Server y le reporta estado, medicamentos, cantidades y métricas |
| **Argos-Server** | Nube | Controlador de las ADM: configura, habilita/deshabilita. Gestiona médicos, encargados, turnos y accesos. Guarda los movimientos de cada máquina (trazabilidad). Alarma ante usos indebidos |
| **Argos-Frontend** | Nube (portal web) | Gestiona hospitales, blocks, médicos/enfermeros (retiran) y encargados (reponen). Busca ADM por hospital y block. Detalle de ADM y estado/unidades por ADU. Lista de ADM con alarmas. Muestra Raspi **huérfanas** (conectadas sin configuración), crea configuraciones y las asigna a una ADM, junto con hospital y block |

**Decisión MVP (13/12/2026, `docs/decisiones/004`): un ESP32 por ADU.** Se aparta de la fw v1.5 (un ESP32 por cajón con hasta 6 ADU); falta acordarlo con Synexia. Ya bajada a los docs de trabajo (mapa v0.3, protocolo y diseño v0.2 revisados, planes 00–19):
- **Rol de cajón:** el ESP32 de la ADU 1 maneja además cerradura, pestillo, cajón cerrado, "pasó el tope" y LED del frente. Mismo firmware; se activa con `rol_cajon` en NVS.
- **Enlace:** un USB por ESP32 (hub). La Raspi identifica cada módulo por `cajon`/`adu` en `ping`, no por el puerto. RS-485 después.
- **Protocolo:** se mantienen `cajon` + `adu`; las respuestas suman `adu`; `cantidad_adu` → `adu` + `rol_cajon`; motivo nuevo `no_soportada`; sin `i2c`/`expansores`.
- **Coordinación:** `ocupado` es por módulo; entre ADU del mismo cajón la Raspi no manda dos movimientos a la vez (y así gira un motor por vez). `desde_mov_cajon_ms` lo calcula la Raspi para las ADU sin el rol.
- **Riesgos:** diafonía IR entre ADU vecinas (verificar en banco); pruebas de aceptación de `ocupado` con ADU distintas.
- Las secciones de hardware de abajo describen la spec; en el MVP no hay MCP23017, PWM común ni SCK común (todo directo, mapa v0.3).

**Discrepancia abierta:** la nota dice 4 o 6 ADU por gaveta; la fw v1.5 dice hasta 6 (3 en el piloto).

## Hardware por ADU
- **Motor:** N20 12 V de 400 rpm, con sinfín autobloqueante 20:1 → L298N (IN1/IN2 por MCP23017 y un PWM común por cajón; gira un motor por vez). PWM inicial 70 %, objetivo 4,3 s/vuelta (14 rpm).
- **Reposo del tambor:** microswitch KW12 (un pulso por vuelta). Latencia del switch al freno ≤ 10 ms; si va por expansor, usar su interrupción.
- **Puerto:** barrera IR de paso a 38 kHz (emisor TSAL4400, receptor TSSP4038 o TSSP58038). Salida baja = libre, alta = ocupado; una falla se lee "ocupado". Portador común con habilitación por ADU (74HC125), lectura de a una ADU. Incluye autocalibración (k = 3) y autoprueba de 3 pasos antes de cada giro y cada 60 s.
- **Luz del puerto:** SK6812 RGBW de 6 LED (4 en la ADU chica), una línea de datos por ADU.
- **Balanza:** célula de 5 kg (1 kg en la ADU chica) + HX711 en la ADU. DT por ADU y SCK común.
- **Traba del casete:** solenoide 24 V por MOSFET. Sin corriente = trabado.
- **Casete presente:** Hall DRV5032AJ + imán, con pull-up a 3,3 V. Baja = presente.

## Hardware por cajón
- Cerradura 12 V: sin corriente = cerrada; por pulso o por nivel, a confirmar.
- Microswitch de cajón cerrado.
- Pestillo de tope parcial (Adafruit 1512, ~110 mm, máx. 10 s energizado).
- Microswitch "pasó el tope" (contacto NC, con leva).
- Tira SK6812 en el frente.
- 2–3 MCP23017.
- WiFi y BT deshabilitados.
- Pines de arranque prohibidos para actuadores: GPIO 0, 2, 5, 12, 15. GPIO 34–39 son solo de entrada.

## Protocolo (resumen; el JSON exacto lo cierra el programador en el hito 1)
- Cada orden lleva `op` (idempotente: se guardan las últimas 16 en RAM y se pierden al reiniciar) y `cajon`. Respuesta inmediata `aceptada`/`error`. Las órdenes largas emiten eventos y un resultado final con el mismo `op`.
- Eventos con `seq`, `t_ms` y `arranque_id` (contador en NVS). Cola de ≥ 256 en RAM hasta `eventos.ack{hasta_seq}`; se recupera con `eventos.pendientes`. Si se desborda: `eventos.perdidos`.
- `ping` cada 2 s. Sin órdenes válidas durante 6 s → estado seguro.
- Tras arrancar, rechaza con `estado_no_leido` hasta recibir `estado`.
- **Órdenes:** `ping`, `estado`, `config.leer/escribir`, `cajon.abrir{modo parcial|total, ttl_s}`, `cajon.led`, `adu.entregar{cantidad, color?}`, `adu.vaciar`, `adu.reposo`, `adu.peso{muestras?}`, `adu.tara`, `adu.calibrar`, `adu.led`, `adu.liberar_casete`, `adu.rehabilitar`, `modulo.seguro`, `modulo.diagnostico`, `eventos.pendientes`, `eventos.ack`, `servicio.probar`, `servicio.calibrar_puerto`, `servicio.leer_puerto`, `abortar`.
- **Motivos de rechazo:** `ocupado`, `casete_ausente`, `puerto_ocupado`, `fuera_de_servicio`, `estado_no_leido`, `tambor_fuera_de_reposo`, `sensor_falla`, `modo_seguro`, `parametro_invalido`, `orden_desconocida`.
- **Eventos clave:** `adu.unidad_en_puerto` (llegada), `adu.unidad_entregada` (**retiro** = confirmación), `adu.retiro_tardio`, `adu.vuelta_vacia`, `adu.discrepancia`, `adu.atasco{tipo}`, `adu.tambor_movido`, `adu.peso_cambio`, `adu.peso_inestable`, `adu.casete_*`, `adu.sensor_falla/degradado`, `cajon.abierto/cerrado/paso_tope`. Un cambio sin orden lleva `solicitado:false`.

## Reglas que no se negocian (§9 fw)
1. **Entrega confirmada por sensores:** vuelta completa (microswitch) + llegada al puerto + retiro dentro de 60 s. **La balanza informa P0/P1 pero no decide.**
2. El tambor no gira con el puerto ocupado, con el sensor en falla o con la autoprueba sin pasar.
3. Una operación de movimiento por cajón. La segunda orden se rechaza con `ocupado` (no se encola); las lecturas se atienden siempre.
4. Todo actuador tiene un tiempo máximo, incluso en modo servicio. Toda apertura tiene `ttl_s` con un máximo configurable.
5. Arranque y reset con todos los actuadores inactivos por hardware. Usar watchdog y detección de caída de tensión.
6. Tras un reinicio, el estado es desconocido: no se retoman operaciones.
7. Ningún parámetro queda fijo en el código: todos van en la §10 (NVS) y sobreviven a una actualización de firmware.

Atasco: no arrancó (1,5 s) o no volvió al reposo (7 s) → reversa de 1 s → 1 reintento → fuera de servicio.

## Entregables por hito (§11 fw)
- **Hito 1 (sin hardware):** anexo con el JSON exacto, **simulador del módulo para PC** (serie virtual o TCP, con fallas que se pueden provocar) y **consola de PC**.
- **Hito 2:** una ADU en banco, tabla de pines, circuitos de interfaz e instrucciones de calibración.
- **Hito 3:** cajón de 3 ADU, con las **37 pruebas de aceptación** aprobadas.
- **Siempre:** actualización del firmware desde la Raspi (esptool) y contadores por ADU en NVS.

## Lo que la app (spec v2.3) espera del módulo
- Secuencia de entrega: despacha con el cajón cerrado. Con la 1.ª unidad en el puerto, `cajon.abrir parcial` + `cajon.led` titilando. Las siguientes unidades salen con el cajón abierto. ADU de izquierda a derecha. Un cajón abierto por vez: el siguiente cajón pre-despacha.
- El pedido es por presentación: la app reparte entre varias ADU y pasa automáticamente a la siguiente ante `sin_entrega` o atasco.
- La app ignora `adu.peso_cambio` si hubo movimiento del cajón en los 10 s previos.
- Reposición: `adu.vaciar` → peso vs. casete vacío → `cajon.abrir total` → `adu.liberar_casete`. Inserción: `casete_presente`/`asentado` con el peso. El retiro de la tapa se ve como `peso_cambio`.
- Tras un corte de energía, la app compara gramos contra gramos con `adu.peso`.

## Decisiones propias del plan v1.5 (propuestas, sin aprobar por Synexia)
- **Lógica portable sobre un HAL, por rebanadas verticales** (`docs/planes/00`): cada plan suma lógica, driver, simulador y Raspi, y se valida en hardware. El simulador del hito 1 es el mismo código compilado para PC, con un HAL virtual y un canal de control para provocar fallas. Con este orden el H1 completo recién llega con el plan 17: acordarlo con Synexia o adelantar las tareas de simulador.
- **Mapa de pines v0.3 (MVP, un ESP32 por ADU, todo directo):**
  - ADU: PWM 25, IN1/IN2 18/19, tambor 34 (interrupción), Hall 35, receptor IR 27 (como en el kit), portador 38 kHz 13, HX711 DT/SCK 32/33, LED del puerto 4, solenoide 16, habilitación general 26.
  - Cajón (solo ADU 1): cerradura 23 (relé del kit), pestillo 17, cajón cerrado 39, pasó el tope 36, LED del frente 22.
  - 74AHCT125 a 5 V para el portador y los LED (en lugar del 74HC125 que sugiere la spec).
  - La v0.2 (3 MCP23017, portador común en GPIO 27, INT en GPIO 5) queda como variante de un ESP32 por cajón.
- **Fuera de servicio** persiste en NVS después de un reinicio.
- **Formato y confiabilidad del protocolo** (`docs/decisiones/003`):
  - NDJSON con un sufijo de CRC-16/CCITT-FALSE `*XXXX`; las líneas inválidas se descartan en silencio.
  - JSON Schema por mensaje, y `protocolo` en `ping`.
  - Confiabilidad de punta a punta, sin ACK/NAK por trama:
    - órdenes con timeout de 500 ms y 3 reintentos con el mismo `op` (idempotente);
    - eventos con `seq` y `ack`, y un hueco dispara `eventos.pendientes`;
    - nunca se reintenta una orden de movimiento después de un `arranque_id` nuevo.
  - Detalle en `Argos_Protocolo_Detallado_v0.2` §8.
- **Colores** como lista `[r,g,b,w]`.

## Observaciones abiertas
- **De la v1.1 que siguen sin resolver:**
  - A2: op repetido con otros parámetros.
  - A5: puerto antes de la reversa.
  - B1: solenoide de 24 V.
  - B2: RESET de los MCP / estado inicial (no aplica en el MVP sin expansores).
  - B5: 12 V del kit.
  - B10: consumo de los LED.
  - B11: polaridad de la cerradura.
  - C4: CRC.
  - C7: evento de cajón que no se abrió.
  - Q16: quién hace la app.
  - Inconsistencia de la v1.5: `color:[r,g,b,w]` en los ejemplos vs. `r,g,b,w` sueltos en las tablas.
- **Nuevas (12/12/2026, plan general §5):**
  - `reinicio_externo`: el ESP32 clásico no distingue el botón EN de un encendido; se informa `encendido`.
  - `cajon.abrir` con ranura propia, compatible con una entrega en curso (§7.5, prueba 9).
  - `modulo.diagnostico` se atiende durante un movimiento.

## Código
- `firmware/esp32-dispensador/`: PlatformIO/pioarduino (C++ Arduino).
- `raspi/`: Python + FastAPI (`/health`), con `sim/`.
- `deploy/`: systemd.
- `docs/protocolo/README.md` está al día con la v1.5 (resumen y ejemplos `.jsonl`). El formato detallado está en `Argos_Protocolo_Detallado_v0.2`.
- `docs/planes/`: plan incremental (`00_Plan_General.md` + 19 planes por funcionalidad con validación manual). Seguir ese orden al implementar.
- `docs/arquitectura/`: el diseño WiFi/TCP v0.1 es obsoleto; `Arquitectura general.txt` es la visión general vigente de componentes (ver §Arquitectura).
