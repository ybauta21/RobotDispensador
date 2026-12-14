<!-- Transcripción de Argos_Especificacion_Firmware_Modulo_Cajon_v1.1.docx. Contenido del cliente sin cambios; observaciones en Argos_Observaciones_v1.1.md. CONFIDENCIAL -->

# ARGOS: Especificación de firmware

*Módulo de electrónica del cajón dispensador*

Versión 1.1 (borrador para revisión) | 16 de noviembre de 2026

Synexia | Proyecto Argos | Responsable de producto: Gastón Duarte

*Confidencial. Se entrega bajo acuerdo de confidencialidad. Reemplaza al Contrato de Dispositivo v0.2 en todo lo referente al firmware.*

# 1. Alcance del encargo

Este documento especifica el firmware del módulo de electrónica de un cajón dispensador de Argos. El módulo recibe órdenes de un controlador (una Raspberry Pi) y maneja los motores, cerraduras, luces, balanzas y sensores del cajón.

**Qué se entrega:** un firmware para ESP32 que implementa las órdenes de la sección 5, emite los eventos de la sección 6, ejecuta las secuencias de la sección 7 y cumple las reglas de seguridad de la sección 9, verificado con las pruebas de la sección 11.

**Primer objetivo:** un cajón con tres unidades de dispensación (ADU) funcionando en banco y luego en el carro del prototipo.

**Queda fuera de este encargo:**

- La aplicación de pantalla, el backend, la base de datos y los usuarios. Corren en la Raspberry Pi y en la nube.
- La biometría y las cámaras.
- La devolución de medicación: no tiene hardware en el equipo, es un flujo de software.
- El diseño mecánico y el diseño eléctrico de las placas. El armado del módulo lo hace Synexia; el programador define el mapa de pines (sección 3.4).

# 2. El sistema en una página

| **Parte** | **Qué es** | **Qué hace** |
| --- | --- | --- |
| Controlador | Raspberry Pi con pantalla táctil, una por carro | Corre la aplicación. Decide qué se entrega, a quién y cuándo. Envía órdenes y recibe eventos. |
| Módulo de cajón | ESP32 con expansores, drivers y fuentes, uno por cajón | Ejecuta las órdenes sobre el hardware del cajón. Es lo que programa este encargo. |
| ADU | Unidad de dispensación. Hasta 6 por cajón, 3 en el prototipo | No tiene microcontrolador. Se conecta al módulo con un único conector de 16 vías. |
| Casete | Depósito removible de cada ADU | Contiene las unidades a granel. No tiene electrónica. |

**Cómo entrega una ADU:** un motor hace girar un tambor. Cada vuelta completa saca una unidad del casete y la deja en el puerto de retiro, donde el usuario la toma. Un microswitch marca la posición de reposo del tambor (una pulsación por vuelta).

**Cómo se verifica:** una célula de carga pesa el casete entero. Cada unidad entregada baja el peso en un valor conocido. Un sensor infrarrojo en el puerto indica si hay una unidad esperando ser retirada.

**Regla de frontera:** el firmware no conoce drogas, pacientes, usuarios ni permisos. Solo conoce posiciones físicas (cajón, ADU), gramos y tiempos. Toda decisión clínica y de autorización la toma el controlador.

# 3. Hardware a controlar

## 3.1 Por cada ADU

| **Elemento** | **Componente** | **Interfaz** | **Notas** |
| --- | --- | --- | --- |
| Motor del tambor | N20 12 V con reductor, 200 rpm, más sinfín | L298N: IN1, IN2 y PWM | Unas 14 rpm en el tambor: una vuelta dura cerca de 4,3 s. IN1 = IN2 frena. |
| Reposo del tambor | Microswitch KW12-3 | Entrada digital | Una pulsación por vuelta. Requiere antirrebote. |
| Sensor del puerto | TCRT5000 suelto, en modo reflexión | Salida al emisor y entrada analógica | Indica puerto ocupado o libre. Lectura diferencial: ver sección 3.5. |
| Luz del puerto | Tira SK6812 RGBW, 6 LED (4 en la ADU chica) | Una línea de datos por ADU | Alimentada a 5 V. Puede requerir adaptador de nivel 74AHCT125. |
| Balanza | Célula de carga de 5 kg (1 kg en la ADU chica) con HX711 | DT por ADU, SCK común | HX711 alimentado a 3,3 V. |
| Traba del casete | Solenoide 24 V, 0,57 A | MOSFET con diodo 1N4007 | Sin corriente = casete trabado. Se energiza solo para liberar. |
| Casete presente | Microswitch KW12-3 | Entrada digital | Requiere antirrebote. |
| Vibrador | Motor 12 V (solo en un modelo de ADU, en prueba) | MOSFET | Prever la salida. Deshabilitado por configuración. |

