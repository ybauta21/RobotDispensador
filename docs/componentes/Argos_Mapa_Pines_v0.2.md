# Argos: propuesta de mapa de pines (v0.2)

> **13/12/2026:** para el MVP rige la **v0.3** (un ESP32 por ADU, decisión 004). Esta versión queda como variante de un ESP32 por cajón, la arquitectura de la spec v1.5.

Basada en la especificación de firmware v1.5 (§3.3, §3.4, §3.5, §9.3) y en el cableado real del kit (`Argos_Relevamiento_Kit.md`). Reemplaza a la v0.1 (rev. 2), que estaba hecha para el TCRT5000 con multiplexor. Etapa E0 del plan v1.5.

Está diseñada para 6 ADU; el prototipo de 3 usa el mismo mapa con menos componentes. **Es una propuesta de escritorio: no está probada ni aprobada por Synexia.** La tabla de pines y los circuitos de interfaz son entregables del hito 2. CONFIDENCIAL.

**Cambios respecto de v0.1**
- **GPIO 27:** pasa a ser el portador de 38 kHz; sale el multiplexor.
- **Pines directos nuevos:** LED del frente (GPIO 23) e interrupción de los MCP (GPIO 5).
- **Cerradura:** pasa al expansor (§3.4).
- **Hall:** reemplaza al microswitch de casete.
- **Por ADU se suman** el receptor IR y la habilitación del emisor; se agrega el sensor "pasó el tope".
- **Vibrador:** se quita.
- **Lectura de entradas:** la consulta cada 5 ms se reemplaza por interrupción, por el requisito de ≤ 10 ms del switch al freno.

## 1. ESP32 DevKit de 38 pines

| GPIO | Señal | Sentido | Nota |
| --- | --- | --- | --- |
| 1 | USB TX | Salida | Protocolo con el controlador |
| 3 | USB RX | Entrada | Protocolo con el controlador |
| 21 | I2C SDA | Bidireccional | **Ya cableado en el kit.** 400 kHz |
| 22 | I2C SCL | Salida | **Ya cableado en el kit** |
| 5 | INT de los MCP23017 (wired-OR) | Entrada | INTA/INTB en espejo, drenaje abierto, pull-up de 10 kΩ a 3,3 V. En reposo queda alta, que es lo que GPIO 5 necesita al arrancar. Es una entrada, no un actuador (§3.4) |
| 32 | DT balanza ADU 1 | Entrada | **Ya cableado en el kit** |
| 34 | DT balanza ADU 2 | Entrada | Solo entrada |
| 35 | DT balanza ADU 3 | Entrada | Solo entrada |
| 36 | DT balanza ADU 4 | Entrada | Solo entrada (SVP) |
| 39 | DT balanza ADU 5 | Entrada | Solo entrada (SVN) |
| 14 | DT balanza ADU 6 | Entrada | Tiene PWM al arrancar: solo como entrada |
| 33 | SCK común de balanzas | Salida | **Ya cableado en el kit** |
| 25 | PWM único de motores (ENA/ENB de todos los L298N) | Salida | **Ya cableado en el kit.** Pull-down de 10 kΩ. Quitar los jumpers ENA/ENB |
| 27 | Portador de 38 kHz de los emisores (LEDC) | Salida | **En el kit está cableado como entrada del IR:** hay que recablearlo. El ciclo de trabajo fija la potencia (§3.5) |
| 26 | Habilitación general de actuadores | Salida | Pull-down de 10 kΩ. Ver sección 4 |
| 4 | Datos LED puerto ADU 1 | Salida | RMT |
| 16 | Datos LED puerto ADU 2 | Salida | |
| 17 | Datos LED puerto ADU 3 | Salida | |
| 13 | Datos LED puerto ADU 4 | Salida | |
| 18 | Datos LED puerto ADU 5 | Salida | |
| 19 | Datos LED puerto ADU 6 | Salida | |
| 23 | Datos LED frente del cajón | Salida | **En el kit maneja el relé de la cerradura:** la cerradura pasa al expansor (§3.4). Para el banco se puede mantener el relé en GPIO 23 hasta montar la tira del frente |

Quedan **22 pines usados**. GPIO 0, 2, 12 y 15 (de arranque) quedan libres y sin actuadores. GPIO 6 a 11 son de la flash y no se tocan.

**Comprobación contra §3.4**
- Directos al ESP32: datos LED (6 + frente), DT de cada HX711, SCK común, PWM único, portador de 38 kHz, I2C, INT de los MCP y comunicación. Todo cumplido.
- Ningún actuador en los pines 0, 2, 5, 12 o 15. Cumplido.

