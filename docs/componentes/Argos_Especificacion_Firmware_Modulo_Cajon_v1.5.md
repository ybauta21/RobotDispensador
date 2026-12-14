> Conversión automática a Markdown de `Argos_Especificacion_Firmware_Modulo_Cajon_v1.5.docx` (11/12/2026). El .docx es la fuente oficial; ante duda, consultarlo. CONFIDENCIAL.

ARGOS

Sistema de dispensación segura de medicación hospitalaria

ESPECIFICACIÓN DE FIRMWARE

Módulo de electrónica del cajón dispensador

Versión 1.5  |  10 de diciembre de 2026

Synexia  |  Proyecto Argos  |  Uruguay

Autor: Gastón Duarte  |  Responsable de producto

Destinatario: programador del firmware (encargo externo)

Confidencial. Se entrega bajo acuerdo de confidencialidad.

La aplicación la gobierna la Especificación funcional de software (v2.1). Este documento gobierna la interfaz con el módulo y el firmware.

# 1. Alcance del encargo

Este documento especifica el firmware del módulo de electrónica de un cajón dispensador de Argos. El módulo recibe órdenes de un controlador (una Raspberry Pi, una por carro) y maneja los motores, cerraduras, luces, balanzas y sensores del cajón.

Qué se entrega: un firmware para ESP32 que implementa las órdenes de la sección 5, emite los eventos de la sección 6, ejecuta las secuencias de la sección 7 y cumple las reglas de seguridad de la sección 9, verificado con las pruebas de la sección 11. Además, un simulador del módulo para la PC (sección 11.1).

Objetivos, en este orden:

- Protocolo cerrado y simulador funcionando, antes de tener el hardware en la mano.

- Una ADU funcionando en banco.

- Un cajón con tres ADU funcionando en el carro del prototipo. Es el piloto del Hospital Maciel: una ADU de propofol y, si se llega, una de fentanilo.

El diseño tiene que contemplar desde el principio seis ADU por cajón.

Queda fuera de este encargo:

- La aplicación de pantalla, el backend, la base de datos y los usuarios. Corren en la Raspberry Pi y en la nube, y los gobierna la especificación funcional v2.1.

- La biometría y las cámaras.

- Un vibrador para acomodar las ampollas en el casete. Se evaluó y queda fuera de esta versión. Quedan reservadas las vías 15 y 16 del conector y un punto del ciclo de reintento (7.1), para sumarlo después sin rehacer nada.

- El acelerómetro del carro (ADXL343, uno por carro) y la UPS (APC Back-UPS Pro BR900MI, por USB). Los dos van conectados al controlador.

- La devolución de medicación. Hoy es un flujo de software. Si más adelante se agrega hardware de devolución, sería una ADU más con giro inverso (anexo A).

- El diseño mecánico y el eléctrico. El armado del módulo lo hace Synexia. El programador define el mapa de pines (sección 3.4) y propone los circuitos de interfaz donde se indica.

# 2. El sistema en una página

| Parte | Qué es | Qué hace |
|---|---|---|
| Controlador | Raspberry Pi con pantalla táctil, una por carro. | Corre la aplicación. Decide qué se entrega, a quién y cuándo. Envía órdenes y recibe eventos. |
| Módulo de cajón | ESP32 con expansores, drivers y fuentes, uno por cajón. | Ejecuta las órdenes sobre el hardware del cajón. Es lo que programa este encargo. |
| ADU | Unidad de dispensación. Hasta 6 por cajón (5 en el cajón de ADU chicas), 3 en el prototipo. | No tiene microcontrolador. Se conecta al módulo con un único conector de 16 vías. |
| Casete | Depósito removible de cada ADU. | Contiene las unidades a granel. No tiene electrónica: solo un imán que lo identifica como presente. |

Cómo entrega una ADU: un motor hace girar un tambor a través de un sinfín. Cada vuelta completa saca una unidad del casete y la deja en el puerto de retiro, donde el usuario la toma. Un microswitch marca la posición de reposo del tambor: una pulsación por vuelta.

Cómo se confirma cada entrega: con dos sensores juntos. El microswitch del tambor dice que la vuelta se completó. La barrera infrarroja del puerto dice que llegó una unidad y, después, que el usuario la retiró dentro del tiempo de espera de retiro.

Para qué sirve la balanza: una célula de carga pesa el casete entero. Verifica la carga al insertar el casete, confirma que quedó vacío y vigila en reposo: si el peso cambia sin una entrega en curso, alguien abrió el casete o forzó el tambor. No confirma cada unidad: con varias capas de ampollas, parte del peso se apoya en piezas que no se pesan y el salto de una entrega varía mucho (sección 8).

Luces: cada puerto tiene una luz que se enciende en el color de la familia de la droga: fija mientras el tambor despacha, titilando cuando hay una unidad esperando en el puerto. El frente de cada cajón tiene otra luz, oculta, que indica qué cajón abrir.

Regla de frontera: el firmware no conoce drogas, pacientes, usuarios ni permisos. Solo conoce posiciones físicas (cajón, ADU), gramos y tiempos. Toda decisión clínica y de autorización la toma el controlador.

# 3. Hardware a controlar

## 3.1 Por cada ADU

| Elemento | Componente | Interfaz | Notas |
|---|---|---|---|
| Motor del tambor | N20 12 V de 400 rpm (GA12-N20) con sinfín de acero y corona de bronce, módulo 0,5, relación 20:1 | L298N: IN1, IN2 y PWM | A plena tensión da 20 rpm en el tambor. El objetivo es 14 rpm (4,3 s por vuelta), bajando el PWM. IN1 = IN2 frena. / El sinfín es autobloqueante: el tambor no gira a mano. / El prototipo Medi Import usa un N20 de 200 rpm con sinfín impreso: mismo control, otro PWM. |
| Reposo del tambor | Microswitch KW12-3 de rodillo | Entrada digital | Una pulsación por vuelta. Antirrebote. Se vigila también en reposo (7.7). |
| Sensor del puerto | Barrera infrarroja de paso: emisor TSAL4400 (3 mm, 940 nm) y receptor TSSP4038; alternativa TSSP58038, se elige en banco | Portador de 38 kHz hacia el emisor; entrada digital desde el receptor | Sin unidad, el receptor ve el portador (salida baja). Con unidad, el haz se corta (salida alta). Ver 3.5. |
| Luz del puerto | Tira SK6812 RGBW de 6 LED (4 en la ADU chica), bajo el piso translúcido del puerto | Una línea de datos por ADU | Alimentada a 5 V. Puede requerir adaptador de nivel 74AHCT125. / Durante una entrega la maneja el módulo (7.1); fuera de una entrega, el controlador. |
| Balanza | Célula de carga de 5 kg (1 kg en la ADU chica) con HX711 montado en la ADU, junto a la célula | DT por ADU, SCK común | HX711 a 3,3 V. Tope mecánico de sobrecarga a ~120 % de la célula. |
| Traba del casete | Solenoide 24 V, 0,57 A, carrera 6 mm | MOSFET con diodo 1N4007 | Sin corriente = casete trabado. Se energiza solo para liberar. |
| Casete presente | Sensor Hall DRV5032AJ (omnipolar, drenaje abierto, TO-92) e imán de neodimio en la base del casete | Entrada digital con pull-up a 3,3 V | Salida baja = casete presente y asentado. Un casete 3 mm alto, o de otra presentación, no se ve. / El sensor muestrea el campo a 20 Hz: hasta ~75 ms de demora. |

## 3.2 Por cada cajón

