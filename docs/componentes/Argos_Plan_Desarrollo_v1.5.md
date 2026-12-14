# Argos: requisitos y plan de desarrollo del firmware (v1.5)

Armado el 11/12/2026 a partir de `Argos_Especificacion_Firmware_Modulo_Cajon_v1.5` (la especificación, "§") y de `Argos_Observaciones_v1.1.md` (códigos A1, B1, C1...). Reemplaza al plan v1.1. CONFIDENCIAL.

**Cómo se usa:** se desarrolla una etapa, se prueba y recién entonces se pasa a la siguiente. Lo marcado **(propuesta)** no está en la especificación: sale de las observaciones y falta acordarlo con Synexia.

**Cambio de enfoque respecto del plan v1.1:** la v1.5 pide como **hito 1 un simulador del módulo para PC**, con el protocolo cerrado, antes de tener hardware (§1, §11.1). Por eso:
- La lógica (protocolo, operaciones, secuencias §7, vigilancia) se escribe primero sobre una **capa de hardware abstracta (HAL)** con una implementación virtual.
- Los drivers reales vienen después, en el hito 2.
- **(Propuesta)** El simulador es el mismo código C++ del firmware compilado para PC (entorno `native` de PlatformIO) con el HAL virtual. Así el simulador no diverge del firmware, y las pruebas de lógica corren en la PC.

**Documentos de apoyo**

| Documento | Para qué |
| --- | --- |
| `Argos_Protocolo_Detallado_v0.2.md` | H1: formato JSON exacto (base del anexo del hito 1), motivos y parámetros |
| `Argos_Diseno_Firmware_v0.2.md` | Módulos, HAL y secuencias |
| `Argos_Mapa_Pines_v0.2.md` | E0: propuesta de pines y circuitos de interfaz |
| `Argos_Relevamiento_Kit.md` | E0: cableado actual del kit |
| `Argos_Planilla_Mediciones_E0.md` | E0: qué medir con el tester |
| `Argos_Observaciones_v1.1.md`, `Argos_Consultas_Synexia.md` | Observaciones y consultas (estado frente a la v1.5 en la última sección) |

## Resumen

| Hito | Etapa | Componente | Depende de | Hardware | ¿Se puede hacer hoy? |
| --- | --- | --- | --- | --- | --- |
| H1 | E1 | Protocolo, transporte y consola de PC | – | PC; opcional un ESP32 por USB | Sí |
| H1 | E2 | Configuración persistente | E1 | PC / ESP32 | Sí |
| H1 | E3 | Motor de operaciones y cola de eventos | E1, E2 | PC | Sí |
| H1 | E4 | Secuencias y vigilancia sobre el HAL virtual | E3 | PC | Sí |
| H1 | E5 | Simulador del módulo, con fallas que se pueden provocar | E4 | PC | Sí |
| H2 | E0 | Verificación eléctrica, mapa de pines y circuitos de interfaz | – | Kit y tester | Sí (en paralelo con H1) |
| H2 | E6 | Salidas seguras | E0, E2 | MCP23017 y LED comunes en lugar de actuadores | Sí, con corte general provisorio (B2) |
| H2 | E7 | Entradas: microswitches, Hall y sensor de tope | E6 | Microswitches, DRV5032 e imán | Microswitches sí; Hall cuando llegue |
| H2 | E8 | Balanza | E7 | HX711, célula y peso patrón | Sí, con la célula del kit |
| H2 | E9 | Barrera del puerto (38 kHz) | E6 | TSAL4400, TSSP4038/58038 y cupón del piso | Cuando llegue el material (§11.2) |
| H2 | E10 | Luces del puerto y del frente | E2 | Tiras SK6812 | Cuando lleguen las tiras |
| H2 | E11 | Motor del tambor y atasco | E7, E9 | N20 400 rpm, L298N, 12 V | Depende de E9 y de los 12 V (B5) |
| H2 | E12 | Cerradura, tope y traba del casete | E7 | Solenoide 24 V, cerradura 12 V, pestillo 12 V | Solenoide (B1) y cerradura por confirmar |
| H2 | E13 | Integración en banco con 1 ADU | E8 a E12 | ADU-L completa | No: falta la ADU |
| H3 | E14 | Cajón con 3 ADU y aceptación (37 pruebas) | E13 | Cajón de 3 ADU en el carro | No |
| Todos | E15 | Entrega: actualización por esptool, documentación y contadores | E14 | – | Se va armando |