## 3.2 Por cada cajón

| **Elemento** | **Componente** | **Interfaz** | **Notas** |
| --- | --- | --- | --- |
| Cerradura del cajón | Cerradura electrónica 12 V | Relé | Sin corriente = cerrado. Confirmar si abre por pulso. |
| Cajón cerrado | Microswitch KW12-3 | Entrada digital | Detecta apertura con o sin orden previa. |
| Tope de apertura parcial | Pestillo a solenoide | MOSFET | Hardware previsto para una segunda etapa. Prever la salida y un parámetro "presente". |
| Procesador | ESP32 DevKit de 38 pines | | WiFi y Bluetooth deshabilitados (regla 9.10). |
| Expansores | MCP23017, 2 por cajón (3 en el cajón de 6 ADU) | I2C | Para IN1/IN2, MOSFET y microswitches. |
| Drivers de motor | L298N, uno cada dos ADU | | Un único PWM para todo el cajón: gira un motor por vez. |
| Alimentación | Fuente 24 V; conversores a 12 V y a 5 V | | 3,3 V del ESP32 para MCP23017 y HX711. |

## 3.3 Conector de la ADU (Micro-Fit 3.0 de 16 vías)

Orden de vías propuesto. Las vías 13 y 14 cambiaron respecto de la versión anterior para alojar el sensor del puerto.

| **Vía** | **Señal** | **Vía** | **Señal** |
| --- | --- | --- | --- |
| 1 | Motor + | 9 | HX711 SCK |
| 2 | Motor − | 10 | \+24 V solenoide del casete |
| 3 | Microswitch del tambor | 11 | Solenoide − (MOSFET) |
| 4 | \+5 V LED | 12 | Microswitch de casete presente |
| 5 | Datos LED | 13 | Sensor IR del puerto: colector del fototransistor |
| 6 | GND común | 14 | Sensor IR del puerto: ánodo del emisor |
| 7 | \+3,3 V HX711 | 15 | Vibrador +12 V |
| 8 | HX711 DT | 16 | Vibrador − (MOSFET) |

## 3.4 Mapa de pines

El mapa de pines del ESP32 y de los expansores lo define el programador y forma parte del entregable. Restricciones:

- Directo al ESP32: datos LED (uno por ADU), DT de cada HX711 (pueden ir en GPIO 34 a 39, solo entrada), SCK común, PWM único de motores, relé de la cerradura y comunicación con el controlador.
- Por MCP23017: IN1/IN2 de cada motor, compuertas de los MOSFET y todos los microswitches.
- No usar los pines de arranque (GPIO 0, 2, 12, 15) para salidas de actuadores.
- Durante el arranque y el reset, todo actuador debe quedar inactivo por hardware (resistencias de pull-down donde haga falta). Si el diseño lo requiere, indicarlo a Synexia.
- Con 6 ADU el ESP32 queda justo de pines: diseñar el mapa para el caso de 6, aunque el prototipo tenga 3.

## 3.5 Sensor del puerto

El sensor es un TCRT5000 suelto (emisor infrarrojo y fototransistor en una misma cápsula), montado a pocos milímetros de donde queda apoyada la unidad en el puerto. Trabaja por reflexión: con una unidad delante, el fototransistor recibe la luz del emisor.