| Elemento | Componente | Interfaz | Notas |
|---|---|---|---|
| Cerradura del cajón | Cerradura electrónica 12 V | Relé o MOSFET | Sin corriente = cerrado. Confirmar si abre por pulso o por nivel (punto abierto 2). |
| Cajón cerrado | Microswitch KW12-3 | Entrada digital | Detecta la apertura con o sin orden previa. |
| Tope de apertura parcial | Pestillo a solenoide 12 V (Adafruit 1512), de uso intermitente | MOSFET con diodo | Sin corriente, el pestillo queda afuera y el cajón se frena en la apertura parcial (unos 110 mm). Energizado, el cajón abre del todo. / Comprado; falta montarlo en el carro. Parámetro “presente”. |
| Pasó el tope | Microswitch KW12-3 de rodillo, montado en el cajón; una leva fija al carro lo mantiene apretado desde la apertura parcial hasta el final del recorrido | Entrada digital | Detecta el cajón abierto más allá de la apertura parcial, con o sin orden. / Se cablea por el contacto normalmente cerrado: con el cajón dentro de la apertura parcial el circuito está cerrado; pasado el tope, o con un cable cortado, abierto. / La leva se diseña más adelante: parámetro “presente”. |
| Luz del frente del cajón | Tira SK6812 RGBW oculta, que ilumina el frente del cajón | Una línea de datos por cajón | Indica qué cajón abrir: titila en el color que manda el controlador (7.5). Cantidad de LED por parámetro. |
| Procesador | ESP32 DevKit de 38 pines | — | WiFi y Bluetooth deshabilitados (9.10). |
| Expansores | MCP23017: 2 por cajón, 3 con 6 ADU | I2C | IN1/IN2, compuertas de MOSFET, microswitches y sensores Hall. |
| Drivers de motor | L298N, uno cada dos ADU | — | Un único PWM de motores por cajón: gira un motor por vez. |
| Alimentación | Fuente de 24 V del carro, detrás de la UPS; conversores a 12 V y a 5 V | — | 3,3 V del ESP32 para MCP23017, HX711, sensores Hall y receptores IR. |

## 3.3 Conector de la ADU (Micro-Fit 3.0 de 16 vías)

Orden de vías propuesto.

| Vía | Señal | Vía | Señal |
|---|---|---|---|
| 1 | Motor + | 9 | HX711 SCK |
| 2 | Motor − | 10 | +24 V solenoide del casete |
| 3 | Microswitch del tambor | 11 | Solenoide − (MOSFET) |
| 4 | +5 V LED | 12 | Hall de casete presente (drenaje abierto) |
| 5 | Datos LED | 13 | Receptor IR: salida |
| 6 | GND común | 14 | Emisor IR: ánodo. La resistencia y la modulación van en el módulo; el cátodo va a GND dentro de la ADU. |
| 7 | +3,3 V (HX711, Hall y receptor IR) | 15 | Reserva: +12 V conmutado (sin uso en esta versión) |
| 8 | HX711 DT | 16 | Reserva: retorno conmutado (sin uso en esta versión) |

El emisor y el receptor van en dos torres negras fijas a la caja de la ADU, con un conector propio de cuatro hilos (3,3 V, GND, salida del receptor y ánodo del emisor) que se une al cableado de la ADU.

## 3.4 Mapa de pines

El mapa de pines del ESP32 y de los expansores lo define el programador y forma parte del entregable. Restricciones:

- Directo al ESP32: datos LED (uno por ADU y uno para el frente del cajón), DT de cada HX711 (los GPIO 34 a 39 son solo de entrada), SCK común, PWM único de motores, portador de 38 kHz de los emisores, I2C, interrupción de los MCP23017 y comunicación con el controlador.

- Por MCP23017: IN1/IN2 de cada motor, compuertas de los MOSFET (solenoides, tope, cerradura), microswitches y sensores Hall. Las salidas de los receptores IR pueden ir por expansor, porque son niveles que se leen cada 20 ms, o directas.

- Del contacto del microswitch del tambor al freno del motor no pueden pasar más de 10 ms (unos 0,8° de tambor a 14 rpm). Si el microswitch va por expansor, usar su salida de interrupción.

- No usar los pines de arranque (GPIO 0, 2, 5, 12 y 15) para actuadores.

- Durante el arranque y el reset, todo actuador tiene que quedar inactivo por hardware (resistencias de pull-down donde haga falta). Si el diseño las necesita, indicarlo a Synexia.

- Diseñar el mapa para 6 ADU aunque el prototipo tenga 3.

Con 6 ADU no alcanzan los pines para un portador por cada ADU. Esquema sugerido, a confirmar por el programador: un portador de 38 kHz común con habilitación por ADU desde el expansor (por ejemplo, un buffer 74HC125 cada cuatro emisores). Alcanza con una señal común porque los sensores del puerto se leen de a uno (3.5). El programador propone el circuito y Synexia lo arma.

## 3.5 Sensor del puerto

Dónde está el haz. Cruza la cuna del puerto de adelante hacia atrás, por el centro de la ADU y a 2 mm del fondo de la cuna, así que corta el cuerpo de la ampolla aunque se haya cargado al revés. Emisor y receptor van en torres negras con tubos colimadores: la luz no pasa por el piso translúcido.

### Lectura

- Puerto libre: el receptor recibe el portador y su salida queda baja.

- Puerto ocupado: la ampolla corta el haz y la salida queda alta.

- Si fallan el emisor, el receptor o un cable, la salida queda alta y se lee “ocupado”: el tambor no gira. Es una falla hacia el lado seguro, pero la autoprueba tiene que detectarla para que la ADU no quede colgada esperando un retiro.

- “Ocupado” y “libre” exigen cada uno varias lecturas seguidas coincidentes (5, una cada 20 ms).

### Emisión

- Portador de 38 kHz. Por defecto, continuo: el receptor responde en unos 300 µs. Queda configurable un modo por ráfagas, por si el banco lo pide. Los dos receptores candidatos aceptan portador continuo.

- Potencia ajustable por ADU con el ciclo de trabajo del portador. A potencia plena sobra señal, y la luz que se cuela por una ampolla transparente puede bastar para que el receptor la vea “libre”. Por eso se trabaja con poco margen.

- Con portador común, las ADU se leen de a una, con el emisor de esa ADU solo encendido. Así se evita la diafonía entre puertos vecinos, que van pegados.

### Autocalibración

Con la orden servicio.calibrar_puerto y el puerto vacío, el módulo baja la potencia hasta encontrar el nivel mínimo con el que el receptor todavía ve el portador. Fija el nivel de trabajo en k veces ese mínimo (k inicial: 3), guarda el mínimo y el nivel de trabajo en memoria no volátil, y los informa. Se corre al instalar, después de limpiar las ventanas y cuando lo pide el controlador. El primer mínimo queda guardado como “mínimo de instalación”.

### Autoprueba

Antes de cada giro y, en reposo, cada 60 s si el puerto está libre:

- Emisor apagado: el receptor tiene que callar (salida alta). Si ve portador, hay interferencia o un cortocircuito.

- Nivel de trabajo: con el puerto libre tiene que ver. Si no ve, el puerto se trata como ocupado.

- Mitad del mínimo de calibración: no tiene que ver. Si ve, la luz llega por otro camino (piso, reflejos) y el margen no sirve.

Si falla el paso 1 o el 3, el módulo emite adu.sensor_falla con el paso que falló y la ADU queda fuera de servicio. Si en una recalibración el mínimo subió más que el factor de degradación respecto del de instalación (inicial: 2), emite adu.sensor_degradado: hay que limpiar las ventanas. La lectura cruda queda disponible con servicio.leer_puerto.

# 4. Comunicación con el controlador

Medio físico: USB serie (el puerto del DevKit), 115200 baudios, 8N1. En una etapa posterior se pasa a un bus RS-485 que recorre todos los cajones. La capa de transporte tiene que quedar aislada del resto del código, para que ese cambio no toque la lógica.

Reinicio al abrir el puerto: en el DevKit, las líneas DTR y RTS del conversor USB reinician el ESP32. El controlador las deja inactivas al abrir el puerto. Si igual se produce un reinicio, el módulo arranca como en 7.6 y lo informa. Documentar cómo se comporta el DevKit elegido.

Formato: un mensaje JSON por línea, UTF-8, terminado en salto de línea. Los mensajes de depuración no salen por este puerto.

Direccionamiento: cada módulo tiene un número de cajón configurable. Las ADU se numeran de 1 a 6, de izquierda a derecha mirando el carro de frente. El campo cajon va en todos los mensajes, para que el protocolo sirva sin cambios en RS-485.

Identificador de operación: toda orden lleva un campo op único generado por el controlador. Toda respuesta y todo evento que resulte de esa orden lo repite.

Respuesta en dos tiempos: el módulo contesta de inmediato “aceptada” o “error”. Las órdenes largas (entregar, vaciar, reposo) envían después sus eventos y un resultado final con el mismo op.

Tiempo e identidad: el módulo no tiene reloj de fecha y hora. Cada evento lleva seq (contador que no se repite desde el arranque) y t_ms (milisegundos desde el arranque). modulo.arranque informa además arranque_id, un número que cambia en cada arranque (contador en memoria no volátil). El trío cajón, arranque_id y seq identifica un evento para siempre. La fecha y la hora reales las pone el controlador al recibirlo.

