# Argos: requisitos y plan de desarrollo del firmware

Armado el 8/12/2026 a partir de `Argos_Especificacion_Firmware_Modulo_Cajon_v1.1.md` (la especificación, "§") y de `Argos_Observaciones_v1.1.md` (códigos A1, B1, C1...). CONFIDENCIAL.

**Cómo se usa:** se desarrolla una etapa, se prueba y recién entonces se pasa a la siguiente. Lo marcado **(propuesta)** no está en la especificación: sale de las observaciones y falta acordarlo con Synexia.

**Documentos de apoyo**

| Documento | Para qué |
| --- | --- |
| `Argos_Mapa_Pines_v0.1.md` | E0: propuesta de pines y agregados de hardware |
| `Argos_Relevamiento_Kit.md` | E0: cableado actual del kit |
| `Argos_Planilla_Mediciones_E0.md` | E0: qué medir con el tester |
| `Argos_Protocolo_Detallado_v0.1.md` | E1, E2 y E8: formato de mensajes, motivos y parámetros |
| `Argos_Diseno_Firmware_v0.1.md` | E1 a E12: módulos y secuencias |
| `Argos_Consultas_Synexia.md` | Borrador de consultas al cliente |

## Resumen

| Etapa | Componente | Depende de | Hardware | ¿Se puede hacer hoy? |
| --- | --- | --- | --- | --- |
| E0 | Verificación eléctrica y mapa de pines | – | Kit y tester | Sí |
| E1 | Comunicación y consola de PC | – | Solo ESP32 por USB | Sí |
| E2 | Configuración persistente | E1 | Solo ESP32 | Sí |
| E3 | Salidas seguras | E0, E2 | MCP23017 y LED comunes en lugar de actuadores | Sí, usando el segundo canal del relé como corte general (B2) |
| E4 | Microswitches | E3 | Microswitches del kit | Sí |
| E5 | Balanza | E4 | HX711, célula y peso patrón | Sí, con la célula de 1 kg |
| E6 | Sensor del puerto | E3 | TCRT5000 y transistor | No: falta el sensor (B6) |
| E7 | Luz del puerto | E2 | Tira SK6812 | No se ve la tira en las fotos (B6) |
| E8 | Motor de operaciones | E3 | Solo ESP32, operación simulada | Sí, tras definir A1, A2 y A9 |
| E9 | Motor del tambor y atasco | E4, E5, E6, E8 | N20, L298N, 12 V | No: depende de E6 y hay que confirmar los 12 V (B5) |
| E10 | Traba del casete y cerradura | E4, E8 | Solenoide, relé, cerradura | No: solenoide por confirmar (B1) y falta la cerradura |
| E11 | Entrega de unidades | E5, E6, E9 | ADU completa | No: falta la ADU |
| E12 | Vaciado y ciclo del casete | E10, E11 | ADU completa | No: falta la ADU |
| E13 | Integración con 3 ADU y aceptación | Todas | Cajón de 3 ADU | No |
| E14 | Entrega final | E13 | – | No |

E6 y E7 son independientes del resto de los drivers: se hacen cuando llegue el material, sin frenar E4, E5 ni E8.

## E0. Verificación eléctrica y mapa de pines

No lleva código.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E0.1 | Medir las salidas de 24 V, 12 V y 5 V, y la tensión que llega al L298N | §3.2, B5 |
| E0.2 | Confirmar el modelo y la tensión del solenoide. Hasta entonces, desconectado | §3.1, B1 |
| E0.3 | Definir el mapa de pines del ESP32 y los expansores para 6 ADU | §3.4, B4 |
| E0.4 | Definir el RESET de los MCP23017, los pull-down y el circuito del emisor IR | §3.4, §9.3, B2, B3 |
| E0.5 | Confirmar que los MOSFET conmutan con 3,3 V y que el relé se activa en nivel alto | §12.4, B11 |