- Las resistencias del emisor y del fototransistor van en el módulo del cajón, no en la ADU. Valores de partida: 150 Ω en serie con el emisor desde 5 V y 10 kΩ de carga en el fototransistor a 3,3 V. Se ajustan en banco.
- El emisor se enciende y se apaga desde el firmware. Cada lectura compara la señal con el emisor encendido contra la señal con el emisor apagado; la diferencia es lo que se evalúa contra el umbral. Así se descarta la luz ambiente, que con el cajón abierto bajo luces de quirófano puede ser intensa.
- "Puerto ocupado" exige varias lecturas seguidas coincidentes (parámetro en la sección 10).
- En el prototipo de 3 ADU la señal se lee con el conversor analógico del ESP32 (ADC1). Para el cajón de 6 ADU no alcanzan las entradas analógicas: proponer la solución (comparador, o lectura digital con la carga adecuada).
- El umbral es por ADU y se guarda en memoria no volátil. Incluir en servicio.probar la lectura cruda del sensor para poder calibrarlo.

# 4. Comunicación con el controlador

**Medio físico:** USB serie (el puerto del DevKit), 115200 baudios, 8N1. En una etapa posterior se pasa a un bus RS-485 que recorre todos los cajones. La capa de transporte debe quedar aislada del resto del código para que ese cambio no toque la lógica.

**Formato:** un mensaje JSON por línea, UTF-8, terminado en salto de línea. Los mensajes de log de depuración no deben salir por este puerto.

**Direccionamiento:** cada módulo tiene un número de cajón configurable. Las ADU se numeran de 1 a 6 de izquierda a derecha. El campo "cajon" va en todos los mensajes para que el protocolo sirva sin cambios en RS-485.

**Identificador de operación:** toda orden lleva un campo "op" único generado por el controlador. Toda respuesta y todo evento que resulte de esa orden lo repite.

**Respuesta en dos tiempos:** el módulo contesta de inmediato "aceptada" o "error". Las órdenes largas (entregar, vaciar) envían después sus eventos y un resultado final con el mismo "op".

**Tiempo:** el módulo no tiene reloj de fecha y hora. Cada evento lleva "seq" (contador que no se repite desde el arranque) y "t\_ms" (milisegundos desde el arranque). La fecha y hora real la pone el controlador al recibirlo.

**Señal de vida:** el controlador envía "ping" cada 2 s. Si el módulo pasa 6 s sin recibir ninguna orden válida, entra en estado seguro (regla 9.4).

```text
→ {"op":"a7f3c2","cmd":"adu.entregar","cajon":1,"adu":2,
   "cantidad":2,"peso_unit_g":31.0,"tol_g":2.0}
← {"op":"a7f3c2","estado":"aceptada"}
← {"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,
   "n":1,"delta_g":30.6,"seq":412,"t_ms":88123}
← {"evento":"adu.puerto_libre","cajon":1,"adu":2,"seq":413,"t_ms":91540}
← {"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,
   "n":2,"delta_g":31.3,"seq":414,"t_ms":97001}
← {"op":"a7f3c2","estado":"ok","entregadas":2,"delta_total_g":61.9,"peso_g":512.4}
```

# 5. Órdenes del controlador al módulo

| **Orden** | **Parámetros** | **Qué hace y qué devuelve** |
| --- | --- | --- |
| ping | | Señal de vida. Devuelve versión de firmware y tiempo encendido. |
| estado | cajon | Estado completo: cajón abierto o cerrado; por ADU: casete presente, peso, puerto ocupado, tambor en reposo, en servicio o fuera de servicio, última falla. Habilita la operación tras un arranque (regla 9.8). |
| config.leer<br>config.escribir | parámetros de la sección 10 | Lee o guarda parámetros en memoria no volátil. |
| cajon.abrir | cajon, modo, ttl\_s | modo "parcial": libera la cerradura y deja puesto el tope. modo "total": libera cerradura y tope. Vencido ttl\_s deja de energizar. |
| adu.entregar | cajon, adu, cantidad,<br>peso\_unit\_g, tol\_g | Entrega n unidades de a una (sección 7.1). Un evento por unidad. Resultado final: "ok", "parcial" o "error", con cuántas entregó. |
| adu.vaciar | cajon, adu,<br>peso\_unit\_g, tol\_g | Entrega todas las unidades que queden, de a una, hasta dar dos vueltas seguidas sin entregar (sección 7.3). Devuelve cuántas salieron y el peso final. |
| adu.peso | cajon, adu | Peso en gramos y marca de lectura estable. |
| adu.tara | cajon, adu | Fija el cero de la balanza con el asiento vacío. Guarda en memoria no volátil. |
| adu.calibrar | cajon, adu,<br>peso\_patron\_g | Con un peso conocido apoyado, calcula y guarda el factor de escala. |
| adu.led | cajon, adu,<br>r, g, b, w, modo | Luz del puerto. Modos: fijo, parpadeo, apagado. |
| adu.liberar\_casete | cajon, adu, ttl\_s | Energiza el solenoide para que se pueda extraer el casete. Se rechaza si hay una operación en curso en esa ADU. |
| adu.rehabilitar | cajon, adu | Vuelve a poner en servicio una ADU que quedó fuera de servicio por atasco. |
| servicio.probar | cajon, salida o entrada | Modo de servicio: acciona una salida suelta o lee una entrada suelta. Para puesta en marcha y diagnóstico. |
| abortar | op | Cancela la operación en curso. El módulo frena el motor e informa en qué punto quedó. |