Señal de vida: el controlador envía ping cada 2 s. Si el módulo pasa 6 s sin recibir ninguna orden válida, entra en estado seguro (regla 9.4).

### Eventos con confirmación

- El módulo guarda cada evento en una cola en memoria (mínimo 256) hasta que el controlador lo confirma con eventos.ack, que confirma todo hasta un seq dado.

- El resultado final de una orden larga también lleva seq y entra en la cola. Si el controlador se reinicia en medio de una entrega, lo recupera.

- Por USB, los eventos se envían apenas ocurren. La respuesta a ping incluye cuántos quedan sin confirmar.

- Al reconectarse o después de reiniciarse, el controlador pide eventos.pendientes y recibe todos los no confirmados, en orden y con su seq original. Descarta los repetidos por arranque_id y seq.

- Si la cola se llena, se descarta el más viejo y se emite eventos.perdidos con la cantidad. En servicio no debería pasar nunca.

- En RS-485 el mismo mecanismo funciona por consulta: el módulo solo transmite cuando el controlador le habla.

Ejemplo, entrega de dos unidades con el cajón cerrado al empezar (las respuestas “aceptada” de las órdenes del cajón se omiten):

→ {"op":"a7f3c2","cmd":"adu.entregar","cajon":1,"adu":2,"cantidad":2,

"color":[255,200,0,0]}

← {"op":"a7f3c2","estado":"aceptada"}

← {"evento":"adu.unidad_en_puerto","op":"a7f3c2","cajon":1,"adu":2,"n":1,

"t_vuelta_ms":4310,"pwm":70,"delta_g":30.6,"seq":412,"t_ms":88123}

→ {"op":"a7f3c3","cmd":"cajon.abrir","cajon":1,"modo":"parcial","ttl_s":30}

→ {"op":"a7f3c4","cmd":"cajon.led","cajon":1,"color":[255,200,0,0],

"modo":"parpadeo","periodo_ms":500}

← {"evento":"cajon.abierto","cajon":1,"solicitado":true,"seq":413,"t_ms":90410}

← {"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,"n":1,

"t_retiro_ms":6420,"seq":414,"t_ms":94543}

← {"evento":"adu.unidad_en_puerto","op":"a7f3c2","cajon":1,"adu":2,"n":2,

"t_vuelta_ms":4295,"pwm":70,"delta_g":24.8,"seq":415,"t_ms":100002}

← {"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,"n":2,

"t_retiro_ms":2210,"seq":416,"t_ms":102212}

← {"op":"a7f3c2","estado":"ok","entregadas":2,"en_puerto":0,"vueltas_vacias":0,

"peso_inicial_g":574.3,"peso_final_g":518.9,"seq":417,"t_ms":102215}

→ {"op":"a7f3c5","cmd":"eventos.ack","cajon":1,"hasta_seq":417}

Las dos unidades bajaron 30,6 g y 24,8 g con un peso unitario de 31 g: es lo esperable con la pila en capas. El delta de peso es informativo y el módulo no decide con él (sección 8). El cajón se abre recién cuando la primera unidad ya está en el puerto (7.5).

El formato exacto de cada orden, respuesta y evento lo cierra el programador en el hito 1 (sección 11.1), sobre la base de las tablas de las secciones 5 y 6.

# 5. Órdenes del controlador al módulo

| Orden | Parámetros | Qué hace y qué devuelve |
|---|---|---|
| ping | — | Señal de vida. Devuelve versión y fecha de compilación, tiempo encendido, arranque_id y cantidad de eventos sin confirmar. |
| estado | cajon | Estado completo. Del cajón: cerrado, abierto o pasado el tope; estado del tope; operación en curso. Por ADU: casete presente, último peso estable, puerto (libre, ocupado o en falla), tambor en reposo o no, en servicio o fuera de servicio con el motivo, nivel de trabajo y última autoprueba del sensor, última falla. Habilita la operación tras un arranque (9.8). |
| config.leer config.escribir | parámetros de la sección 10 | Lee o guarda parámetros en memoria no volátil, por cajón o por ADU según el parámetro. La escritura se rechaza durante una operación de movimiento. |
| cajon.abrir | cajon, modo, ttl_s | Modo “parcial”: libera la cerradura y deja puesto el tope. Modo “total”: libera la cerradura y el tope. Vencido ttl_s deja de energizar (7.5). |
| cajon.led | cajon, r, g, b, w, modo, periodo_ms | Luz del frente del cajón. Modos: fijo, parpadeo (con su período) y apagado. |
| adu.entregar | cajon, adu, cantidad, color (opcional) | Entrega n unidades de a una (7.1). Dos eventos por unidad: al llegar al puerto y al ser retirada. Con color, el módulo maneja la luz del puerto durante la entrega. Resultado final: “ok”, “parcial” o “error”, con entregadas, unidades que quedaron en el puerto sin retirar, vueltas vacías, peso inicial y final, y el motivo si no es “ok”. |
| adu.vaciar | cajon, adu, color (opcional) | Entrega todas las unidades que queden, de a una, hasta dar dos vueltas seguidas sin entregar (7.3). Mismo resultado que adu.entregar. |
| adu.reposo | cajon, adu | Si el tambor no está en reposo, completa la vuelta en sentido de entrega hasta el microswitch. Exige el puerto libre. Informa si llegó algo al puerto. Con el tambor ya en reposo no mueve nada. |
| adu.peso | cajon, adu, muestras (opcional) | Peso en gramos, marca de lectura estable y dispersión de las muestras. Por defecto 5 muestras; hasta 50 para calibraciones. |
| adu.tara | cajon, adu | Fija el cero de la balanza con el asiento vacío (sin casete). Lo guarda en memoria no volátil. |
| adu.calibrar | cajon, adu, peso_patron_g | Con un peso conocido apoyado, calcula y guarda el factor de escala. |
| adu.led | cajon, adu, r, g, b, w, modo, periodo_ms | Luz del puerto, fuera de una entrega. Modos: fijo, parpadeo (con su período; por ejemplo 1.000 ms lento y 250 ms rápido) y apagado. |
| adu.liberar_casete | cajon, adu, ttl_s | Energiza el solenoide para que se pueda extraer el casete; lo corta apenas el casete sale o al vencer ttl_s (7.4). Se rechaza si hay una operación en curso en esa ADU. |
| adu.rehabilitar | cajon, adu | Vuelve a poner en servicio una ADU fuera de servicio (atasco, sensor, tambor movido, discrepancia). Si el motivo fue el sensor, exige que la autoprueba pase. No mueve el tambor. |
| modulo.seguro | cajon | Apagado ordenado: pasa a estado seguro (7.6) y rechaza toda orden de movimiento hasta recibir una nueva orden estado. |
| modulo.diagnostico | cajon | Autoprueba sin mover nada: expansores e I2C, cada HX711, cada barrera (los tres pasos de 3.5), lectura de microswitches y sensores Hall. Devuelve el resultado por componente y los contadores por ADU (11.1). |
| eventos.pendientes | cajon | Reenvía todos los eventos no confirmados, en orden y con su seq original. |
| eventos.ack | cajon, hasta_seq | Confirma los eventos hasta ese seq inclusive y los saca de la cola. |
| servicio.probar | cajon, salida o entrada | Modo de servicio: acciona una salida suelta o lee una entrada suelta. Para puesta en marcha y diagnóstico. Respeta los tiempos máximos de la regla 9.12. |
| servicio.calibrar_puerto | cajon, adu | Autocalibración del sensor del puerto (3.5), con el puerto vacío. |
| servicio.leer_puerto | cajon, adu, nivel | Lectura cruda del receptor con el emisor al nivel pedido (0 = apagado). |
| abortar | op | Cancela la operación en curso. El módulo frena el motor e informa en qué punto quedó. |

Motivos de rechazo normalizados (campo motivo): ocupado, casete_ausente, puerto_ocupado, fuera_de_servicio, estado_no_leido, tambor_fuera_de_reposo, sensor_falla, modo_seguro, parametro_invalido, orden_desconocida.

# 6. Eventos del módulo al controlador

Todo cambio físico genera un evento, lo haya pedido el controlador o no. Es la base del registro de auditoría: si alguien abre un cajón, saca un casete o mueve un tambor por fuera del sistema, tiene que quedar constancia. Cuando corresponde, el evento lleva solicitado: verdadero si había una orden vigente que lo explica, falso si no.