**RS-485 (etapa posterior, §12.12):** no queda margen de pines comunes.
- Opciones a evaluar: TX en GPIO 15 y DE en GPIO 2 con pull-down (receptor habilitado al arrancar), y RX por UART0 si el USB deja de usarse para el protocolo.
- O bien mover las luces a un driver por I2C/SPI.
- Se decide en esa etapa.

## 2. Expansores MCP23017

Cada expansor atiende 2 ADU: el puerto A la impar y el B la par. Direcciones: U1 = 0x20, U2 = 0x21, U3 = 0x22. El prototipo de 3 ADU usa U1 y U2.

- GPA7 y GPB7 se usan solo como salida, según la nota del fabricante. Por eso ahí va la habilitación del emisor.
- El pin 6 de cada puerto queda para las señales del cajón.

| Pin | U1 | U2 | U3 | Sentido |
| --- | --- | --- | --- | --- |
| GPA0 | Tambor ADU 1 | Tambor ADU 3 | Tambor ADU 5 | Entrada, interrupción por cambio |
| GPA1 | Hall casete ADU 1 | Hall casete ADU 3 | Hall casete ADU 5 | Entrada |
| GPA2 | Receptor IR ADU 1 | Receptor IR ADU 3 | Receptor IR ADU 5 | Entrada |
| GPA3 | IN1 ADU 1 | IN1 ADU 3 | IN1 ADU 5 | Salida |
| GPA4 | IN2 ADU 1 | IN2 ADU 3 | IN2 ADU 5 | Salida |
| GPA5 | Solenoide casete ADU 1 | Solenoide casete ADU 3 | Solenoide casete ADU 5 | Salida |
| GPA6 | **Cajón cerrado** | **Cerradura del cajón** | Libre | U1 entrada, U2 salida |
| GPA7 | /OE emisor ADU 1 | /OE emisor ADU 3 | /OE emisor ADU 5 | Salida |
| GPB0 | Tambor ADU 2 | Tambor ADU 4 | Tambor ADU 6 | Entrada, interrupción por cambio |
| GPB1 | Hall casete ADU 2 | Hall casete ADU 4 | Hall casete ADU 6 | Entrada |
| GPB2 | Receptor IR ADU 2 | Receptor IR ADU 4 | Receptor IR ADU 6 | Entrada |
| GPB3 | IN1 ADU 2 | IN1 ADU 4 | IN1 ADU 6 | Salida |
| GPB4 | IN2 ADU 2 | IN2 ADU 4 | IN2 ADU 6 | Salida |
| GPB5 | Solenoide casete ADU 2 | Solenoide casete ADU 4 | Solenoide casete ADU 6 | Salida |
| GPB6 | **Pasó el tope** | **Pestillo del tope** | Libre | U1 entrada, U2 salida |
| GPB7 | /OE emisor ADU 2 | /OE emisor ADU 4 | /OE emisor ADU 6 | Salida |

- Las señales del cajón quedan en U1 y U2, así que el prototipo funciona sin U3.
- **Microswitches** (tambor y cajón cerrado): a GND, con el pull-up interno del expansor.
- **"Pasó el tope":** se cablea por el contacto NC. Circuito cerrado (entrada baja) = dentro de la apertura parcial; abierto (alta) = pasó el tope o cable cortado (§3.2).
- **Hall DRV5032AJ** (drenaje abierto): pull-up externo de 10 kΩ a 3,3 V en el módulo, por la longitud del cable. Baja = presente.
- **Receptor TSSP4038** (salida activa baja con pull-up interno): directo a la entrada. Se lee cada 20 ms por consulta.
- **Compuertas de MOSFET e IN1/IN2:** cada una con pull-down de 10 kΩ.
- **Interrupciones:** solo los pines 0 (tambor) tienen interrupción por cambio. El resto se lee por consulta (antirrebote de 30 ms y 100 ms).

**Freno en ≤ 10 ms (§3.4):**
1. INT llega a GPIO 5.
2. El manejador pone el PWM (GPIO 25, directo) en 0, lo que corta el motor en microsegundos.
3. Lee el GPIO del MCP para confirmar el flanco.
4. Aplica el freno: IN1 = IN2 y PWM al 100 %, con dos transacciones I2C de ~0,1 ms cada una a 400 kHz.

El sinfín es autobloqueante, así que el tambor se detiene apenas se corta el par. Medir la latencia con osciloscopio en E11.

## 3. Barrera del puerto (38 kHz)