E9 y E10 son independientes del resto de los drivers: se hacen cuando llegue el material.

---

## Hito 1: sin hardware

### E1. Protocolo, transporte y consola de PC

| Req. | Requisito | Origen |
| --- | --- | --- |
| E1.1 | USB serie a 115200 8N1, un JSON por línea en UTF-8, sin depuración en ese puerto | §4 |
| E1.2 | Transporte aislado de la lógica: serie USB, serie virtual o TCP (simulador) y, más adelante, RS-485 | §4, §11.1 |
| E1.3 | Toda orden lleva `op` y `cajon`; respuestas y eventos los repiten | §4, C1 |
| E1.4 | `ping` devuelve versión, fecha de compilación, tiempo encendido, `arranque_id` y eventos sin confirmar | §5 |
| E1.5 | `arranque_id` es un contador guardado en NVS que avanza en cada arranque. Todo evento lleva `seq` y `t_ms` | §4 |
| E1.6 | `modulo.arranque` con versión, causa del reinicio y `arranque_id` | §6 |
| E1.7 | Rechazos `orden_desconocida` y `parametro_invalido`. JSON roto o línea muy larga: se descarta sin colgarse | §5 |
| E1.8 | WiFi y Bluetooth deshabilitados | §9.10 |
| E1.9 | Consola de PC: envía órdenes, hace ping cada 2 s, muestra respuestas y eventos, confirma con `eventos.ack` y deja DTR y RTS inactivas al abrir el puerto. Funciona con el simulador y con el módulo | §4, §11.1 |
| E1.10 | Anexo del hito 1: formato JSON exacto de cada orden, respuesta y evento (desde `Protocolo_Detallado_v0.2`) | §4, §11.1 |
| E1.11 | CRC y largo máximo de línea **(propuesta)** | C4 |

**Prueba:** 1000 pings sin pérdidas. JSON roto, órdenes inexistentes y líneas de 10 kB: el módulo responde con error o descarta, y nunca se cuelga. Documentar si el DevKit se reinicia al abrir el puerto (§4).

**Terminada cuando:** la consola mantiene la conexión 1 hora y Synexia aprueba el anexo.

### E2. Configuración persistente

| Req. | Requisito | Origen |
| --- | --- | --- |
| E2.1 | `config.leer` y `config.escribir` para todos los parámetros de §10, por cajón o por ADU, guardados en NVS | §5, §10 |
| E2.2 | Valores iniciales de §10 cuando no hay configuración guardada | §10 |
| E2.3 | `config.escribir` se rechaza con `ocupado` durante un movimiento | §5 |
| E2.4 | Validar rangos con máximos absolutos fijos **(propuesta)** | A10 |
| E2.5 | Parámetros, tara, calibraciones y mínimo IR de instalación sobreviven a una actualización de firmware (partición NVS separada y versión del esquema) | §11.1 |

**Prueba:** cambiar cada parámetro, reiniciar y verificar que se conserva. Un valor fuera de rango se rechaza y no modifica nada.

**Terminada cuando:** ningún valor de §10 está fijo en el código.

### E3. Motor de operaciones y cola de eventos

| Req. | Requisito | Origen |
| --- | --- | --- |
| E3.1 | Respuesta inmediata `aceptada` o `error`. Resultado final con el mismo `op`, `seq` y `t_ms`, que entra en la cola | §4 |
| E3.2 | Una operación de movimiento por cajón; la segunda se rechaza con `ocupado`. Las lecturas se atienden siempre | §9.6 |
| E3.3 | Un `op` ya ejecutado devuelve el resultado original sin mover nada. Se guardan los últimos 16 **en RAM** | §9.1 |
| E3.4 | Los pings no ocupan lugar entre los 16; un `op` repetido con otros parámetros se rechaza con `op_repetida` **(propuesta)** | A2 |
| E3.5 | `abortar` frena e informa en qué punto quedó | §5 |
| E3.6 | Cola de eventos en RAM (≥ 256) con `eventos.ack` y `eventos.pendientes`. `eventos.perdidos` si se desborda | §4 |
| E3.7 | Tras arrancar, rechazar toda actuación con `estado_no_leido` hasta recibir `estado` | §7.6, §9.8 |
| E3.8 | Estado seguro por falta de señal de vida (6 s) o por `modulo.seguro`: frenar todo y abortar. Toda orden de movimiento se rechaza con `modo_seguro` hasta recibir `estado` | §7.6, §9.4 |
| E3.9 | Tabla de órdenes aceptadas por situación y tabla única de motivos (Protocolo §3 y §5) **(propuesta)** | A9, C6 |