| Evento | Cuándo se emite |
|---|---|
| modulo.arranque | Al encender o reiniciar. Incluye versión, causa del reinicio (encendido, watchdog, caída de tensión, reinicio externo) y arranque_id. |
| modulo.seguro | Entró en estado seguro. Motivo: falta de señal de vida u orden modulo.seguro. |
| cajon.abierto cajon.cerrado | Cambió el microswitch del cajón. Con solicitado. |
| cajon.paso_tope | Con el sensor instalado: el cajón pasó la apertura parcial. Con solicitado (orden “total” vigente). |
| cajon.abierto_excedido | El cajón sigue abierto pasado el tiempo configurado. |
| adu.unidad_en_puerto | Una unidad llegó al puerto: vuelta completa y sensor ocupado (7.1). Incluye n, duración de la vuelta, PWM usado y variación de peso (informativa). |
| adu.unidad_entregada | El usuario retiró esa unidad dentro del tiempo de espera de retiro. Es la confirmación de la entrega (regla 9.2). Incluye n y el tiempo entre la llegada y el retiro. |
| adu.retiro_tardio | Se retiró una unidad que había quedado en el puerto al vencer la espera de retiro. Incluye el op de esa orden y cuánto tardó. |
| adu.vuelta_vacia | El tambor dio una vuelta y no llegó nada al puerto. |
| adu.puerto_ocupado adu.puerto_libre | Cambió el sensor del puerto fuera de una entrega, sin una unidad esperada: va con solicitado falso. Los cambios que corresponden a una entrega salen como adu.unidad_en_puerto, adu.unidad_entregada o adu.retiro_tardio. |
| adu.discrepancia | Microswitch y sensor no coinciden (7.1). Incluye el tipo y lo medido. La ADU queda fuera de servicio. |
| adu.atasco | El tambor no arrancó o no volvió al reposo en el tiempo máximo. Incluye el tipo. |
| adu.fuera_de_servicio | La ADU quedó deshabilitada. Motivo: atasco, sensor, tambor movido o discrepancia. |
| adu.tambor_movido | El microswitch del tambor cambió con la ADU en reposo. La ADU queda fuera de servicio. |
| adu.casete_presente adu.casete_ausente | Cambió el sensor Hall. Con solicitado (liberación vigente). |
| adu.casete_asentado | Tras insertar un casete, la balanza logró una lectura estable. Incluye el peso. |
| adu.liberacion_vencida | Venció ttl_s del solenoide sin que se sacara el casete. La traba volvió a cerrar y el casete sigue presente. |
| adu.peso_cambio | En reposo, una lectura estable difiere de la anterior lectura estable en más que el umbral de esa ADU. Incluye peso anterior y actual, y el tiempo desde el último movimiento del cajón. |
| adu.peso_inestable | En reposo, no se logra una lectura estable durante más del tiempo configurado: alguien está manipulando el casete. Se emite una vez, hasta volver a estable. |
| adu.sensor_falla | Falló la autoprueba del sensor del puerto. Incluye el paso. La ADU queda fuera de servicio. |
| adu.sensor_degradado | El mínimo de calibración subió más que el factor configurado: limpiar las ventanas. |
| eventos.perdidos | Se llenó la cola y se descartaron eventos sin confirmar. Incluye la cantidad. |
| error | Falla de un componente: HX711 sin respuesta, balanza saturada, bus I2C, expansor, sensor de “pasó el tope” incoherente con el de cajón cerrado. Incluye posición y código. |

# 7. Secuencias

## 7.1 Entrega de una unidad

- Condiciones previas: casete presente, ADU en servicio, tambor en reposo, puerto libre y ninguna operación de movimiento en el cajón. Si algo falla, rechazar con el motivo.

- Autoprueba del sensor (3.5). Si falla: adu.sensor_falla, ADU fuera de servicio, resultado “error”.

- Pesada inicial P0, con todo quieto (sección 8). Es informativa.

- Luz del puerto: si la orden trae color, fija en ese color mientras el tambor despacha.

- Giro: encender el motor en sentido de entrega con el PWM configurado. El microswitch tiene que liberarse dentro del tiempo máximo de arranque y después volver a pulsarse: eso es una vuelta. Frenar y registrar la duración.

- Vigilancia del puerto: desde que arranca el motor hasta el tiempo de asentamiento posterior al frenado, registrar las transiciones del sensor.

- Pesada final P1, después del tiempo de reposo. Se informa P0 − P1.

- Evaluación, según la tabla siguiente.

- Espera de retiro: con la unidad en el puerto, la luz del puerto titila. El módulo espera que el sensor pase a libre dentro del tiempo de espera de retiro (valor inicial: 60 s; con la primera unidad incluye el tiempo que el usuario tarda en abrir el cajón). Cuando pasa, emite adu.unidad_entregada. Si quedan unidades, espera 1 s, confirma de nuevo puerto libre y vuelve a girar.

- Si vence la espera con la unidad en el puerto: terminar con resultado “parcial” y motivo retiro_pendiente. Esa unidad no cuenta como entregada: se informa como “en el puerto, sin retirar”, la luz sigue titilando y, si después se retira, sale adu.retiro_tardio.

- Al terminar la orden con el puerto libre, la luz del puerto se apaga (si la manejaba el módulo).

| Microswitch | Puerto durante el giro y el asentamiento | Resultado |
|---|---|---|
| Vuelta completa | Pasó a ocupado una vez (si el usuario la retira enseguida, se informan la llegada y el retiro) | Unidad en el puerto: adu.unidad_en_puerto y espera de retiro. |
| Vuelta completa | Siguió libre | Vuelta vacía. Reintentar (ver abajo). Si se agotan las vueltas sin entrega, terminar con motivo sin_entrega. |
| Vuelta completa | Pasó a ocupado más de una vez (ocupado, libre, ocupado) | Discrepancia: posible entrega doble o una mano en el puerto. Detener, emitir el evento, ADU fuera de servicio, resultado “parcial”. |
| Todavía en reposo (antes de liberarse) | Pasó a ocupado | Discrepancia: entró al puerto algo que no vino del tambor. Igual que la anterior. |
| No arrancó o no volvió al reposo a tiempo | Cualquiera | Atasco (7.2). |

El peso no decide. El módulo informa P0, P1 y su diferencia en cada entrega, pero no declara discrepancias por peso. Qué hacer con esos datos lo decide el controlador.

### Vuelta vacía

Una vuelta vacía con unidades en el casete significa que la pila quedó quieta y no llegó al tambor. Después de cada vuelta vacía, el módulo espera el tiempo de reposo, toma de nuevo P0 y vuelve a girar, hasta entregar o hasta agotar las vueltas sin entrega configuradas.

- El módulo no sabe si el casete está vacío o trabado: en los dos casos termina con sin_entrega e informa el peso final. El controlador, que conoce el peso del casete vacío, distingue un caso del otro.

- Entre la vuelta vacía y el reintento, el código deja un punto de extensión (“acción entre reintentos”), vacío en esta versión. Es donde se sumaría un vibrador si hiciera falta, sin tocar la política de reintentos ni la de atasco.

Ante una discrepancia el módulo no intenta corregir: informa lo medido y se detiene.

El tambor nunca gira con el puerto ocupado ni con el sensor en falla (regla 9.9).

## 7.2 Atasco

- Hay dos formas: el microswitch no se libera dentro del tiempo máximo de arranque (el tambor no arrancó) o no vuelve a pulsarse dentro del tiempo máximo de vuelta (no volvió al reposo). Frenar y emitir adu.atasco con el tipo.

- Girar en sentido contrario durante el tiempo de reversa configurado y frenar.

- Reintentar el giro de entrega una vez.

- Si vuelve a fallar: ADU fuera de servicio, evento adu.fuera_de_servicio y resultado “parcial”. No se vuelve a mover hasta recibir adu.rehabilitar.

- Si el tambor quedó fuera de reposo, adu.rehabilitar no lo mueve: el controlador manda después adu.reposo.

La reversa es configurable (se puede deshabilitar) porque todavía hay que validarla con el mecanismo real. El L298N no mide corriente: el atasco se detecta por tiempo (punto abierto 8).

## 7.3 Vaciado previo al retiro del casete

