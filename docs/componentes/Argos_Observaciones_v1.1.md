# Argos: observaciones a la especificación de firmware v1.1

Revisión del 8/12/2026 sobre `Argos_Especificacion_Firmware_Modulo_Cajon_v1.1.md`, contrastada con las fotos del kit y con la documentación del repositorio. Es una revisión de escritorio: nada se probó en banco. Las propuestas no están acordadas con Synexia. CONFIDENCIAL.

**Conclusión:** la base es sólida y alcanza para empezar transporte, protocolo y drivers. Antes de programar la entrega hay que cerrar A1 a A6; antes de energizar el kit, B1; antes de armar el módulo, B2 a B4.

## A. Lógica: definir con Synexia antes de programar la entrega

| # | Sección | Problema | Propuesta |
| --- | --- | --- | --- |
| A1 | 9.1 / 9.8 | **Posible doble entrega tras un reinicio.** Si el módulo entrega y se reinicia antes de que la Raspi reciba el resultado, olvida el `op`. Si la Raspi lo reenvía, entrega otra vez. | Guardar los `op` en memoria no volátil: "iniciada" antes de girar y el resultado al terminar. Si quedó a medias, responder `interrumpida` sin mover nada. |
| A2 | 4 / 9.1 | "Toda orden lleva `op`" y se guardan 16. Con un ping cada 2 s, los pings llenan esa memoria en 32 s y se pierde la protección. | Recordar solo órdenes de actuación aceptadas. Los rechazos no se guardan. Definir qué pasa si llega un `op` en curso o repetido con otros parámetros. |
| A3 | 7.1 | **Falsa discrepancia si el usuario es rápido.** El sensor se evalúa después del giro, 1 s de reposo y la pesada. Si la unidad ya fue retirada, da "libre + una unidad" y se detiene. | Registrar si el puerto estuvo ocupado en algún momento desde el inicio del giro, y evaluar con ese dato. |
| A4 | 7.1 / 7.6 | **No hay forma de volver el tambor al reposo.** Tras un reinicio, un `abortar` o un atasco queda a mitad de vuelta. La entrega siguiente contaría como vuelta completa un giro parcial. | Exigir tambor en reposo para entregar y agregar una orden `adu.reposicionar`, que pese y vigile el puerto porque puede caer una unidad. |
| A5 | 7.2 / 9.9 | **La recuperación de atasco puede violar 9.9.** Si la unidad cayó antes del atasco, la reversa y el reintento giran con el puerto ocupado y pueden sacar una segunda unidad. | Antes de la reversa y del reintento, verificar puerto y peso. Si algo cambió, detener e informar. |
| A6 | 9.9 | No dice si vale solo al iniciar el giro o también durante. La unidad ocupa el puerto antes de que termine la vuelta, y una mano también activa el sensor. | Confirmar: se verifica al iniciar; una vez en giro, se completa la vuelta. Synexia debe validar el riesgo para la mano del usuario (relacionado con el punto abierto 7). |
| A7 | 7.5 | **La apertura total no va a funcionar con el tope instalado.** El tope se corta cuando el microswitch indica "abierto", o sea en los primeros milímetros, antes de que el cajón pase por el tope. | Mantener el tope energizado hasta `ttl_s` o un tiempo propio. |
| A8 | 5 / 7.5 | Sin tope instalado (el prototipo), no se define qué hace `cajon.abrir` en modo "parcial": abriría todo. | Decidir: rechazar, o abrir y avisarlo en la respuesta. |
| A9 | 5 / 8 / 9.6 | Qué se acepta durante una operación es contradictorio. `liberar_casete` se rechaza solo en "esa ADU", pero 9.6 habla de todo el cajón. `abortar` y `adu.led` no figuran como permitidas. `adu.peso` se atiende siempre, pero no se puede pesar en giro. | Permitir siempre `ping`, `estado`, `adu.peso`, `abortar`, `adu.led` y `config.leer`; el resto, "ocupado". En giro, `adu.peso` devuelve la última lectura con `estable: false`. |
| A10 | 5 / 9.5 | `servicio.probar` acciona una salida sin tiempo límite y no dice si respeta 9.5, 9.6 y 9.9. `config.escribir` permite subir los límites de seguridad sin tope. | `ttl_ms` obligatorio en `servicio.probar`, y máximos absolutos fijos en el firmware. |
| A11 | 7.1 | Si `tol_g` es mayor o igual a la mitad de `peso_unit_g`, "cero" y "una unidad" se superponen. | Rechazar con `parametro_invalido`. |
| A12 | 7.1 | No se define qué pasa si durante la entrega falla la balanza, se quita el casete o no se logra una lectura estable. | Detener, resultado "parcial" y motivo propio. No iniciar con la balanza en falla. |
| A13 | 3.5 / 9.9 | **Con luz muy intensa el sensor puede decir "libre" estando ocupado.** Si el fototransistor se satura, la lectura es igual con el emisor encendido o apagado, y la diferencia da cero. | Detectar la saturación, informar "sensor cegado" y no girar. Incluirlo en la validación del punto abierto 1. |

