# Argos: propuesta de mapa de pines (v0.1, revisión 2)

Revisión 2: los pines del ESP32 se ajustaron al cableado real del kit (`Argos_Relevamiento_Kit.md`).

Etapa E0 del plan. Diseñado para 6 ADU; el prototipo de 3 usa el mismo mapa con menos componentes. **Es una propuesta de escritorio: no está probada ni aprobada por Synexia.** CONFIDENCIAL.

## 1. ESP32 DevKit de 38 pines

| GPIO | Señal | Sentido | Nota |
| --- | --- | --- | --- |
| 1 | USB TX | Salida | Comunicación con el controlador |
| 3 | USB RX | Entrada | Comunicación con el controlador |
| 21 | I2C SDA | Bidireccional | **Ya cableado en el kit** |
| 22 | I2C SCL | Salida | **Ya cableado en el kit** |
| 32 | DT balanza ADU 1 | Entrada | **Ya cableado en el kit** |
| 34 | DT balanza ADU 2 | Entrada | Pin de solo entrada |
| 35 | DT balanza ADU 3 | Entrada | Pin de solo entrada |
| 36 | DT balanza ADU 4 | Entrada | Solo entrada (SVP en la bornera) |
| 39 | DT balanza ADU 5 | Entrada | Solo entrada (SVN en la bornera) |
| 14 | DT balanza ADU 6 | Entrada | Tiene pull-up al arrancar: no usar para actuadores |
| 33 | SCK común de balanzas | Salida | **Ya cableado en el kit** |
| 27 | Sensor IR del puerto | Entrada analógica | **Ya cableado en el kit.** Salida del multiplexor. Es ADC2: funciona porque el WiFi está apagado. La especificación menciona ADC1: avisar a Synexia |
| 4 | Datos LED ADU 1 | Salida |  |
| 16 | Datos LED ADU 2 | Salida |  |
| 17 | Datos LED ADU 3 | Salida |  |
| 13 | Datos LED ADU 4 | Salida |  |
| 18 | Datos LED ADU 5 | Salida | Se muda a GPIO 2 al pasar a RS-485 |
| 19 | Datos LED ADU 6 | Salida | Se muda a GPIO 15 al pasar a RS-485 |
| 23 | Relé de la cerradura | Salida | **Ya cableado en el kit.** Pull-down externo de 10 kΩ y jumper del relé en High |
| 25 | PWM único de motores | Salida | **Ya cableado en el kit.** Pull-down externo de 10 kΩ. Quitar los jumpers ENA/ENB |
| 26 | Habilitación de actuadores | Salida | Pull-down externo de 10 kΩ. Ver sección 4 |
| 5 | Libre | – | Reservado para RS-485 |

Son 21 pines usados y 1 libre. GPIO 0, 2, 12 y 15 (arranque) quedan sin usar. GPIO 6 a 11 son de la memoria interna: no se tocan.

**RS-485 a futuro:** al mudar los LED 5 y 6 a GPIO 2 y 15 se liberan 18 y 19. Con GPIO 5 alcanzan los tres pines: TX en 5, RX en 19 y dirección en 18, con pull-down. La restricción de §3.4 sobre pines de arranque es para actuadores, y los datos de LED no lo son. Hay que verificar que la placa arranque y se pueda grabar con los LED conectados.

## 2. Expansores MCP23017

Cada expansor atiende 2 ADU: el puerto A la impar y el B la par. Direcciones: U1 = 0x20, U2 = 0x21, U3 = 0x22. El prototipo de 3 ADU usa U1 y U2.