Un casete solo se extrae vacío. Cuando el controlador necesita retirar uno con unidades adentro, envía adu.vaciar. El módulo repite la secuencia 7.1, esperando el retiro de cada unidad del puerto, hasta dar dos vueltas seguidas sin entregar. Devuelve cuántas salieron y el peso final.

El controlador compara ese peso con el del casete vacío y recién entonces envía adu.liberar_casete. Si queda un peso de más, menor que una unidad, lo trata como posible ampolla rota (especificación funcional, 11.4). El módulo no hace nada más: lo resuelve el controlador con el usuario.

## 7.4 Inserción y retiro del casete

- Inserción: cuando el sensor Hall detecta el imán, emitir adu.casete_presente. Con el Hall, “presente” ya implica asentado. Cuando la balanza logra una lectura estable, emitir adu.casete_asentado con el peso. El controlador usa ese peso para verificar la carga declarada y maneja la luz del puerto con adu.led.

- Tapa de traslado: el casete llega con una tapa frontal que el usuario retira después de la pesada. Esa baja de peso sale como adu.peso_cambio; el controlador la compara con el peso de la tapa.

- Retiro: con adu.liberar_casete se energiza el solenoide durante ttl_s. Al detectar adu.casete_ausente, cortar el solenoide en el momento. Si vence el tiempo sin retiro, cortar el solenoide y emitir adu.liberacion_vencida.

- Retiro no autorizado: un casete que desaparece sin liberación vigente genera igual adu.casete_ausente, con solicitado falso. Así se detecta también una traba rota, la primera vez que alguien levanta el casete sin permiso.

- Mientras el solenoide de una ADU está energizado, no se pesa en esa ADU.

## 7.5 Cajón

- Modo parcial: energizar la cerradura (por pulso o por nivel, según el parámetro) hasta que el microswitch indique cajón abierto o venza ttl_s, lo que ocurra primero. El tope no se energiza: el cajón se frena en la apertura parcial. Si el usuario no abre dentro de ttl_s, la cerradura vuelve a trabar; el controlador puede repetir la orden mientras dure la espera de retiro.

- Modo total: cerradura y tope. El tope se energiza hasta que el sensor indique “pasó el tope”, si está instalado, o hasta su tiempo máximo (es de uso intermitente), lo que ocurra primero. Apenas pasa, el módulo corta el pestillo.

- Con el tope en “no presente”, los dos modos liberan solo la cerradura.

- Sensor de “pasó el tope”: con el cajón más allá de la apertura parcial y sin una orden “total” vigente, emitir cajon.paso_tope con solicitado falso. Si el sensor indica “pasó el tope” con el microswitch de cajón cerrado apretado, es un cable cortado o un sensor fallado: emitir error.

- La apertura, el cierre y el paso del tope se informan siempre, con o sin orden previa.

- La luz del frente la maneja el controlador con cajon.led.

- El firmware no condiciona la entrega al estado del cajón: el tambor gira con el cajón abierto o cerrado.

- Sin energía, la cerradura queda trabada y el tope puesto. Es una decisión de producto: el equipo sin energía no se abre por ningún medio.

### Cómo se combina con la entrega

La secuencia la orquesta el controlador. Se describe acá porque define qué tiene que poder hacer el módulo:

- El controlador pide adu.entregar con el cajón todavía cerrado.

- Con adu.unidad_en_puerto de la primera unidad, abre el cajón en modo parcial y hace titilar la luz del frente en el color de ese cajón. La luz del puerto ya está titilando.

- El usuario abre y retira. Si quedan unidades de esa ADU, el tambor sigue entregando con el cajón abierto, de a una, cada vez que se retira la anterior: no hay que cerrar y volver a abrir.

- Si el pedido incluye otra ADU del mismo cajón, se sigue con el cajón abierto. Las ADU de un mismo cajón se despachan siempre de izquierda a derecha, mirando el carro de frente.

- Si el usuario cierra el cajón con unidades pendientes, la siguiente queda en el puerto y el controlador vuelve al paso 2.

Cada cajón tiene su propio módulo. Mientras el usuario retira de un cajón, el controlador puede pedir la primera unidad del cajón siguiente, que queda esperando en su puerto con ese cajón cerrado.

## 7.6 Arranque, estado seguro y apagado

- Arranque: todos los actuadores apagados. Ningún motor se mueve por iniciativa propia. Si un tambor no está en reposo, se informa en el estado y las entregas en esa ADU se rechazan con tambor_fuera_de_reposo hasta un adu.reposo exitoso. Emitir modulo.arranque y rechazar toda orden de actuación con estado_no_leido hasta recibir una orden estado.

- Estado seguro, por falta de señal de vida o por la orden modulo.seguro: frenar los motores, cortar solenoides, tope y cerradura, abortar la operación en curso (su resultado queda en la cola) y emitir modulo.seguro. Sale del estado seguro al recibir de nuevo órdenes válidas, y exige una orden estado antes de actuar.

- Apagado ordenado por la UPS: cuando quedan unos 5 minutos de batería, el controlador cierra las operaciones en curso y envía modulo.seguro. Después se corta la energía y todo queda trabado (9.3).

- Al volver la energía: el controlador compara el peso de cada ADU con el último que registró antes del apagado, en gramos y no en unidades. El módulo no guarda inventario: entrega el peso cuando se lo piden.

## 7.7 Vigilancia en reposo

Con la ADU sin una operación en curso, el módulo vigila de forma continua:

- Tambor: si el microswitch cambia de estado, emitir adu.tambor_movido y dejar la ADU fuera de servicio.

- Peso: cuando una lectura estable difiere de la última lectura estable en más que el umbral de esa ADU, emitir adu.peso_cambio. Si no se logra una lectura estable durante más del tiempo configurado, emitir adu.peso_inestable.

- Puerto: todo cambio del sensor sale como evento, con solicitado falso si no responde a una entrega.

- Casete: cambios del sensor Hall.

- Sensor del puerto: autoprueba cada 60 s con el puerto libre.

- Cajón: microswitches de cierre y de tope.

La vigilancia del peso de una ADU se suspende mientras esa ADU gira o tiene el solenoide energizado. Se retoma con la primera lectura estable posterior, que pasa a ser la nueva referencia.

Abrir y cerrar el cajón mueve la lectura algunos gramos sin que salga nada. Por eso cada adu.peso_cambio informa también el tiempo desde el último movimiento del cajón: con ese dato el controlador evita falsas alarmas.

# 8. Balanza

- Pesar siempre con el motor y el solenoide de esa ADU apagados, y después del tiempo de reposo.

- Una lectura es la mediana de n muestras: 5 por defecto, hasta 50 a pedido. Antes se descartan las muestras que se apartan de la mediana más que el límite configurado. La lectura es “estable” si las restantes caben en la ventana configurada. Se informa también la dispersión.

- Tara y factor de escala por ADU, guardados en memoria no volátil.

- Informar en gramos con un decimal.

- El firmware no conoce el peso de ninguna presentación y no lo recibe. El umbral de vigilancia de cada ADU lo fija el controlador con config.escribir (por ejemplo, la mitad de una unidad de la presentación asignada); el firmware solo ve un número en gramos.

- Si la lectura llega al tope del conversor o del tope mecánico de sobrecarga, emitir error con el código de balanza saturada.

- SCK es común a todos los HX711 del cajón: las lecturas son simultáneas. Tenerlo en cuenta en el diseño del muestreo.

Por qué la balanza no confirma cada entrega: con la pila de ampollas en dos capas, parte del peso de las de adelante se apoya en piezas que no se pesan (la garganta, el tambor, el peine), y ese reparto cambia de una entrega a otra. En simulación, alrededor de una de cada siete entregas da un salto fuera de ±½ unidad. La balanza sí es exacta con la pila quieta y para totales: la carga declarada (con la tapa frontal puesta, cuando toda la pila apoya en el casete) y el casete vacío.

# 9. Reglas de seguridad

Estas reglas no se negocian. Ante un conflicto con cualquier otra parte del documento, mandan ellas.

### 9.1 Nada se entrega dos veces

Si llega una orden con un op ya ejecutado, el módulo devuelve el resultado original y no mueve nada. Conservar al menos las últimas 16 operaciones. Después de un reinicio esa memoria se pierde: el controlador lo sabe por el arranque_id.

### 9.2 Lo entregado lo confirman los sensores, no el motor ni la orden