**Prueba:** planilla de tensiones completa y ninguna señal sin pin. Los actuadores se miden desconectados.

**Terminada cuando:** Synexia aprueba el mapa de pines y los agregados de hardware.

## E1. Comunicación y consola de PC

| Req. | Requisito | Origen |
| --- | --- | --- |
| E1.1 | USB serie a 115200 8N1, un JSON por línea, sin logs de depuración en ese puerto | §4 |
| E1.2 | Transporte separado de la lógica, para pasar después a RS-485 | §4 |
| E1.3 | Toda orden lleva `op` y `cajon`, y la respuesta los repite | §4, C1 |
| E1.4 | `ping` devuelve versión y tiempo encendido | §5 |
| E1.5 | Rechazos `orden_desconocida` y `parametro_invalido` | §5 |
| E1.6 | Evento `modulo.arranque` con versión y causa del reinicio. Todo evento lleva `seq` y `t_ms` | §4, §6 |
| E1.7 | WiFi y Bluetooth deshabilitados | §9.10 |
| E1.8 | Consola de PC: envía órdenes, hace ping cada 2 s y muestra respuestas y eventos | §11.1 |
| E1.9 | CRC, largo máximo de línea y cola de eventos con confirmación **(propuesta)** | C2, C4 |

**Prueba:** 1000 pings sin pérdidas. Enviar JSON roto, órdenes inexistentes y líneas muy largas: el módulo responde con error o descarta, y nunca se cuelga.

**Terminada cuando:** la consola muestra el arranque y mantiene la conexión 1 hora.

## E2. Configuración persistente

| Req. | Requisito | Origen |
| --- | --- | --- |
| E2.1 | `config.leer` y `config.escribir` para todos los parámetros de §10, guardados en memoria no volátil | §5, §10 |
| E2.2 | Valores iniciales de §10 cuando no hay configuración guardada | §10 |
| E2.3 | Validar rangos, con máximos absolutos de seguridad fijos **(propuesta)** | A10 |
| E2.4 | Definir los nombres JSON de cada parámetro **(propuesta)** | C8 |

**Prueba:** cambiar cada parámetro, cortar la energía y verificar que se conserva. Un valor fuera de rango se rechaza y no modifica nada.

**Terminada cuando:** ningún valor de §10 está fijo en el código.

## E3. Salidas seguras

Va antes que cualquier actuador: primero se prueba que todo se apaga.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E3.1 | Todas las salidas inactivas en arranque, reset y cuelgue. Watchdog activo | §9.3, B2 |
| E3.2 | Tras arrancar, rechazar actuaciones con `estado_no_leido` hasta recibir `estado` | §7.6, §9.8 |
| E3.3 | Sin órdenes válidas durante 6 s: apagar todo y emitir `modulo.seguro`. Para volver a actuar, exigir `estado` | §7.6, §9.4 |
| E3.4 | Toda salida de cerradura o solenoide tiene vencimiento. Un `ttl_s` mayor al máximo se rechaza | §9.5 |
| E3.5 | `servicio.probar` para accionar una salida, con tiempo obligatorio **(el tiempo es propuesta)** | §5, A10 |
| E3.6 | Evento `error` si falla el bus I2C o un expansor | §6 |

**Prueba (con LED comunes en lugar de actuadores):** encender una salida y, en cada caso, verificar que se apaga: vencimiento, cable desconectado, botón de reset, cuelgue provocado y corte de energía.

**Terminada cuando:** los 5 casos pasan 10 veces seguidas.

## E4. Microswitches

| Req. | Requisito | Origen |
| --- | --- | --- |
| E4.1 | Leer cajón cerrado, casete presente y reposo del tambor, con antirrebote de 30 ms | §3.1, §3.2, §10 |
| E4.2 | `cajon.abierto` y `cajon.cerrado`, con indicación de si había orden vigente | §6 |
| E4.3 | `cajon.abierto_excedido` a los 120 s | §6, §10 |
| E4.4 | `adu.casete_presente` y `adu.casete_ausente`, marcado como no solicitado si no hubo orden | §6, §7.4 |
| E4.5 | `estado` informa cajón, casete y tambor. Peso y puerto se suman en E5 y E6 | §5 |