Errores de rechazo normalizados (campo "motivo"): ocupado, casete\_ausente, puerto\_ocupado, fuera\_de\_servicio, estado\_no\_leido, parametro\_invalido, orden\_desconocida.

# 6. Eventos del módulo al controlador

Todo cambio físico genera un evento, lo haya pedido el controlador o no. Es la base del registro de auditoría: si alguien abre un cajón o saca un casete por fuera del sistema, tiene que quedar constancia.

| **Evento** | **Cuándo se emite** |
| --- | --- |
| modulo.arranque | Al encender o reiniciar. Incluye versión y causa del reinicio. |
| modulo.seguro | El módulo entró en estado seguro por falta de señal de vida. |
| cajon.abierto<br>cajon.cerrado | Cambió el microswitch del cajón. Indica si había una orden de apertura vigente. |
| cajon.abierto\_excedido | El cajón sigue abierto pasado el tiempo configurado. |
| adu.unidad\_entregada | Una unidad llegó al puerto, confirmada por balanza y sensor. Incluye la variación de peso. |
| adu.vuelta\_vacia | El tambor dio una vuelta y no entregó nada. |
| adu.puerto\_ocupado<br>adu.puerto\_libre | Cambió el sensor del puerto. |
| adu.discrepancia | Balanza y sensor no coinciden, o el peso bajó más de una unidad. Incluye los valores medidos. |
| adu.atasco | El tambor no llegó al reposo en el tiempo máximo. |
| adu.fuera\_de\_servicio | La ADU quedó deshabilitada tras agotar los reintentos. |
| adu.casete\_presente<br>adu.casete\_ausente | Cambió el microswitch del casete. |
| adu.casete\_asentado | Tras insertar un casete, la balanza logró una lectura estable. Incluye el peso. |
| adu.peso\_cambio | Con la ADU en reposo, el peso cambió más que el umbral configurado. Incluye peso anterior y actual. |
| error | Falla de un componente: HX711 sin respuesta, bus I2C, expansor, etc. Incluye posición y código. |

# 7. Secuencias

## 7.1 Entrega de una unidad

1.  **Condiciones previas:** casete presente, ADU en servicio, puerto libre. Si algo falla, rechazar con el motivo.
2.  **Pesada inicial:** con el motor parado, tomar el peso inicial P0 (sección 8).
3.  **Giro:** encender el motor en sentido de entrega. Esperar a que el microswitch del tambor se libere y vuelva a pulsarse: eso es una vuelta. Frenar.
4.  **Pesada final:** esperar el tiempo de reposo y tomar el peso final P1.
5.  **Evaluación:** ver la tabla siguiente.
6.  **Espera de retiro:** si quedan unidades por entregar, esperar a que el sensor indique puerto libre antes del siguiente giro. Si no se libera en el tiempo configurado, terminar con resultado "parcial" y motivo retiro\_pendiente.