**Prueba:** con una operación simulada:
- repetir un `op` durante la operación, al terminar y después de 100 pings;
- enviar dos órdenes juntas;
- abortar a la mitad;
- cortar el ping 6 s;
- generar 300 eventos sin `ack`.

**Terminada cuando:** en ningún caso la operación se ejecuta dos veces y la cola se recupera completa.

### E4. Secuencias y vigilancia sobre el HAL virtual

Toda la lógica de §7 se implementa contra el HAL. El HAL virtual modela tambor, barrera, Hall, balanza, cajón, tope y actuadores, con tiempos realistas.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E4.1 | Entrega (§7.1): condiciones previas, autoprueba, P0, luz, giro, vigilancia del puerto hasta el asentamiento (0,8 s), P1, evaluación con la tabla de 5 casos, espera de retiro, 1 s y siguiente | §7.1 |
| E4.2 | `adu.unidad_en_puerto`, `adu.unidad_entregada` (retiro), `adu.retiro_tardio` y resultado con `entregadas`, `en_puerto`, `vueltas_vacias` y pesos. El peso no decide | §7.1, §9.2 |
| E4.3 | Vuelta vacía: reposo, nuevo P0 y reintento hasta 3 → `sin_entrega`. Punto de extensión vacío "acción entre reintentos" | §7.1 |
| E4.4 | Discrepancia (doble transición, u ocupado con el microswitch en reposo) → detener, ADU fuera de servicio y `parcial` | §7.1 |
| E4.5 | Atasco (§7.2): `no_arranco` (1,5 s) o `no_volvio_al_reposo` (7 s) → reversa configurable → 1 reintento → fuera de servicio | §7.2 |
| E4.6 | Verificar el puerto antes de la reversa y del reintento **(propuesta)** | A5 |
| E4.7 | `adu.vaciar` (2 vueltas vacías seguidas), `adu.reposo`, `adu.rehabilitar` (no mueve) | §5, §7.3 |
| E4.8 | Casete (§7.4): Hall, `casete_asentado`, liberación con corte al salir el casete, `liberacion_vencida`, retiro no autorizado. No se pesa con el solenoide energizado | §7.4 |
| E4.9 | Cajón (§7.5): parcial y total, cerradura por pulso o nivel, tope hasta "pasó el tope" o 10 s, sin tope solo cerradura, `paso_tope` no solicitado, error de tope incoherente | §7.5 |
| E4.10 | Vigilancia en reposo (§7.7): `tambor_movido`, `peso_cambio` (con `desde_mov_cajon_ms`), `peso_inestable`, puerto, Hall, cajón y autoprueba IR cada 60 s | §7.7 |
| E4.11 | Todo actuador con tiempo máximo, también en servicio | §9.12 |
| E4.12 | Casete retirado en mitad de una entrega → detener con `casete_retirado` **(propuesta)** | A12 |

**Prueba:** pruebas unitarias en PC (`pio test -e native`) para cada fila de la tabla de §7.1, cada tipo de atasco, cada camino de §7.4 y §7.5, y los temporizadores de §9.12.

**Terminada cuando:** las pruebas de aceptación que no dependen del hardware físico (2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 14, 17, 18, 22, 24, 25, 27, 34, 35) pasan contra el HAL virtual.

### E5. Simulador del módulo

| Req. | Requisito | Origen |
| --- | --- | --- |
| E5.1 | Mismo protocolo sobre serie virtual o TCP, con N cajones y ADU virtuales configurables | §11.1 |
| E5.2 | Fallas que se pueden provocar: vuelta vacía, atasco, unidad no retirada, sensor del puerto en falla, cajón abierto sin orden, casete retirado sin orden, peso cambiado en reposo, tambor movido y reinicio del módulo | §11.1 |
| E5.3 | Canal de control separado del protocolo para provocar fallas y simular al usuario (abrir el cajón, retirar la unidad, insertar el casete) **(propuesta)** | §11.1 |
| E5.4 | Instrucciones para que el equipo de la app lo use (puerto, inicio, escenarios) | §1, spec sw §1 |

**Prueba:** recorrer con la consola los flujos de la spec de software (§3.2 entrega multi-cajón, §11.2 reposición, §11.3 vaciado, §15.2 corte de energía) y cada falla de E5.2.

**Terminada cuando:** Synexia (o el equipo de la app) lo usa y acepta el hito 1.

---

## Hito 2: una ADU en banco