**Prueba:** accionar cada microswitch 50 veces a mano: 50 pares de eventos, sin dobles ni faltantes.

**Terminada cuando:** pasa la prueba de aceptación 10.

## E5. Balanza

| Req. | Requisito | Origen |
| --- | --- | --- |
| E5.1 | Lectura como mediana de 5 muestras, en gramos con un decimal y marca de estable | §8 |
| E5.2 | `adu.peso`, `adu.tara` y `adu.calibrar`, con tara y escala guardadas por ADU | §5, §8 |
| E5.3 | Lectura simultánea con SCK común. Una balanza en falla no bloquea a las demás y emite `error` | §6, §8 |
| E5.4 | `adu.casete_asentado` con el peso al insertar un casete | §7.4 |
| E5.5 | `adu.peso_cambio` al superar 3 g en reposo, comparando solo lecturas estables **(la referencia es propuesta)** | §8, B8 |

**Prueba:** calibrar con un patrón, pesarlo 20 veces y anotar la dispersión. Dejar la balanza quieta varias horas y contar falsas alarmas. Desconectar el HX711 y verificar el evento `error`.

**Terminada cuando:** pasan las pruebas 9, 12 y 13 en banco, o se acuerda otra célula o tolerancia (B7). El resultado con la célula de 1 kg no vale para la de 5 kg.

## E6. Sensor del puerto

| Req. | Requisito | Origen |
| --- | --- | --- |
| E6.1 | Lectura diferencial: emisor encendido menos emisor apagado | §3.5 |
| E6.2 | "Ocupado" exige 5 lecturas coincidentes, una cada 20 ms | §3.5, §10 |
| E6.3 | Umbral por ADU guardado, y lectura cruda en `servicio.probar` | §3.5 |
| E6.4 | Eventos `adu.puerto_ocupado` y `adu.puerto_libre`, y dato en `estado` | §5, §6 |
| E6.5 | Detectar saturación por luz intensa y no girar **(propuesta)** | A13 |

**Prueba:** 50 colocaciones y retiros por cada tipo de unidad (opaca y transparente), con luz normal y con luz fuerte.

**Terminada cuando:** no hay errores de detección, o se decide pasar a 38 kHz (§12.1).

## E7. Luz del puerto

| Req. | Requisito | Origen |
| --- | --- | --- |
| E7.1 | `adu.led` con r, g, b, w y modos fijo, parpadeo y apagado | §5 |
| E7.2 | 6 o 4 LED según configuración | §10 |
| E7.3 | Límite de brillo según la fuente **(propuesta)** | B10 |

**Prueba:** cada color y modo durante 10 minutos, con la consola conectada. Confirmar si hace falta el adaptador de nivel (§12.5).

**Terminada cuando:** no hay parpadeos falsos ni se altera la comunicación.

## E8. Motor de operaciones

La lógica común a toda orden que mueve algo. Se prueba con una operación simulada, sin hardware.

| Req. | Requisito | Origen |
| --- | --- | --- |
| E8.1 | Respuesta inmediata `aceptada` o `error`, y resultado final con el mismo `op` | §4 |
| E8.2 | Una operación por cajón. La segunda se rechaza con `ocupado` | §9.6 |
| E8.3 | Un `op` ya ejecutado devuelve el resultado original sin mover nada. Guardar al menos 16 | §9.1 |
| E8.4 | Los `op` sobreviven a un reinicio y los pings no ocupan lugar **(propuesta)** | A1, A2 |
| E8.5 | `abortar` detiene e informa en qué punto quedó | §5 |
| E8.6 | `ping`, `estado` y `adu.peso` se atienden siempre. `abortar`, `adu.led` y `config.leer` también **(propuesta)** | §9.6, A9 |
| E8.7 | Tabla única de resultados y motivos **(propuesta)** | C6 |

