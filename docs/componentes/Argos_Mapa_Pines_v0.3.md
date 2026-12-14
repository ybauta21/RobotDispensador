# Argos: propuesta de mapa de pines (v0.3, MVP: un ESP32 por ADU)

Basada en la especificación de firmware v1.5 (§3.3, §3.4, §3.5, §9.3), en el cableado real del kit (`Argos_Relevamiento_Kit.md`) y en la **decisión 004** (`docs/decisiones/004-esp32-por-adu.md`): un ESP32 por ADU, y el ESP32 de la ADU 1 maneja además el cajón.

La v0.2 (un ESP32 por cajón con 3 MCP23017) se conserva como variante, por si Synexia mantiene la arquitectura de la spec. **Es una propuesta de escritorio: no está probada ni aprobada por Synexia.** La tabla de pines y los circuitos de interfaz son entregables del hito 2. CONFIDENCIAL.

**Cambios respecto de v0.2**
- **Sin MCP23017 ni bus I2C:** todas las señales van directo al ESP32. GPIO 21/22 quedan libres (el MCP del kit se desconecta).
- **Microswitch del tambor a un pin con interrupción propia (GPIO 34):** el freno en ≤ 10 ms deja de depender de la INT del expansor.
- **Barrera:** un portador por módulo, sin habilitación por ADU ni lectura de a una. **El receptor queda en GPIO 27, como ya está cableado en el kit**; el portador va a GPIO 13.
- **Balanza:** un HX711 con su propio SCK. Sirve la librería estándar.
- **Motor:** PWM e IN1/IN2 propios del módulo. "Un motor por vez" por cajón lo garantiza la Raspi (decisión 004).
- **Cerradura en GPIO 23, como ya está cableada en el kit** (relé). El LED del frente pasa a GPIO 22.
- **Señales del cajón:** solo en el módulo con `rol_cajon` (ADU 1). En los demás módulos esos pines quedan sin conectar.

## 1. ESP32 DevKit de 38 pines

### 1.1 Señales de la ADU (todos los módulos)

| GPIO | Señal | Sentido | Nota |
| --- | --- | --- | --- |
| 1 | USB TX | Salida | Protocolo con el controlador |
| 3 | USB RX | Entrada | Protocolo con el controlador |
| 25 | PWM del motor (ENA del L298N) | Salida | **Ya cableado en el kit.** Pull-down de 10 kΩ. Quitar el jumper ENA. LEDC a 20 kHz |
| 18 | IN1 del motor | Salida | Pull-down de 10 kΩ. **Recablear:** en el kit va al MCP (PB1/PB2) |
| 19 | IN2 del motor | Salida | Pull-down de 10 kΩ. **Recablear**, ídem |
| 34 | Microswitch del tambor | Entrada | Solo entrada, sin pull-up interno: **pull-up externo de 10 kΩ a 3,3 V.** Interrupción por cambio |
| 35 | Hall del casete (DRV5032AJ) | Entrada | Solo entrada. Pull-up externo de 10 kΩ a 3,3 V (ya estaba previsto por la longitud del cable). Baja = presente |
| 27 | Receptor IR (TSSP4038) | Entrada | **Ya cableado en el kit.** Salida activa baja con pull-up interno del receptor |
| 13 | Portador de 38 kHz del emisor (LEDC) | Salida | Pull-down de 10 kΩ: emisor apagado al arrancar. El ciclo de trabajo fija la potencia (§3.5); ciclo 0 = emisor apagado (paso 1 de la autoprueba) |
| 32 | DT de la balanza (HX711) | Entrada | **Ya cableado en el kit** |
| 33 | SCK de la balanza | Salida | **Ya cableado en el kit** |
| 4 | Datos LED del puerto (SK6812) | Salida | RMT |
| 16 | Solenoide del casete (compuerta del MOSFET) | Salida | Pull-down de 10 kΩ |
| 26 | Habilitación general de actuadores | Salida | **Canal 2 del relé del kit.** Pull-down de 10 kΩ. Ver sección 4 |

### 1.2 Señales del cajón (solo el módulo con `rol_cajon`, ADU 1)

| GPIO | Señal | Sentido | Nota |
| --- | --- | --- | --- |
| 23 | Cerradura del cajón (12 V) | Salida | **Ya cableado en el kit** (canal 1 del relé). Para el equipo final, MOSFET. Pull-down de 10 kΩ |
| 17 | Pestillo del tope (Adafruit 1512, 12 V) | Salida | MOSFET, pull-down de 10 kΩ. Máx. 10 s energizado |
| 39 | Microswitch de cajón cerrado | Entrada | Solo entrada: pull-up externo de 10 kΩ a 3,3 V. Contacto a GND |
| 36 | "Pasó el tope" | Entrada | Solo entrada: pull-up externo de 10 kΩ. Por el contacto NC: cerrado (baja) = dentro de la apertura parcial; abierto (alta) = pasó el tope o cable cortado (§3.2) |
| 22 | Datos LED del frente del cajón | Salida | RMT. **En el kit es el SCL del MCP:** desconectarlo |

Quedan **19 pines usados** en el módulo de la ADU 1 y 14 en los demás. GPIO 0, 2, 5, 12, 14, 15 y 21 quedan libres. GPIO 6 a 11 son de la flash y no se tocan.

**Comprobación contra §3.4**
- Ningún actuador en los pines 0, 2, 5, 12 o 15. Cumplido.
- GPIO 34 a 39 solo como entradas, con pull-up externo. Cumplido.
- Freno en ≤ 10 ms: pin directo con interrupción. Cumplido con margen (sección 2).