Una unidad cuenta como entregada cuando el microswitch del tambor marca la vuelta completa y el sensor del puerto marca la llegada y, después, el retiro dentro del tiempo de espera de retiro (7.1). Una unidad que llegó y no se retiró a tiempo se informa aparte. La balanza informa, no confirma. El módulo informa lo que midió, nunca lo que se le ordenó.

### 9.3 Sin energía, todo queda cerrado

Cerradura, tope y solenoides traban sin corriente. Ninguna salida de actuador puede quedar activa durante el arranque, un reset o un cuelgue. Usar el watchdog de hardware y la detección de caída de tensión.

### 9.4 Si el controlador desaparece, el módulo se cierra solo

Sin señal de vida durante el tiempo configurado, estado seguro (7.6).

### 9.5 Toda apertura tiene vencimiento

Ninguna cerradura, tope ni solenoide queda energizado sin un tiempo máximo. Si ttl_s supera el máximo configurado, la orden se rechaza.

### 9.6 Una operación de movimiento por vez

Un cajón ejecuta una sola operación de movimiento a la vez. Una segunda orden se rechaza con “ocupado”; no se encola. Las órdenes de lectura (ping, estado, adu.peso, eventos.pendientes) se atienden siempre.

### 9.7 El firmware no decide nada clínico

Si la orden es válida y las condiciones físicas se cumplen, se ejecuta. No hay nombres de drogas, pesos de presentaciones ni permisos dentro del firmware.

### 9.8 Después de un reinicio, el estado es desconocido

El módulo no recuerda operaciones a medio hacer ni las retoma. Informa el arranque y espera la orden estado.

### 9.9 El tambor no gira con el puerto ocupado

Tampoco con el sensor en falla o con la autoprueba sin pasar. Protege al usuario y evita que se acumulen unidades en el puerto.

### 9.10 Sin radio

WiFi y Bluetooth deshabilitados en el firmware. La única vía de comunicación es el cable al controlador.

### 9.11 Todo movimiento sin orden se informa

Tambor, cajón, tope, casete, puerto y peso: cualquier cambio que no responde a una orden genera un evento con solicitado falso. El firmware no lo interpreta; el controlador decide si es una alarma.

### 9.12 Todo actuador tiene un tiempo máximo

Motor (arranque y vuelta), solenoide, cerradura y tope. Un actuador que supera su tiempo máximo se apaga aunque la orden siga vigente, también en modo de servicio.

# 10. Parámetros configurables

Valores iniciales para el banco. Se ajustan con el equipo real, por eso ninguno puede quedar fijo en el código.

| Parámetro | Valor inicial | Comentario |
|---|---|---|
| Número de cajón | 1 |  |
| Cantidad de ADU | 3 | Hasta 6. |
| Tipo de ADU (por ADU) | entrega | Entrega o devolución (anexo A). En esta versión, siempre entrega. |
| LED del puerto (por ADU) | 6 | 4 en la ADU chica. |
| LED del frente del cajón | 10 | A ajustar según el frente. |
| Período de parpadeo de la luz del puerto | 500 ms | Con una unidad esperando en el puerto. |
| Potencia del motor (PWM, por ADU) | 70 % | Ajustar en banco hasta 4,3 s por vuelta con el casete lleno. |
| Regulación de velocidad por vuelta | no | En “sí”, después de cada vuelta corrige el PWM un paso hacia la duración objetivo, entre el mínimo y el máximo. |
| Duración objetivo de la vuelta | 4,3 s |  |
| PWM mínimo y máximo de la regulación | 50 % / 100 % |  |
| Tiempo máximo de arranque | 1,5 s | Hasta que se libera el microswitch. |
| Tiempo máximo de vuelta | 7 s | La vuelta normal dura unos 4,3 s. |
| Asentamiento en el puerto | 0,8 s | Tiempo que se sigue mirando el puerto después del frenado. |
| Espera de retiro del puerto | 60 s | Tiempo para retirar cada unidad. Con la primera incluye abrir el cajón. |
| Espera después de puerto libre | 1 s | Antes del giro siguiente. |
| Reposo antes de pesar | 1 s |  |
| Muestras por lectura | 5 | Hasta 50 a pedido. |
| Ventana de lectura estable | 0,5 g | A ajustar según la célula. |
| Límite de muestras anómalas | 5 g | Desvío respecto de la mediana para descartar una muestra. |
| Vueltas sin entrega antes de terminar | 3 | En adu.vaciar: 2 seguidas. |
| Reversa habilitada | sí | A validar en banco. |
| Tiempo de reversa | 1 s | Cerca de un cuarto de vuelta. |
| Reintentos tras atasco | 1 |  |
| Señal de vida: límite | 6 s | El controlador envía ping cada 2 s. |
| Cerradura: modo | nivel | Pulso o nivel. En pulso, 500 ms. |
| Máximo de ttl_s de la cerradura | 30 s |  |
| Máximo de ttl_s del solenoide del casete | 30 s | Limita el calentamiento. |
| Tope de apertura parcial presente | no | Pasa a “sí” cuando se monte el pestillo en el carro. |
| Sensor “pasó el tope” presente | no | Pasa a “sí” cuando se monte la leva. |
| Tiempo máximo del tope energizado | 10 s | Pestillo de uso intermitente. |
| Cajón abierto excedido | 120 s |  |
| Umbral de adu.peso_cambio (por ADU) | 3 g | Lo ajusta el controlador según la presentación asignada. |
| Tiempo para adu.peso_inestable | 10 s |  |
| Antirrebote de microswitches | 30 ms |  |
| Sensor Hall: polaridad y antirrebote | baja = presente; 100 ms | El DRV5032AJ muestrea a 20 Hz. |
| Emisor IR: modo | continuo | Continuo o por ráfagas. |
| Emisor IR: ráfaga | 20 ciclos encendido, 20 apagado | Solo en modo por ráfagas. |
| Emisor IR: nivel de trabajo (por ADU) | por calibración | Lo fija servicio.calibrar_puerto. |
| Factor de trabajo k | 3 | Nivel de trabajo = k × mínimo. |
| Lecturas coincidentes del sensor del puerto | 5 | Una cada 20 ms, para ocupado y para libre. |
| Autoprueba periódica del sensor | 60 s | En reposo, con el puerto libre. |
| Factor de degradación del sensor | 2 | Mínimo actual sobre mínimo de instalación. |
| Tamaño de la cola de eventos | 256 como mínimo | Fijo en compilación; se informa en ping. |

# 11. Entregables y pruebas de aceptación

## 11.1 Entregables

### Hito 1: sin hardware

- Protocolo cerrado: este documento más un anexo del programador con el formato JSON exacto de cada orden, respuesta y evento.

- Simulador del módulo para la PC: implementa el mismo protocolo sobre un puerto serie virtual o TCP, con ADU virtuales configurables y fallas que se puedan provocar: vuelta vacía, atasco, unidad no retirada, sensor del puerto en falla, cajón abierto sin orden, casete retirado sin orden, peso cambiado en reposo, tambor movido, reinicio del módulo. La aplicación se construye contra este simulador.

- Programa de consola para la PC que envíe órdenes y muestre respuestas y eventos. Sirve con el simulador y con el módulo real.

### Hito 2: una ADU en banco

- Firmware funcionando sobre el kit de banco.

- Tabla de pines del ESP32 y de los expansores, y los circuitos de interfaz propuestos (portador IR con habilitación por ADU).

- Instrucciones para compilar, grabar y calibrar las balanzas y el sensor del puerto.

### Hito 3: cajón con tres ADU en el carro

- Pruebas de aceptación de la sección 11.3, aprobadas.

### En todos los hitos

- Código fuente completo en el repositorio que indique Synexia. El entorno (ESP-IDF, Arduino o PlatformIO) lo elige el programador y lo deja documentado.

- Actualización del firmware desde el controlador, sin abrir el cajón: procedimiento documentado y probado. Por USB alcanza con la herramienta de grabación de Espressif desde la Raspberry Pi. Los parámetros, la tara y las calibraciones tienen que sobrevivir a una actualización.

- Contadores por ADU en memoria no volátil: vueltas, vueltas vacías, atascos y liberaciones del casete. Se escriben con poca frecuencia, para no gastar la memoria (por ejemplo, cada 50 vueltas y al entrar en estado seguro). Salen en modulo.diagnostico.

## 11.2 Qué aporta Synexia