### E0. Verificación eléctrica, mapa de pines y circuitos de interfaz

No lleva código.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E0.1 | Medir las salidas de 24 V, 12 V y 5 V, y la tensión que llega al L298N | §3.2, B5 |
| E0.2 | Confirmar el modelo y la tensión del solenoide. Hasta entonces, desconectado | §3.1, B1 |
| E0.3 | Mapa de pines del ESP32 y de los expansores para 6 ADU, sin usar GPIO 0, 2, 5, 12 ni 15 para actuadores | §3.4 |
| E0.4 | Latencia del microswitch del tambor al freno ≤ 10 ms (INT del MCP23017 o pin directo) | §3.4 |
| E0.5 | Circuito del portador de 38 kHz común con habilitación por ADU (74HC125), y resistencias del emisor | §3.4, §12.5 |
| E0.6 | Actuadores inactivos en arranque y reset por hardware: pull-down y RESET de los MCP23017 | §3.4, §9.3, B2 |
| E0.7 | Confirmar que los MOSFET conmutan con 3,3 V y si las tiras necesitan el 74AHCT125 | §12.6, §12.7 |

**Prueba:** planilla de tensiones completa y ninguna señal sin pin. Los actuadores se miden desconectados.

**Terminada cuando:** Synexia aprueba el mapa de pines y los circuitos de interfaz (entregable del hito 2).

### E6. Salidas seguras

Va antes que cualquier actuador: primero se prueba que todo se apaga.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E6.1 | Todas las salidas inactivas en arranque, reset y cuelgue. Watchdog de hardware y detección de caída de tensión (brownout) | §9.3 |
| E6.2 | HAL real de salidas: MCP23017 (IN1/IN2, compuertas) y PWM único | §3.2 |
| E6.3 | `servicio.probar` para accionar una salida, con `ttl_ms` obligatorio y los máximos de §9.12 | §5, §9.12 |
| E6.4 | Evento `error` si falla el bus I2C o un expansor | §6 |

**Prueba (con LED comunes en lugar de actuadores):** encender una salida y verificar que se apaga en cada caso: vencimiento, cable desconectado, botón de reset, cuelgue provocado, corte de energía y `modulo.seguro`.

**Terminada cuando:** los 6 casos pasan 10 veces seguidas.

### E7. Entradas: microswitches, Hall y sensor de tope

| Req. | Requisito | Origen |
| --- | --- | --- |
| E7.1 | Cajón cerrado y reposo del tambor con antirrebote de 30 ms. Tambor por interrupción | §3.1, §3.2, §10 |
| E7.2 | "Pasó el tope" por contacto NC. Error si indica "pasó" con el cajón cerrado | §3.2, §7.5 |
| E7.3 | Hall DRV5032 con pull-up a 3,3 V: baja = presente, antirrebote de 100 ms | §3.1, §10 |
| E7.4 | Eventos con `solicitado` contra el HAL real | §6, §9.11 |

**Prueba:** accionar cada entrada 50 veces a mano: 50 pares de eventos, sin dobles ni faltantes. Calza de 3 mm bajo el casete.

**Terminada cuando:** pasan las pruebas 17, 18, 20 y 25, y la parte de presencia de la 23.

### E8. Balanza

| Req. | Requisito | Origen |
| --- | --- | --- |
| E8.1 | Mediana de n muestras (5 por defecto, hasta 50), descarte de las que se apartan más de 5 g, marca de estable con ventana de 0,5 g y dispersión | §8 |
| E8.2 | `adu.peso`, `adu.tara` y `adu.calibrar`, con tara y escala por ADU en NVS | §5, §8 |
| E8.3 | SCK común: lectura simultánea. Una balanza en falla no bloquea a las demás y emite `error` | §6, §8 |
| E8.4 | Saturación del conversor o del tope mecánico → `error` con `balanza_saturada` | §8 |
| E8.5 | `peso_cambio` y `peso_inestable` con datos reales (deriva y temperatura) | §7.7 |

**Prueba:** calibrar con un patrón y pesarlo 20 veces. Dejar la balanza quieta varias horas y contar falsas alarmas. Abrir y cerrar el cajón. Desconectar el HX711.

**Terminada cuando:** pasan las pruebas 15, 16 y 26 (célula de 5 kg). Medir aparte la resolución de la de 1 kg con unidades de ~5 g (§12.10).

### E9. Barrera del puerto (38 kHz)