**RS-485 (etapa posterior, §12.12):** quedan libres GPIO 14 (RX de UART2), 21 (TX) y 5 o 2 para DE. DE debe arrancar en recepción: pull-down y verificar que no altere el arranque. Se decide en esa etapa.

## 2. Freno en ≤ 10 ms (§3.4)

1. El flanco del microswitch llega a GPIO 34 (interrupción por cambio).
2. El manejador pone el PWM (GPIO 25) en 0, lo que corta el motor en microsegundos.
3. Aplica el freno: IN1 = IN2 (GPIO 18 y 19) y PWM al 100 %. Todo por registros de GPIO, sin bus.
4. El antirrebote y la evaluación de la vuelta se hacen después, en el ciclo principal.

El sinfín es autobloqueante, así que el tambor se detiene apenas se corta el par. Medir la latencia con osciloscopio en el plan 09.

## 3. Barrera del puerto (38 kHz)

```
GPIO 13 (LEDC 38 kHz, ciclo de trabajo = potencia) ── 1A ┐ 74AHCT125 a 5 V
                                       1OE a GND ────────┘ (entradas TTL: aceptan 3,3 V)
1Y ── R_emisor ── vía 14 (ánodo TSAL4400) ── cátodo a GND dentro de la ADU
Receptor TSSP4038 (3,3 V por vía 7) ── vía 13 ── GPIO 27
```

- Una compuerta del 74AHCT125 por módulo. Las otras tres quedan para el adaptador de nivel de los LED (puerto y frente). Si el emisor anda bien con un transistor NPN, se puede usar eso **(a definir en banco)**.
  - **(Propuesta)** La v1.5 sugiere un 74HC125: a 3,3 V entrega pocos mA y a 5 V no reconoce los 3,3 V del ESP32 como nivel alto. El AHCT a 5 V resuelve las dos cosas.
- **R_emisor:** se dimensiona en banco con el cupón del piso. Arrancar con unos 100 Ω (≈ 25 mA pico) y bajar la potencia por ciclo de trabajo.
- **Lectura:** cada 20 ms, 5 coincidencias. Ya no hay que repartir la lectura entre ADU.
- **Autoprueba (§3.5):** paso 1 con el ciclo en 0, paso 2 al nivel de trabajo, paso 3 a la mitad del mínimo de calibración.
- **Falla de cable:** un receptor desconectado o un emisor cortado se leen "ocupado" (falla segura). Una salida del receptor a masa se lee "libre"; eso lo detecta el paso 1 de la autoprueba (prueba 31).
- **Diafonía entre ADU vecinas (riesgo nuevo, decisión 004):** cada módulo enciende su emisor sin coordinarse con los demás. Verificar en el banco que el emisor de una ADU no alcance el receptor de la vecina con el puerto ocupado. Si pasa: ráfagas desfasadas o autopruebas coordinadas por la Raspi.

## 4. Apagado seguro por hardware

Sin expansores, todas las salidas son GPIO del ESP32. En un reset quedan en alta impedancia y el pull-down de 10 kΩ las lleva a 0: **la regla §9.3 se cumple sin RESET de expansores** (la observación B2 deja de aplicar en el MVP).

- **GPIO 26 (habilitación general)** se mantiene como segunda barrera: corta los 12 V y 24 V de motor, solenoide, cerradura y pestillo. Cubre un cuelgue con una salida encendida hasta que actúa el watchdog, y una compuerta de MOSFET en cortocircuito.
- En el banco, con el canal 2 del relé del kit. Para el equipo final, Synexia decide si lo mantiene.
- El watchdog y la detección de caída de tensión (brownout) reinician la placa (§9.3).

## 5. Agregados que hay que pedirle a Synexia

| Componente | Cantidad (prototipo de 3 ADU) | Para qué |
| --- | --- | --- |
| ESP32 DevKit de 38 pines | 3 (1 por ADU) | Decisión 004. El kit trae uno |
| Hub USB alimentado y cables USB | 1 hub de 4 puertos, 3 cables | Un puerto serie por módulo hacia la Raspi |
| Resistencias de 10 kΩ | 6 pull-down por módulo (GPIO 25, 18, 19, 13, 16, 26) + 2 en la ADU 1 (23, 17) | Salidas inactivas al arrancar |
| Resistencias de 10 kΩ | 2 pull-up por módulo (GPIO 34, 35) + 2 en la ADU 1 (39, 36) | Entradas solo de entrada |
| 74AHCT125 | 1 por módulo | Portador IR y adaptador de nivel de los LED |
| Resistencias del emisor | 1 por ADU | Corriente del TSAL4400, a definir en banco |
| L298N (o medio puente equivalente) | 1 por ADU | Cada módulo maneja su propio motor |
| MOSFET para la cerradura y el pestillo (12 V) | 2 (solo ADU 1) | Equipo final; en el banco la cerradura sigue por relé |
| MOSFET para el solenoide (24 V) | 1 por ADU | Traba del casete |

**Recableado del kit (con todo desenchufado):**
1. Desconectar el MCP23017 (GPIO 21/22 y alimentación).
2. IN1/IN2 del L298N: de PB1/PB2 del MCP a GPIO 18 y 19.
3. Agregar los pull-up externos en GPIO 34 y 35, y los pull-down de la sección 5.
4. GPIO 27 sigue como receptor IR; el emisor se cablea a GPIO 13 cuando lleguen el TSAL y el TSSP.