| **Sensor del puerto** | **Baja de peso (P0 − P1)** | **Resultado** |
| --- | --- | --- |
| Ocupado | Una unidad, dentro de la tolerancia | Unidad entregada. Emitir evento y seguir. |
| Libre | Cero, dentro de la tolerancia | Vuelta vacía. Reintentar hasta completar 3 vueltas; si ninguna entrega, terminar con motivo sin\_entrega. |
| Ocupado | Cero | Discrepancia. Detener, emitir evento, resultado "parcial". |
| Libre | Una unidad | Discrepancia. Detener, emitir evento, resultado "parcial". |
| Cualquiera | Más de una unidad, o fuera de tolerancia | Discrepancia. Detener, emitir evento, resultado "parcial". |

Ante una discrepancia el módulo no intenta corregir: informa lo medido y se detiene. Qué hacer lo decide el controlador.

**El tambor nunca gira con el puerto ocupado (regla 9.9).**

## 7.2 Atasco

1.  Si el tambor no llega al reposo en el tiempo máximo de vuelta, frenar y emitir adu.atasco.
2.  Girar en sentido contrario durante el tiempo de reversa configurado y frenar.
3.  Reintentar el giro de entrega una vez.
4.  Si vuelve a fallar: ADU fuera de servicio, evento adu.fuera\_de\_servicio y resultado "parcial". No se vuelve a mover hasta recibir adu.rehabilitar.

La reversa es configurable (se puede deshabilitar) porque todavía hay que validarla en el banco con el mecanismo real. El driver L298N no mide corriente: el atasco se detecta por tiempo.

## 7.3 Vaciado previo al retiro del casete

Un casete solo se extrae vacío. Cuando el controlador necesita retirar uno con unidades adentro, envía adu.vaciar. El módulo repite la secuencia 7.1, esperando el retiro de cada unidad del puerto, hasta dar dos vueltas seguidas sin entregar. Devuelve cuántas salieron y el peso final. El controlador compara ese peso con el del casete vacío y recién entonces envía adu.liberar\_casete.

Si el peso final indica que quedó una unidad trabada, el módulo no hace nada más: lo resuelve el controlador con el usuario.

## 7.4 Inserción y retiro del casete

- **Inserción:** al pulsarse el microswitch del casete, emitir adu.casete\_presente. Cuando la balanza logra una lectura estable, emitir adu.casete\_asentado con el peso. El controlador usa ese peso para verificar la carga declarada y maneja la luz del puerto con adu.led.
- **Tapa de traslado:** el casete llega con una tapa de traslado que el usuario retira después de la pesada. Esa baja de peso se informa como adu.peso\_cambio; el controlador la interpreta.
- **Retiro:** con adu.liberar\_casete se energiza el solenoide durante ttl\_s. Al soltarse el microswitch, emitir adu.casete\_ausente y cortar el solenoide. Si vence el tiempo sin retiro, cortar el solenoide e informar.
- **Retiro no autorizado:** un casete que desaparece sin orden de liberación previa genera igual adu.casete\_ausente, marcado como no solicitado.

## 7.5 Cajón

- cajon.abrir energiza la cerradura (y el tope, en modo total) hasta que el microswitch indique cajón abierto o venza ttl\_s, lo que ocurra primero.
- La apertura y el cierre se informan siempre, con o sin orden previa.
- El firmware no condiciona la entrega al estado del cajón: el usuario retira del puerto con el cajón en apertura parcial. Ver sección 12.

## 7.6 Arranque y estado seguro

- **Arranque:** todos los actuadores apagados. No mover ningún motor por iniciativa propia, aunque un tambor no esté en reposo: informarlo en el estado. Emitir modulo.arranque y rechazar toda orden de actuación con estado\_no\_leido hasta recibir una orden estado.
- **Estado seguro:** frenar motores, cortar solenoides y cerradura, abortar la operación en curso, emitir modulo.seguro. Sale del estado seguro al volver a recibir órdenes válidas, y exige una orden estado antes de actuar.

# 8. Balanza

- Pesar siempre con el motor de esa ADU parado y después del tiempo de reposo. Evitar conmutar solenoides durante la lectura.
- Una lectura es la mediana de 5 muestras. Es "estable" si esas muestras caben en una ventana configurable.
- Tara y factor de escala por ADU, guardados en memoria no volátil.
- Informar en gramos con un decimal.
- El firmware no conoce el peso de ninguna presentación: peso\_unit\_g y tol\_g llegan en cada orden y solo valen para esa orden.
- Con la ADU en reposo, vigilar el peso y emitir adu.peso\_cambio cuando supere el umbral. Así se detecta una apertura manual del casete con llave.
- SCK es común a todos los HX711 del cajón: las lecturas son simultáneas. Tenerlo en cuenta en el diseño del muestreo.