**Prueba:** repetir un `op` durante la operación, al terminar, después de 100 pings y después de un reinicio. Enviar dos órdenes juntas. Abortar a la mitad.

**Terminada cuando:** en ningún caso la operación simulada se ejecuta dos veces.

## E9. Motor del tambor y atasco

| Req. | Requisito | Origen |
| --- | --- | --- |
| E9.1 | Una vuelta: el microswitch se libera y vuelve a pulsarse. Luego frenar | §7.1 |
| E9.2 | Un solo motor por vez, con potencia configurable | §3.2, §10 |
| E9.3 | Sin reposo en 7 s: frenar, `adu.atasco`, reversa de 1 s (si está habilitada) y un reintento | §7.2, §10 |
| E9.4 | Si vuelve a fallar: `adu.fuera_de_servicio` hasta recibir `adu.rehabilitar` | §7.2 |
| E9.5 | No iniciar un giro con el puerto ocupado. Verificar puerto y peso también antes de la reversa y del reintento **(la segunda parte es propuesta)** | §9.9, A5, A6 |
| E9.6 | Exigir tambor en reposo y agregar `adu.reposicionar` **(propuesta)** | A4 |

**Prueba:** 100 vueltas sin carga, midiendo el tiempo de cada una. Frenar el eje **solo con una pinza o un freno mecánico, no con los dedos**. Reiniciar a mitad de un giro.

**Terminada cuando:** las 100 vueltas terminan en reposo y pasan las pruebas 4 y 5 en banco.

## E10. Traba del casete y cerradura

| Req. | Requisito | Origen |
| --- | --- | --- |
| E10.1 | `adu.liberar_casete`: energiza hasta que sale el casete o vence `ttl_s`, e informa | §7.4 |
| E10.2 | `cajon.abrir`: energiza hasta que abre o vence `ttl_s` | §7.5 |
| E10.3 | Salidas previstas para el tope parcial y el vibrador, deshabilitadas por configuración | §3.1, §3.2 |
| E10.4 | Definir el modo "parcial" sin tope y el tiempo del tope en modo "total" **(propuesta)** | A7, A8 |
| E10.5 | Resultado final también en estas dos órdenes **(propuesta)** | C7 |

**Prueba:** abrir con y sin retiro, dejar vencer el tiempo y pedir un `ttl_s` excesivo. Cortar la energía con la salida activa. Medir la temperatura del solenoide a 30 s.

**Terminada cuando:** pasa la prueba 15 y el solenoide no supera la temperatura de su hoja de datos.

## E11. Entrega de unidades

| Req. | Requisito | Origen |
| --- | --- | --- |
| E11.1 | `adu.entregar`, con condiciones previas: casete presente, ADU en servicio, puerto libre | §7.1 |
| E11.2 | Secuencia: pesar, girar, reposar, pesar, evaluar | §7.1 |
| E11.3 | Los 5 casos de la tabla de evaluación, con `adu.unidad_entregada`, `adu.vuelta_vacia` y `adu.discrepancia` | §7.1 |
| E11.4 | Hasta 3 vueltas vacías y luego `sin_entrega` | §7.1 |
| E11.5 | Entre unidades, esperar el retiro hasta 60 s y luego `retiro_pendiente` | §7.1 |
| E11.6 | Informar lo medido, nunca lo ordenado | §9.2 |
| E11.7 | Recordar si el puerto estuvo ocupado desde el inicio del giro **(propuesta)** | A3 |
| E11.8 | Rechazar tolerancias ambiguas y detenerse si falla la balanza o falta el casete **(propuesta)** | A11, A12 |