- Un kit de banco con los componentes de un cajón: ESP32, MCP23017, L298N, módulos MOSFET, fuente de 24 V y conversores, N20 de 400 rpm con sinfín y corona, microswitches KW12, célula de 5 kg con HX711, tira SK6812, solenoide de 24 V, sensor Hall DRV5032 con imán, emisores TSAL4400, receptores TSSP4038 y TSSP58038, una segunda tira SK6812 para el frente del cajón, cerradura de 12 V y pestillo de 12 V del tope.

- Una ADU-L completa con casete y unidades de prueba: ampollas de propofol de 20 mL y de etomidato, que es transparente.

- Un cupón del piso del puerto con las torres del sensor, para calibrar y probar la barrera.

## 11.3 Pruebas de aceptación

| # | Prueba | Resultado esperado |
|---|---|---|
| 1 | 100 entregas consecutivas (5 cargas de 20 unidades), de a una y de a varias | El conteo de entregadas coincide con el real en todas. Cada unidad trae su llegada, con la duración de la vuelta, y su retiro. |
| 2 | Reenviar una orden de entrega con el mismo op | Devuelve el resultado original; no entrega. |
| 3 | Desconectar el controlador durante una entrega | A los 6 s, motor frenado y todo cerrado. Al reconectar, eventos.pendientes devuelve los eventos y el resultado de esa orden. |
| 4 | Reiniciar el módulo en mitad de un giro | Arranca sin mover nada y rechaza con estado_no_leido. Tras estado, informa el tambor fuera de reposo y rechaza entregas con tambor_fuera_de_reposo. adu.reposo lo lleva al reposo e informa si llegó algo al puerto. |
| 5 | Frenar el tambor a mano durante el giro | Atasco, reversa, un reintento y luego fuera de servicio. |
| 6 | Desenchufar el motor y ordenar una entrega | Atasco del tipo “no arrancó”. |
| 7 | Ordenar una entrega con el puerto ocupado | Rechazo con puerto_ocupado; el tambor no se mueve. |
| 8 | Entrega de 2 sin retirar la primera unidad | Al vencer la espera: resultado “parcial”, 0 entregadas, 1 en el puerto sin retirar, motivo retiro_pendiente; la luz sigue titilando. Al retirarla después: adu.retiro_tardio con el op de esa orden. |
| 9 | Entrega de 3 con el cajón cerrado; abrir el cajón recién con la primera unidad en el puerto | adu.unidad_en_puerto con el cajón cerrado. Las tres salen con el cajón abierto, cada una después del retiro de la anterior y 1 s de espera. Tres adu.unidad_entregada. |
| 10 | Entrega de 2 con color | La luz del puerto queda fija mientras gira el tambor, titila con la unidad en el puerto y se apaga al terminar. |
| 11 | cajon.led en parpadeo y después apagado | Titila en el color y el período pedidos; se apaga. |
| 12 | Tapar el haz, destaparlo y volver a taparlo durante un mismo giro | Discrepancia, ADU fuera de servicio, resultado “parcial”. |
| 13 | Casete vacío: ordenar una entrega | Tres vueltas vacías y resultado sin_entrega con el peso final. |
| 14 | Con unidades en el casete, frenar la pila a mano para forzar una vuelta vacía | adu.vuelta_vacia, reintento y entrega. |
| 15 | Sacar una unidad del casete con la llave, con la ADU en reposo | adu.peso_cambio con el peso anterior, el actual y el tiempo desde el último movimiento del cajón. |
| 16 | Manipular el casete sin parar durante 15 s | adu.peso_inestable, una sola vez. |
| 17 | Accionar a mano el microswitch del tambor con la ADU en reposo | adu.tambor_movido; ADU fuera de servicio. |
| 18 | Abrir el cajón sin orden previa | cajon.abierto con solicitado falso. |
| 19 | cajon.abrir parcial y total, con el tope instalado | En parcial el cajón se frena en el tope; en total pasa y, con el sensor, se emite cajon.paso_tope. El tope nunca queda energizado más que su máximo. |
| 20 | Con el cajón cerrado, desconectar el sensor de “pasó el tope” | error por sensor incoherente; no se informa una apertura. |
| 21 | Con orden “parcial”, forzar el cajón más allá del tope (o tirar de más sin pestillo, con el sensor montado) | cajon.paso_tope con solicitado falso. |
| 22 | adu.vaciar con 5 unidades | 5 entregadas, dos vueltas vacías seguidas, peso final igual al del casete vacío. |
| 23 | Insertar un casete cargado; repetir con una calza de 3 mm bajo el casete | Con el casete bien puesto: adu.casete_presente y adu.casete_asentado con el peso correcto. Con la calza: no se informa presente. |
| 24 | adu.liberar_casete sin sacar el casete | Corte al vencer ttl_s, adu.liberacion_vencida, el casete sigue presente. |
| 25 | Levantar el casete con la traba puesta y sin orden | adu.casete_ausente con solicitado falso. |
| 26 | Pesar 20 veces un mismo patrón | Dispersión dentro de la ventana de lectura estable. |
| 27 | Dos órdenes de movimiento simultáneas a ADU distintas | La segunda se rechaza con “ocupado”. |
| 28 | Cortar la alimentación con la cerradura energizada | Todo queda trabado; al volver, arranque limpio con la causa del reinicio. |
| 29 | Barrera: propofol y etomidato en la cuna, en las dos orientaciones y corridos ±2 mm, 50 veces cada caso | “Ocupado” en todos, sin titileo. |
| 30 | Barrera con luz fuerte (lámpara de quirófano o LED de 1.000 lm o más a 30 cm) y con las luces del puerto y del frente encendidas en blanco | Ningún cambio de estado falso en 10 minutos. |
| 31 | Desconectar el emisor; desconectar el receptor; poner a masa la salida del receptor | En cada caso falla la autoprueba, adu.sensor_falla, ADU fuera de servicio, el tambor no gira. |
| 32 | Dos ADU pegadas con sus barreras funcionando | Sin diafonía: tapar una no cambia la otra. |
| 33 | servicio.calibrar_puerto cinco veces seguidas | Mínimos dentro de ±20 %; el nivel de trabajo queda guardado y se usa. |
| 34 | Abrir y cerrar el cajón 20 veces sin que el controlador lea el puerto; después pedir eventos.pendientes | Llegan los 40 eventos, en orden y con su seq; eventos.ack los saca de la cola. |
| 35 | modulo.seguro por orden | Todo cerrado; las órdenes de movimiento se rechazan con modo_seguro hasta una nueva orden estado. |
| 36 | 50 vueltas con el casete lleno | Duración informada dentro de 4,3 ± 0,4 s con el PWM fijado. Con la regulación en “sí”, se mantiene al bajar la alimentación del motor de 12 a 11 V. |
| 37 | Actualizar el firmware desde la Raspberry Pi con el cajón cerrado | La versión nueva aparece en ping; parámetros, tara y calibraciones se conservan. |

# 12. Puntos abiertos

Ninguno impide empezar. Se cierran durante el trabajo.

| # | Punto | Quién |
|---|---|---|
| 1 | Receptor del puerto: TSSP4038 o TSSP58038, y modo continuo o por ráfagas. Se decide con el cupón. La prueba crítica es que el etomidato transparente corte el haz. | Synexia + programador |
| 2 | Cerradura del cajón: confirmar que traba sin corriente y si abre por pulso o por nivel. Con una cerradura de nivel, definir cuánto puede quedar energizada mientras se espera que el usuario abra. | Synexia |
| 3 | Tope de apertura parcial: va con el pestillo de 12 V y el sensor KW12 de “pasó el tope”. Falta el montaje en el carro, el diseño de la leva (posiblemente después del prototipo) y la prueba de resistencia al golpe. | Synexia |
| 4 | Luz del frente del cajón: ubicación de la tira y cantidad de LED. | Synexia |
| 5 | Circuito del portador IR con habilitación por ADU, para 6 ADU (3.4). | Programador propone, Synexia arma |
| 6 | Módulos MOSFET comprados: confirmar que conmutan con 3,3 V. | Programador |
| 7 | Tiras LED: confirmar si responden bien a datos de 3,3 V o necesitan el adaptador de nivel. | Programador |
| 8 | Reversa ante atasco: validar con el mecanismo real. | Synexia + programador |
| 9 | Medición de la corriente del motor (las placas L298N traen pines de sensado). Detectaría un atasco antes que el tiempo y permitiría limitar la fuerza del tambor en el puerto (objetivo: menos de 15 N en la periferia). Opcional. | Synexia + programador |
| 10 | Resolución de la célula de 1 kg con unidades livianas (fentanilo, unos 5 g): define el umbral de vigilancia en la ADU chica. | Programador |
| 11 | Velocidad del tambor: los 14 rpm salieron de simulación. Confirmar en banco la duración de vuelta que mejor entrega con el casete lleno; por eso es un parámetro. | Synexia |
| 12 | Paso a RS-485 para varios cajones: fuera de esta etapa. El protocolo ya lo contempla (sección 4). | Synexia |
| 13 | Para producción, fuera de esta etapa: autenticación de las órdenes con una clave por carro (queda reservado el campo mac), arranque seguro y cifrado de la memoria del ESP32, y evaluar un microcontrolador sin radio. | Synexia |
| 14 | Hardware de devolución (anexo A): decisión de producto abierta. | Synexia |