# 9. Reglas de seguridad

Estas reglas no se negocian. Ante un conflicto con cualquier otra parte del documento, mandan ellas.

## 9.1 Nada se entrega dos veces

Si llega una orden con un "op" ya ejecutado, el módulo devuelve el resultado original y no mueve nada. Conservar al menos las últimas 16 operaciones.

## 9.2 La balanza manda, no el motor

Lo entregado es lo que confirma la balanza junto con el sensor del puerto. El módulo informa lo que midió, nunca lo que se le ordenó.

## 9.3 Sin energía, todo queda cerrado

Cerradura y solenoides traban sin corriente. Ninguna salida de actuador puede quedar activa durante el arranque, un reset o un cuelgue. Usar el watchdog de hardware.

## 9.4 Si el controlador desaparece, el módulo se cierra solo

Sin señal de vida durante el tiempo configurado, estado seguro (sección 7.6).

## 9.5 Toda apertura tiene vencimiento

Ninguna cerradura ni solenoide queda energizado sin un tiempo máximo. Si ttl\_s supera el máximo configurado, se rechaza la orden.

## 9.6 Una operación por vez

Un cajón ejecuta una sola operación de movimiento a la vez. Una segunda orden se rechaza con "ocupado", no se encola. Las órdenes de lectura (ping, estado, adu.peso) se atienden siempre.

## 9.7 El firmware no decide nada clínico

Si la orden es válida y las condiciones físicas se cumplen, se ejecuta. No hay nombres de drogas, pesos de presentaciones ni permisos dentro del firmware.

## 9.8 Después de un reinicio, el estado es desconocido

El módulo no recuerda operaciones a medio hacer ni las retoma. Informa el arranque y espera la orden estado.

## 9.9 El tambor no gira con el puerto ocupado

Protege al usuario y evita que se acumulen unidades en el puerto.

## 9.10 Sin radio

WiFi y Bluetooth deshabilitados en el firmware. La única vía de comunicación es el cable al controlador.

# 10. Parámetros configurables

Valores iniciales para el banco. Se ajustan con el equipo real, por eso ninguno puede quedar fijo en el código.

| **Parámetro** | **Valor inicial** | **Comentario** |
| --- | --- | --- |
| Número de cajón | 1 | |
| Cantidad de ADU | 3 | Hasta 6. |
| LED por ADU | 6 | 4 en la ADU chica. |
| Potencia del motor (PWM) | 100 % | |
| Tiempo máximo de vuelta | 7 s | La vuelta normal dura unos 4,3 s. |
| Reposo antes de pesar | 1 s | |
| Ventana de lectura estable | 0,5 g | A ajustar según la célula. |
| Vueltas sin entrega antes de terminar | 3 | En adu.vaciar: 2 seguidas. |
| Reversa habilitada | sí | A validar en banco. |
| Tiempo de reversa | 1 s | Cerca de un cuarto de vuelta. |
| Reintentos tras atasco | 1 | |
| Espera de retiro del puerto | 60 s | |
| Señal de vida: límite | 6 s | El controlador envía ping cada 2 s. |
| Máximo de ttl\_s de la cerradura | 30 s | |
| Máximo de ttl\_s del solenoide del casete | 30 s | Limita el calentamiento del solenoide. |
| Cajón abierto excedido | 120 s | |
| Umbral de adu.peso\_cambio | 3 g | |
| Antirrebote de microswitches | 30 ms | |
| Umbral del sensor del puerto (por ADU) | a calibrar | Diferencia entre emisor encendido y apagado. |
| Lecturas coincidentes del sensor del puerto | 5 | Una cada 20 ms. |
| Tope de apertura parcial presente | no | Pasa a "sí" cuando se instale. |
| Vibrador presente | no | |

# 11. Entregables y pruebas de aceptación

## 11.1 Entregables