## B. Hardware

| # | Sección | Problema | Propuesta |
| --- | --- | --- | --- |
| B1 | 3.1 | **El solenoide del kit es de 12 V, no de 24 V.** La etiqueta dice JF-0530B, 12 VDC, 300 mA (unos 40 Ω). A 24 V tomaría unos 0,6 A, muy cerca de los 0,57 A del documento: puede que hayan anotado la corriente del de 12 V conectado a 24 V. Serían 4 veces su potencia nominal, hasta 30 s. | **No conectarlo a 24 V.** Pedir a Synexia el modelo definitivo. |
| B2 | 3.4 / 9.3 | **Los pull-down no alcanzan para cumplir 9.3.** Si el ESP32 se cuelga o se reinicia, el MCP23017 sigue alimentado y mantiene sus salidas: un solenoide activo queda activo. | Llevar el RESET de los MCP23017 a un GPIO con pull-down, más pull-down en cada compuerta. En un cuelgue, la salida sigue activa hasta que actúa el watchdog: usar un plazo corto y acordarlo. |
| B3 | 3.3 / 3.5 | El emisor IR se alimenta desde 5 V por el ánodo (vía 14), con el cátodo a GND. Ni el ESP32 ni el MCP23017 conmutan 5 V directamente. Tampoco está asignado en 3.4. | Transistor del lado positivo, o alimentarlo a 3,3 V desde un GPIO (unos 14 mA con 150 Ω). Considerar la alternativa de 38 kHz, que no puede modularse por I2C. |
| B4 | 3.4 / 3.5 | Con 6 ADU no alcanzan los pines. "GPIO 34 a 39" son solo 4 en el DevKit (34, 35, 36 y 39). Hay 22 GPIO útiles sin los de arranque 0, 2, 12 y 15. Se necesitan 19 (6 LED, 6 DT, SCK, PWM, relé, 2 I2C, 2 USB) más 6 del sensor: 25. | Multiplexor analógico 74HC4051 con selección por MCP23017: 20 pines, 21 con el RESET de B2. Queda 1 libre: RS-485 necesita otros 2 o 3, así que hay que preverlo ahora. |
| B5 | 3.2 | En el kit no se ve conversor a 12 V, y el L298N parece conectado a los 24 V de la fuente. El motor es de 12 V. | Verificar con tester antes de energizar. |
| B6 | 3.5 / 11.2 | El sensor IR del kit parece un par emisor/receptor de barrera, no un TCRT5000. En las fotos tampoco están la cerradura ni la tira LED. La lista de 11.2 omite sensor IR, relé y cerradura, necesarios para las pruebas 6, 7, 10 y 15. | Pedir los faltantes. |
| B7 | 8 / 10 / 11.3 | La célula de 5 kg difícilmente cumpla la prueba 13: 0,5 g es el 0,01 % de su escala, y las económicas suelen repetir en torno al 0,03 % (1,5 g). Con umbral de 3 g, retirar unidades más livianas no se detecta (prueba 9). | Pedir el peso mínimo de unidad y el peso máximo del casete cargado. Evaluar células de 1 o 2 kg. |
| B8 | 8 | `adu.peso_cambio` no define contra qué referencia compara. La deriva térmica y los golpes al abrir el cajón pueden dar falsas alarmas. | Comparar solo lecturas estables, con una referencia que siga la deriva lenta. |
| B9 | 3.1 | El L298N pierde cerca de 2 V: el motor recibe unos 10 V y la vuelta puede acercarse a 5 s o más. Además, IN1 = IN2 frena solo con el PWM activo. | Medir con carga y ajustar el máximo de 7 s. |
| B10 | 3.2 | Con 6 ADU, 36 LED RGBW en blanco pleno rondan los 3 A, todo lo que da el conversor de 5 V del kit. | Limitar el brillo o usar un conversor mayor. |
| B11 | 3.2 | El relé del kit se configura por jumper para activarse en alto o en bajo. En bajo, podría abrir la cerradura en un reset. | Jumper en nivel alto y pull-down. |