```
GPIO 27 (LEDC 38 kHz, ciclo de trabajo = potencia) ──┬── 1A ─┐
                                                     ├── 2A  │ 74AHCT125 a 5 V
                                                     ├── 3A  │ (entradas TTL: aceptan 3,3 V)
                                                     └── 4A ─┘
MCP /OE ADU n (pull-up 10 kΩ → deshabilitado al arrancar) ── nOE
nY ── R_emisor ── vía 14 (ánodo TSAL4400) ── cátodo a GND dentro de la ADU
Receptor TSSP4038 (3,3 V por vía 7) ── vía 13 ── MCP GPx2
```

- Se usa un 74AHCT125 cada 4 emisores (2 para 6 ADU). Es el mismo integrado que el adaptador de nivel de los LED, así se compra un solo tipo.
  - **(Propuesta)** La v1.5 sugiere un 74HC125. Alimentado a 3,3 V entrega pocos mA, y a 5 V no reconoce los 3,3 V del ESP32 como nivel alto. El AHCT a 5 V resuelve las dos cosas.
- **R_emisor:** se dimensiona en banco con el cupón del piso. Arrancar con unos 100 Ω (≈ 25 mA pico) y bajar la potencia por ciclo de trabajo. La v1.5 pide trabajar con poco margen.
- **Lectura de a una ADU:**
  1. Habilitar solo su /OE.
  2. Esperar unos 0,5 ms (el receptor responde en unos 300 µs).
  3. Leer 5 veces cada 20 ms.
  Con 6 ADU y una lectura cada 20 ms, la ADU que entrega tiene prioridad. Las demás se leen en ranuras alternadas **(propuesta)**.
- **Autoprueba (§3.5):** paso 1 con /OE deshabilitado, paso 2 al nivel de trabajo, paso 3 a la mitad del mínimo de calibración.
- **Falla de cable:** un receptor desconectado o un emisor cortado se leen "ocupado" (falla segura). Una salida del receptor a masa se lee "libre"; eso lo detecta el paso 1 de la autoprueba (prueba 31).

## 4. Apagado seguro por hardware

El MCP23017 mantiene sus salidas aunque el ESP32 se reinicie. GPIO 26 resuelve eso: en un reset queda sin manejar y el pull-down lo lleva a 0.

| Opción | Cómo | A favor | En contra |
| --- | --- | --- | --- |
| 1. RESET de los expansores | GPIO 26 al pin RESET de los MCP23017 | Un cable | **El módulo del kit no parece tener RESET accesible:** su conector tiene 6 pines y ninguno de los visibles es RESET |
| 2. Corte general | GPIO 26 maneja un interruptor de los 12 V y 24 V de motores, solenoides, cerradura y pestillo | Cubre también una falla del expansor o del bus I2C | Más componentes |

**Recomendación:**
- En el banco: opción 2, con el segundo canal del relé del kit (GPIO 26 activa el relé y el relé alimenta a los actuadores).
- Para el equipo final: Synexia elige entre las dos (B2).
- En un cuelgue, las salidas siguen activas hasta que actúa el watchdog. La detección de caída de tensión (brownout) también reinicia la placa (§9.3).

Con cualquiera de las dos opciones, el pull-down de 10 kΩ en cada compuerta e IN1/IN2 mantiene todo inactivo mientras el MCP arranca con sus pines como entradas.

## 5. Agregados que hay que pedirle a Synexia

| Componente | Cantidad | Para qué |
| --- | --- | --- |
| Resistencias de 10 kΩ | 1 por compuerta, IN1 e IN2, más GPIO 25 y 26 | Salidas inactivas al arrancar |
| Resistencias de 10 kΩ | 1 por /OE de emisor, 1 por Hall y 1 para la INT | Pull-ups |
| 74AHCT125 | 2 para 6 ADU (1 para el prototipo) | Portador IR con habilitación por ADU |
| 74AHCT125 | 2 (6 tiras de puerto + 1 de frente) | Datos LED a 5 V, si las tiras no aceptan 3,3 V (§12.7) |
| Resistencias del emisor | 1 por ADU | Corriente del TSAL4400, a definir en banco |
| Cableado de la INT de los MCP23017 | 1 | Latencia ≤ 10 ms del tambor |
| MCP23017 con RESET accesible | 2 (3 con 6 ADU) | Solo si se elige la opción 1 de la sección 4 |
| MOSFET para la cerradura y el pestillo (12 V) | 2 | La cerradura pasa a MOSFET por expansor; el relé del kit queda para el corte general |