**Prueba:** primero los 5 casos de la tabla con sensores simulados; después con la ADU real: 1 unidad, varias, casete vacío, retiro muy rápido y sin retiro.

**Terminada cuando:** pasan las pruebas 2, 3, 6, 7 y 8, y 20 entregas seguidas coinciden con el conteo a mano.

## E12. Vaciado y ciclo del casete

| Req. | Requisito | Origen |
| --- | --- | --- |
| E12.1 | `adu.vaciar`: repetir la entrega hasta 2 vueltas vacías seguidas, y devolver cantidad y peso final | §7.3 |
| E12.2 | Ciclo completo: vaciar, liberar, retirar, insertar, asentar y retirar la tapa de traslado | §7.3, §7.4 |

**Prueba:** vaciar con 0, 1 y 5 unidades. Hacer el ciclo completo 5 veces.

**Terminada cuando:** pasa la prueba 11.

## E13. Integración con 3 ADU y aceptación

| Req. | Requisito | Origen |
| --- | --- | --- |
| E13.1 | Las 3 ADU funcionan con su propia calibración y umbrales | §1, §8 |
| E13.2 | Las 15 pruebas de aceptación, en banco y luego en el carro | §1, §11.3 |

**Prueba:** las 15 pruebas con un registro firmado de resultados. Después de cualquier corrección, repetir las pruebas afectadas.

**Terminada cuando:** Synexia acepta las 15.

## E14. Entrega final

| Req. | Requisito | Origen |
| --- | --- | --- |
| E14.1 | Código en el repositorio que indique Synexia, con el entorno documentado | §11.1 |
| E14.2 | Tabla final de pines | §11.1 |
| E14.3 | Instrucciones para compilar, grabar y calibrar | §11.1 |
| E14.4 | Consola de PC | §11.1 |

**Prueba:** otra persona compila, graba y calibra siguiendo solo las instrucciones.

## Dónde se cubre cada prueba de aceptación

Se prueban por primera vez en la etapa indicada y se repiten todas en E13.

| Prueba | Etapa | Prueba | Etapa | Prueba | Etapa |
| --- | --- | --- | --- | --- | --- |
| 1. 100 entregas | E13 | 6. Puerto ocupado | E11 | 11. Vaciar 5 | E12 |
| 2. Mismo `op` | E8, E11 | 7. Sin retiro | E11 | 12. Insertar casete | E5 |
| 3. Desconexión | E3, E11 | 8. Casete vacío | E11 | 13. Pesar 20 veces | E5 |
| 4. Reinicio en giro | E9 | 9. Sacar unidad a mano | E5 | 14. Dos órdenes | E8 |
| 5. Frenar el tambor | E9 | 10. Abrir sin orden | E4 | 15. Corte de energía | E10 |

## Definiciones que faltan de Synexia

| Antes de | Hay que cerrar |
| --- | --- |
| E1 | Cola de eventos y CRC (C2, C4). Se puede empezar sin esto, pero cambiarlo después cuesta más |
| E3 | Apagado por hardware definitivo: RESET o corte general (B2). El banco no depende de esto |
| E5 | Peso mínimo de unidad y máximo del casete (B7) |
| E6 y E7 | Envío del TCRT5000 y la tira LED (B6), circuito del emisor (B3) y saturación por luz (A13) |
| E8 | Memoria de operaciones y órdenes permitidas (A1, A2, A9) |
| E9 | Alimentación de 12 V (B5), tambor y atasco (A4, A5, A6) |
| E10 | Solenoide (B1), cerradura (§12.2) y tope (A7, A8) |
| E11 | Retiro rápido y casos de falla (A3, A11, A12) |

## Fuera de este plan

- **Aplicación y API de la Raspberry Pi:** la especificación las deja fuera del encargo. Si también te tocan, llevan su propio plan. Podrían empezar después de E2 contra un simulador del módulo.
- **RS-485 y cajón de 6 ADU:** etapa posterior. E0 y E1 los dejan previstos.