- Código fuente completo en el repositorio que indique Synexia. El entorno (ESP-IDF, Arduino o PlatformIO) lo elige el programador y lo deja documentado.
- Tabla final de pines del ESP32 y de los expansores.
- Instrucciones para compilar, grabar y calibrar las balanzas.
- Un programa de consola para la PC que envíe órdenes y muestre respuestas y eventos, para usar en las pruebas.

## 11.2 Qué aporta Synexia

- Un kit de banco con todos los componentes de un cajón: ESP32, expansores, drivers, MOSFET, fuente, un motor, microswitches, célula de carga con HX711, tira LED y solenoide.
- Una ADU completa con casete y unidades de prueba para las pruebas finales.

## 11.3 Pruebas de aceptación

| **\#** | **Prueba** | **Resultado esperado** |
| --- | --- | --- |
| 1 | 100 entregas consecutivas (5 cargas del casete), de a 1 y de a varias | El conteo informado coincide con el real en todas. |
| 2 | Reenviar una orden de entrega con el mismo "op" | Devuelve el resultado original; no entrega. |
| 3 | Desconectar el controlador durante una entrega | A los 6 s: motor frenado, todo cerrado, evento al reconectar. |
| 4 | Reiniciar el módulo en mitad de un giro | Arranca sin mover nada; rechaza órdenes hasta recibir estado. |
| 5 | Frenar el tambor a mano | Atasco, reversa, un reintento y luego fuera de servicio. |
| 6 | Ordenar una entrega con el puerto ocupado | Rechazo con puerto\_ocupado; el tambor no se mueve. |
| 7 | No retirar la unidad del puerto en una entrega de 2 | Resultado "parcial", 1 entregada, motivo retiro\_pendiente. |
| 8 | Casete vacío: ordenar una entrega | Tres vueltas vacías y resultado sin\_entrega. |
| 9 | Sacar una unidad del casete a mano, con la ADU en reposo | Evento adu.peso\_cambio. |
| 10 | Abrir el cajón sin orden previa | Evento cajon.abierto marcado como no solicitado. |
| 11 | adu.vaciar con 5 unidades | 5 entregadas, dos vueltas vacías, peso final igual al del casete vacío. |
| 12 | Insertar un casete cargado | Eventos casete\_presente y casete\_asentado con el peso correcto. |
| 13 | Pesar 20 veces un mismo patrón | Dispersión dentro de la ventana de lectura estable. |
| 14 | Dos órdenes de entrega simultáneas a ADU distintas | La segunda se rechaza con "ocupado". |
| 15 | Cortar la alimentación con una cerradura energizada | Todo queda trabado; al volver, arranque limpio. |

# 12. Puntos abiertos

Ninguno impide empezar. Se cierran durante el trabajo.

| **\#** | **Punto** | **Quién** |
| --- | --- | --- |
| 1 | Sensor del puerto: el TCRT5000 por reflexión se valida en banco con unidades opacas y transparentes y con luz ambiente fuerte. Si no alcanza con las transparentes, se reemplaza por un par modulado a 38 kHz (TSSP4038 + TSAL6200) sobre las mismas vías 13 y 14. | Synexia + programador |
| 2 | Cerradura del cajón: confirmar que traba sin corriente y si abre por pulso o por nivel. | Synexia |
| 3 | Tope de apertura parcial: el hardware llega en una segunda etapa. El firmware lo deja previsto. | Synexia |
| 4 | Módulos MOSFET comprados: confirmar que conmutan con 3,3 V. | Programador |
| 5 | Tira LED: confirmar si responde bien a datos de 3,3 V o necesita el adaptador de nivel. | Programador |
| 6 | Reversa ante atasco: validar en el banco con el mecanismo real. | Synexia + programador |
| 7 | Giro del tambor con el cajón en apertura parcial: confirmar que no hace falta un enclavamiento adicional. | Synexia |
| 8 | Resolución de la célula de 5 kg para unidades livianas: medir en banco. | Programador |
| 9 | Paso a RS-485 para varios cajones: fuera de esta etapa. | Synexia |
| 10 | Sensor del cajón mecánico de emergencia: no pertenece a este módulo. | Synexia |