| Pin | U1 (ADU 1 y 2) | U2 (ADU 3 y 4) | U3 (ADU 5 y 6) | Sentido |
| --- | --- | --- | --- | --- |
| GPA0 | Tambor ADU 1 | Tambor ADU 3 | Tambor ADU 5 | Entrada |
| GPA1 | Casete ADU 1 | Casete ADU 3 | Casete ADU 5 | Entrada |
| GPA2 | **Cajón cerrado** | **Multiplexor S0** | Libre | U1 entrada, U2 salida |
| GPA3 | **Tope parcial** | **Multiplexor S1** | Libre | Salida |
| GPA4 | Vibrador ADU 1 | Vibrador ADU 3 | Vibrador ADU 5 | Salida |
| GPA5 | Solenoide ADU 1 | Solenoide ADU 3 | Solenoide ADU 5 | Salida |
| GPA6 | IN1 ADU 1 | IN1 ADU 3 | IN1 ADU 5 | Salida |
| GPA7 | IN2 ADU 1 | IN2 ADU 3 | IN2 ADU 5 | Salida |
| GPB0 | Tambor ADU 2 | Tambor ADU 4 | Tambor ADU 6 | Entrada |
| GPB1 | Casete ADU 2 | Casete ADU 4 | Casete ADU 6 | Entrada |
| GPB2 | **Emisores IR** | **Multiplexor S2** | Libre | Salida |
| GPB3 | Libre | Libre | Libre | – |
| GPB4 | Vibrador ADU 2 | Vibrador ADU 4 | Vibrador ADU 6 | Salida |
| GPB5 | Solenoide ADU 2 | Solenoide ADU 4 | Solenoide ADU 6 | Salida |
| GPB6 | IN1 ADU 2 | IN1 ADU 4 | IN1 ADU 6 | Salida |
| GPB7 | IN2 ADU 2 | IN2 ADU 4 | IN2 ADU 6 | Salida |

- GPA7 y GPB7 se usan solo como salida, como recomienda el fabricante.
- Los microswitches van a GND con el pull-up interno del expansor.
- Las entradas se leen por consulta cada 5 ms. No hacen falta pines de interrupción.
- Cada compuerta de MOSFET y cada IN1/IN2 lleva pull-down de 10 kΩ.

## 3. Sensor del puerto

- **Multiplexor 74HC4051 a 3,3 V:** canales 0 a 5 para ADU 1 a 6, salida a GPIO 27. Cada fototransistor lleva su carga de 10 kΩ a 3,3 V.
- **Emisores:** un solo transistor del lado de los 5 V (PNP o MOSFET canal P, manejado por un NPN) enciende todos a la vez. Cada emisor mantiene su resistencia de 150 Ω. Son unos 25 mA por emisor y 150 mA con 6.
- **Sentido de la señal:** con una unidad delante, la tensión **baja**. Diferencia = lectura apagado − lectura encendido.
- **Riesgo con luz intensa:** si la luz ambiente satura el fototransistor, las dos lecturas quedan cerca de 0 V y la diferencia también. Parecería "libre" aunque haya una unidad. Si la lectura con el emisor apagado es muy baja, el firmware debe informar "sensor cegado" y no girar (observación A13).

**Alternativa de 38 kHz (§12.1):** GPIO 27 pasa a generar la portadora de los emisores. Los 6 receptores van a GPB2 y GPB3 de U1, y a GPA2, GPA3, GPB2 y GPB3 de U2. Se retira el multiplexor. No hace falta ningún pin más.

## 4. Apagado seguro por hardware

El MCP23017 mantiene sus salidas aunque el ESP32 se reinicie. GPIO 26 resuelve eso: en un reset queda sin manejar y el pull-down lo lleva a 0.

| Opción | Cómo | A favor | En contra |
| --- | --- | --- | --- |
| 1. RESET de los expansores | GPIO 26 al pin RESET de los MCP23017 | Un cable | **El módulo del kit no parece tener RESET accesible:** su conector tiene 6 pines y ninguno de los visibles es RESET |
| 2. Corte general | GPIO 26 maneja un interruptor de los 12 V y 24 V de motores y solenoides | Cubre también una falla del expansor o del bus I2C | Más componentes |

**Recomendación:** en el banco, la opción 2 con el segundo canal del relé del kit, que está libre en la especificación: GPIO 26 activa el relé y el relé alimenta a los actuadores. Para el equipo final, Synexia elige entre las dos. En un cuelgue, las salidas siguen activas hasta que actúa el watchdog (1 s propuesto).

## 5. Agregados que hay que pedirle a Synexia

| Componente | Cantidad | Para qué |
| --- | --- | --- |
| Resistencias de 10 kΩ | 1 por compuerta, IN1, IN2 y GPIO 23, 25 y 26 | Salidas inactivas al arrancar |
| 74HC4051 | 1 | Sensor del puerto |
| Transistor PNP o MOSFET canal P, más NPN | 1 juego | Emisores IR |
| 74AHCT125 | 1 cada 4 ADU | Datos LED a 5 V, si hace falta (§12.5) |
| MCP23017 con RESET accesible y dirección configurable | 2 (3 con 6 ADU) | Apagado seguro, si se elige la opción 1 |