| Req. | Requisito | Origen |
| --- | --- | --- |
| E9.1 | Portador de 38 kHz (LEDC), continuo o por ráfagas, con ciclo de trabajo por ADU | §3.5 |
| E9.2 | Lectura de a una ADU, con solo su emisor habilitado. 5 lecturas coincidentes cada 20 ms para ocupado y para libre | §3.5 |
| E9.3 | `servicio.calibrar_puerto`: mínimo, nivel de trabajo = k × mínimo y mínimo de instalación en NVS | §3.5 |
| E9.4 | Autoprueba de 3 pasos antes de cada giro y cada 60 s. `sensor_falla` y `sensor_degradado` | §3.5 |
| E9.5 | `servicio.leer_puerto` con nivel | §5 |

**Prueba:** con el cupón del piso, y propofol y etomidato (transparente) en las dos orientaciones.

**Terminada cuando:** pasan las pruebas 29 a 33 y se decide receptor y modo (§12.1).

### E10. Luces del puerto y del frente

| Req. | Requisito | Origen |
| --- | --- | --- |
| E10.1 | `adu.led` y `cajon.led` con color RGBW, modos fijo, parpadeo y apagado, y `periodo_ms` | §5 |
| E10.2 | Luz automática del puerto durante la entrega con `color` | §7.1 |
| E10.3 | Cantidad de LED por configuración (6 o 4 por puerto; 10 en el frente) | §10 |
| E10.4 | Límite de brillo según la fuente **(propuesta)** | B10 |

**Prueba:** cada color y modo durante 10 minutos con la consola conectada. Confirmar si hace falta el adaptador de nivel.

**Terminada cuando:** pasan las pruebas 10 y 11, sin parpadeos falsos ni errores de comunicación.

### E11. Motor del tambor y atasco

| Req. | Requisito | Origen |
| --- | --- | --- |
| E11.1 | HAL real del motor: un motor por vez, PWM por ADU (70 %), freno con IN1 = IN2 | §3.1, §3.2 |
| E11.2 | Regulación opcional de PWM por vuelta hacia 4,3 s, entre 50 % y 100 % | §10 |
| E11.3 | Latencia del microswitch al freno ≤ 10 ms, medida con osciloscopio | §3.4 |
| E11.4 | Validar la reversa con el mecanismo real | §12.8 |

**Prueba:** 100 vueltas midiendo el tiempo. Frenar el eje **solo con una pinza o un freno mecánico, no con los dedos**. Desenchufar el motor. Reiniciar a mitad de un giro.

**Terminada cuando:** pasan las pruebas 4, 5, 6 y 36.

### E12. Cerradura, tope y traba del casete

| Req. | Requisito | Origen |
| --- | --- | --- |
| E12.1 | Cerradura por pulso (500 ms) o por nivel, hasta que abre o vence `ttl_s` | §7.5 |
| E12.2 | Tope: pestillo hasta "pasó el tope" o 10 s | §7.5 |
| E12.3 | Traba del casete: corte al salir el casete o al vencer `ttl_s` | §7.4 |

**Prueba:** abrir con y sin retiro, dejar vencer el tiempo y pedir un `ttl_s` excesivo. Cortar la energía con la salida activa. Medir la temperatura del solenoide a 30 s.

**Terminada cuando:** pasan las pruebas 19, 21, 24 y 28, y el solenoide no supera la temperatura de su hoja de datos.

### E13. Integración en banco con una ADU

| Req. | Requisito | Origen |
| --- | --- | --- |
| E13.1 | Entrega, vaciado y ciclo completo del casete con la ADU-L real | §7.1 a §7.4 |
| E13.2 | Instrucciones para compilar, grabar y calibrar balanzas y sensor del puerto | §11.1 |

**Prueba:** 20 entregas seguidas que coinciden con el conteo a mano. Ciclo completo del casete 5 veces.

**Terminada cuando:** pasan en banco las pruebas 7 a 9, 12 a 14, 22 y 23.

---

## Hito 3: cajón con tres ADU

### E14. Integración y aceptación

| Req. | Requisito | Origen |
| --- | --- | --- |
| E14.1 | Las 3 ADU con su propia calibración, umbrales y nivel IR. Sin diafonía | §1, §3.5 |
| E14.2 | Las 37 pruebas de aceptación, en banco y luego en el carro | §11.3 |

**Prueba:** las 37 pruebas con un registro firmado de resultados. Después de cualquier corrección, repetir las afectadas.

**Terminada cuando:** Synexia acepta las 37.

## E15. En todos los hitos