# Anexo A. ADU de devolución (prevista, no es parte de este encargo)

Hoy la devolución es un flujo de software (especificación funcional, 8.2). Synexia evalúa una ADU de devolución con el mismo hardware que una ADU de entrega: el usuario pone la ampolla directamente en el alvéolo del tambor, la barrera verifica que nada asome por encima del tambor y el tambor gira al revés para dejarla en el casete. En simulación funciona con un alvéolo a la medida de las ampollas chicas y medianas; el frasco de 50 mL queda afuera. Una cámara, manejada por el controlador, fotografía cada ampolla.

Para no tener que rehacer el firmware, dejar previsto:

- El parámetro “tipo de ADU” por posición (entrega o devolución).

- En una ADU de devolución, “una vuelta” es en sentido inverso, y la barrera significa “algo asoma”: con el haz cortado, el tambor no gira.

- Una orden futura adu.recibir: esperar que el usuario ponga la unidad, verificar la barrera, dar una vuelta inversa e informar el peso. Mismos tiempos máximos y mismas reglas que la entrega.

- En esa ADU el casete se llena en una sola fila desde el fondo. El controlador corta por cuenta antes de llegar al máximo (la simulación dio entre 20 y 26 depósitos).

Cómo se confirma que la ampolla entró (peso del casete, cámara) se define con el diseño. No se programa en esta etapa.

# Anexo B. Correspondencia con la especificación funcional v2.1

Para el programador del firmware y para el de la aplicación: qué pide la especificación funcional y con qué lo cubre el módulo.

| Qué pide la especificación funcional | v2.1 | Cómo lo cubre el firmware |
|---|---|---|
| Entrega de a una; la siguiente sale cuando se retira la anterior | 3.2, 8.1 | adu.entregar con cantidad; espera de puerto libre más 1 s; regla 9.9 |
| Cada entrega la confirman el microswitch y el sensor del puerto (llegada y retiro) | 3.4 | 7.1 y regla 9.2; adu.unidad_en_puerto y adu.unidad_entregada |
| “Acomodando…”: vuelta vacía, hasta 3 reintentos | 8.1 | adu.vuelta_vacia y reintento |
| Sin entrega tras los reintentos: casete vacío o trabado | 8.1 | Resultado sin_entrega con peso final; el controlador compara con el casete vacío |
| Atasco: ADU fuera de servicio | 8.1, 17.4 | adu.atasco, adu.fuera_de_servicio |
| La ampolla no se retira en 60 s | 8.1 | Resultado “parcial”, retiro_pendiente; retiro posterior en adu.retiro_tardio |
| Indicar qué cajón abrir | — | cajon.led (luz del frente del cajón) |
| Discrepancia entre sensores | 8.1, 17.2 | adu.discrepancia (7.1) |
| Apertura parcial para dispensar, total para reponer | 3.2, 11.2 | cajon.abrir parcial o total |
| LED del color de la familia; verde con parpadeo lento o fijo | 3.2, 11.2 | color en adu.entregar (luz automática durante la entrega) y adu.led con modo y período |
| Presencia del casete y carga declarada | 11.2 | adu.casete_presente, adu.casete_asentado con el peso |
| Tapa frontal retirada | 11.2 | adu.peso_cambio: baja igual al peso de la tapa |
| El casete solo se suelta vacío | 11.3 | adu.vaciar y después adu.liberar_casete; lo decide el controlador |
| Vaciado: dos vueltas seguidas sin entrega | 11.3 | adu.vaciar |
| Ampolla rota: peso de más después del vaciado | 11.4 | Peso final en el resultado de adu.vaciar |
| Calibración del peso unitario | 6.3, 11.5 | adu.peso con muestras y dispersión |
| Peso cambió en reposo | 17.2 | adu.peso_cambio, adu.peso_inestable |
| Tambor movido sin orden | 17.2 | adu.tambor_movido |
| Casete retirado sin orden | 17.2 | adu.casete_ausente con solicitado falso |
| Cajón abierto sin orden | 17.2 | cajon.abierto con solicitado falso |
| Apagado ordenado con la UPS | 15 | modulo.seguro |
| Verificación de inventario al volver la energía | 15.2 | modulo.arranque, estado y adu.peso (gramos contra gramos) |
| El firmware no tiene reloj; la fecha la pone el controlador | 16.3 | seq, t_ms y arranque_id |
| Diagnóstico: módulos, ADU, balanza sin respuesta, versión | 13.2 | ping, modulo.diagnostico, error |
| Actualización de software | 13.3 | Actualización del firmware desde el controlador (11.1) |
| Configuración física, exclusiva de soporte técnico | 12.3 | config.leer y config.escribir; quién puede usarlas lo controla la aplicación |
| Carro desnivelado | 17.4 | Fuera del módulo: el acelerómetro va en el controlador |

# Anexo C. Ejemplos de mensajes

Ilustrativos. El formato definitivo lo cierra el programador en el hito 1.

### Vuelta vacía, reintento y entrega

→ {"op":"b19e04","cmd":"adu.entregar","cajon":1,"adu":1,"cantidad":1,

"color":[0,160,255,0]}

← {"op":"b19e04","estado":"aceptada"}

← {"evento":"adu.vuelta_vacia","op":"b19e04","cajon":1,"adu":1,"seq":88,"t_ms":51230}

← {"evento":"adu.unidad_en_puerto","op":"b19e04","cajon":1,"adu":1,"n":1,

"t_vuelta_ms":4402,"pwm":70,"delta_g":33.9,"seq":89,"t_ms":57710}

← {"evento":"adu.unidad_entregada","op":"b19e04","cajon":1,"adu":1,"n":1,

"t_retiro_ms":8120,"seq":90,"t_ms":65830}

← {"op":"b19e04","estado":"ok","entregadas":1,"en_puerto":0,"vueltas_vacias":1,

"peso_inicial_g":790.2,"peso_final_g":756.3,"seq":91,"t_ms":65840}

### Atasco y ADU fuera de servicio

← {"evento":"adu.atasco","op":"c22a10","cajon":1,"adu":3,

"tipo":"no_volvio_al_reposo","seq":140,"t_ms":120400}

← {"evento":"adu.atasco","op":"c22a10","cajon":1,"adu":3,

"tipo":"no_volvio_al_reposo","reintento":1,"seq":141,"t_ms":129550}

← {"evento":"adu.fuera_de_servicio","cajon":1,"adu":3,"motivo":"atasco",

"seq":142,"t_ms":129551}

← {"op":"c22a10","estado":"parcial","entregadas":0,"motivo":"atasco",

"seq":143,"t_ms":129560}

### Arranque tras un corte con el tambor a mitad de vuelta

← {"evento":"modulo.arranque","cajon":1,"version":"1.5.0","causa":"encendido",

"arranque_id":57,"seq":1,"t_ms":412}

→ {"op":"d0001","cmd":"adu.entregar","cajon":1,"adu":2,"cantidad":1}

← {"op":"d0001","estado":"error","motivo":"estado_no_leido"}

→ {"op":"d0002","cmd":"estado","cajon":1}

← {"op":"d0002","estado":"ok","cajon_estado":"cerrado",

"adus":[ … {"adu":2,"tambor_en_reposo":false, … } … ]}

→ {"op":"d0003","cmd":"adu.reposo","cajon":1,"adu":2}

← {"op":"d0003","estado":"aceptada"}

← {"op":"d0003","estado":"ok","llego_al_puerto":false,"t_vuelta_ms":2105,

"seq":2,"t_ms":9880}