## C. Protocolo: huecos a completar

| # | Sección | Problema | Propuesta |
| --- | --- | --- | --- |
| C1 | 4 | El ejemplo no cumple el texto: las respuestas no llevan `cajon`, `adu.puerto_libre` no repite `op`, y falta `adu.puerto_ocupado` (los `seq` 412, 413 y 414 son consecutivos). `ping`, `abortar` y `config.*` tampoco listan `cajon`. | Corregir el ejemplo y la tabla. |
| C2 | 6 / prueba 3 | **Los eventos son la base de la auditoría, pero se pierden si la Raspi no está escuchando.** No hay confirmación ni reenvío, y la prueba 3 exige un "evento al reconectar". | Cola de eventos con confirmación por `seq` y un identificador de arranque, porque `seq` vuelve a empezar. Definir si debe sobrevivir a un corte. |
| C3 | 4 / prueba 3 | Abrir el puerto USB puede reiniciar el DevKit (líneas DTR/RTS): al reconectar se vería `modulo.arranque` y no `modulo.seguro`. El ESP32 también imprime texto propio al arrancar. | La Raspi abre el puerto sin activar DTR/RTS y descarta líneas que no sean JSON. Evaluar anular el auto-reset en producción. |
| C4 | 4 | Sin código de verificación, un byte alterado puede cambiar `cantidad` y seguir siendo JSON válido. | Agregar CRC por línea y largo máximo de mensaje. |
| C5 | 4 | En RS-485 los eventos espontáneos de varios cajones chocan entre sí: el protocolo no sirve "sin cambios". | Prever que la Raspi consulte a cada cajón por turno. Se resuelve con la cola de C2. |
| C6 | 5 / 7 | Faltan motivos finales en la lista (`sin_entrega`, `retiro_pendiente`, discrepancia, atasco, abortada). No se define cuándo es "error" y cuándo "parcial" con 0 entregadas. | Tabla única de resultados y motivos. |
| C7 | 5 / 7.4 | No hay evento para "venció `ttl_s` sin retiro" ni para un cajón que no se abrió. | Tratar `cajon.abrir` y `adu.liberar_casete` como órdenes con resultado final. |
| C8 | 5 / 10 | Faltan los nombres JSON de los parámetros y el formato de `estado`, `config.*` y `servicio.probar`. | Los proponemos nosotros y Synexia los aprueba. |

## D. Impacto en lo que ya teníamos

- **WiFi/TCP queda descartado** por la regla 9.10. Salen del diseño v0.1 el canal TCP, `AUTH`, mDNS y la configuración WiFi.
- **El protocolo propio se reemplaza:** `id` pasa a `op`, `OPEN`/`CLOSE`/`WEIGH` pasan a `cajon.*` y `adu.*`, y los errores a `motivo`.
- **La secuencia de entrega pasa de la Raspi al ESP32.** El diseño v0.1 la ponía en la Raspi.
- **El heartbeat pasa de 5 s a 6 s**, con ping cada 2 s y `estado` obligatorio antes de actuar.
- **Se mantienen** USB serie a 115200, JSON por línea y C++/Arduino con PlatformIO.
- **El encargo cubre solo el firmware** y una consola de PC. La aplicación de la Raspi figura fuera de alcance: confirmar quién hace la API en FastAPI.
- El documento reemplaza al "Contrato de Dispositivo v0.2", que no está en el repositorio.