| Req. | Requisito | Origen |
| --- | --- | --- |
| E15.1 | Código en el repositorio que indique Synexia, con el entorno documentado | §11.1 |
| E15.2 | Actualización del firmware desde la Raspi con esptool, sin abrir el cajón, conservando la NVS | §11.1 |
| E15.3 | Contadores por ADU en NVS (vueltas, vueltas vacías, atascos, liberaciones), escritos cada 50 vueltas y al entrar en estado seguro; se informan en `modulo.diagnostico` | §11.1 |
| E15.4 | `modulo.diagnostico` sin mover nada | §5 |

**Prueba:** otra persona compila, graba y calibra siguiendo solo las instrucciones. Prueba 37.

## Dónde se cubre cada prueba de aceptación

Primero se prueban en la etapa indicada (V = HAL virtual en E4/E5) y después se repiten todas en E14.

| # | Prueba | Etapa | # | Prueba | Etapa |
| --- | --- | --- | --- | --- | --- |
| 1 | 100 entregas | E14 | 20 | Sensor de tope desconectado | V, E7 |
| 2 | Mismo `op` | V | 21 | Forzar el tope | V, E12 |
| 3 | Desconexión | V, E6 | 22 | Vaciar 5 | V, E13 |
| 4 | Reinicio en giro | V, E11 | 23 | Insertar casete / calza | E7, E13 |
| 5 | Frenar el tambor | V, E11 | 24 | Liberar sin sacar | V, E12 |
| 6 | Motor desenchufado | V, E11 | 25 | Levantar el casete sin orden | V, E7 |
| 7 | Puerto ocupado | V, E13 | 26 | Pesar 20 veces | E8 |
| 8 | 2 sin retirar | V, E13 | 27 | Dos órdenes simultáneas | V |
| 9 | Cajón cerrado al empezar | V, E13 | 28 | Corte con la cerradura energizada | E12 |
| 10 | Entrega con color | E10 | 29 | Barrera: ampollas ±2 mm | E9 |
| 11 | `cajon.led` | E10 | 30 | Luz fuerte | E9 |
| 12 | Doble transición | V, E13 | 31 | Fallas de la barrera | V, E9 |
| 13 | Casete vacío | V, E13 | 32 | Diafonía | E9, E14 |
| 14 | Vuelta vacía y reintento | V, E13 | 33 | Calibrar 5 veces | E9 |
| 15 | Sacar una unidad con la llave | E8 | 34 | 40 eventos pendientes | V, E7 |
| 16 | Manipular 15 s | E8 | 35 | `modulo.seguro` | V, E6 |
| 17 | Tambor movido a mano | V, E7 | 36 | 50 vueltas a 4,3 s | E11 |
| 18 | Abrir sin orden | V, E7 | 37 | Actualizar el firmware | E15 |
| 19 | Parcial y total con tope | E12 | | | |

## Definiciones que faltan de Synexia

| Antes de | Hay que cerrar |
| --- | --- |
| E1 | CRC (C4), `cajon` en las respuestas (C1) y colores como lista o campos sueltos (inconsistencia de la v1.5) |
| E3 | `op` repetido con otros parámetros y pings en la memoria (A2); órdenes permitidas durante un giro: `abortar`, `adu.led` (A9) |
| E4 | Puerto antes de la reversa (A5); casete retirado durante una entrega (A12); resultado de `cajon.abrir` sin apertura (C7) |
| E6 | Apagado por hardware definitivo: RESET de los MCP o corte general (B2) |
| E8 | Peso máximo del casete; resolución de la célula de 1 kg (§12.10, B7) |
| E9 | Receptor y modo (§12.1) |
| E10 | Fuente de 5 V para los LED (B10); ubicación y cantidad de la tira del frente (§12.4) |
| E11 | Alimentación de 12 V (B5); sensado de corriente opcional (§12.9) |
| E12 | Solenoide de 24 V (B1); polaridad y modo de la cerradura (B11, §12.2); montaje del tope y la leva (§12.3) |

## Fuera de este plan

- **Aplicación de la Raspberry Pi, backend y portal:** los gobierna la spec funcional v2.3 y quedan fuera del encargo del firmware. Se construyen contra el simulador (E5). Quién los hace sigue abierto (Q16).
- **RS-485, 6 ADU por cajón y ADU de devolución (anexo A):** etapa posterior. E0, E1, E2 (`tipo_adu`) y E4 los dejan previstos.
- **Producción:** autenticación con `mac`, arranque seguro y cifrado de la flash (§12.13).
