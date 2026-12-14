# Argos: cableado actual del kit

Relevado el 8/12/2026 a partir de fotos, sin medir. **Seguro** = se lee en la foto. **Probable** = deducido siguiendo el cable; confirmar con continuidad. CONFIDENCIAL.

## ESP32

| Pin | Cable | Va a | Certeza |
| --- | --- | --- | --- |
| 3V3 | Rojo | VCC del MCP23017 | Seguro |
| GND | Negro | GND del MCP23017 | Seguro |
| GPIO 21 | Amarillo | SDA del MCP23017 | Confirmado por foto |
| GPIO 22 | Verde | SCL del MCP23017 | Confirmado por foto |
| GPIO 23 | Azul | IN1 del relé | Confirmado por Yunior, con foto |
| GPIO 25 | Gris | ENA (PWM) del L298N | Confirmado por Yunior y por foto |
| GPIO 27 | Blanco | Señal del receptor IR | Confirmado por Yunior, con foto |
| GPIO 32 | Verde | DT del HX711 (cable naranja) | Llega al HX711: confirmado por Yunior. Que sea DT, probable |
| GPIO 33 | Violeta | SCK del HX711 (cable marrón) | Llega al HX711: confirmado por Yunior. Que sea SCK, probable |

Los pines 3V3, GND, 23, 25, 27, 32, 33, 21 y 22 tienen la etiqueta tapada por el conector: se identifican por su posición entre las etiquetas vecinas. El pin 5V está libre: el ESP32 se alimenta solo por USB.

## MCP23017

| Pin | Cable | Va a | Certeza |
| --- | --- | --- | --- |
| PA0, PA1, PA2, PA3 | Azul, naranja, gris claro, verde | Los 4 microswitches | Probable. Falta saber cuál es cuál |
| PB0 | Gris | Señal del MOSFET | Probable |
| PB1 | Naranja | L298N, IN1 o IN2 | Probable |
| PB2 | Violeta | L298N, IN1 o IN2 | Probable |
| VCC | Rojo | VCC del HX711 (3,3 V) | Probable |
| GND | Blanco y marrón | Masa común | Probable |

Los dos pines libres de su conector lateral serían las interrupciones. No se ve un pin RESET.

## Potencia

| Elemento | Estado en las fotos |
| --- | --- |
| L298N, alimentación | **Posible error grave.** Los dos cables turquesa vienen de la salida de 24 V de la fuente: comparten tornillo con el rojo y el negro del conversor. En el L298N están en el tornillo del medio (GND) y en el que está junto a ENA, que en este módulo suele ser **+5V**. El tornillo de +12V parece vacío. La placa no tiene etiquetas de ese lado; la posición de los cables está confirmada por foto. El kit se recibió cableado así y se enchufó al menos una vez. Reemplazar el módulo. No enchufar |
| Fuente, 220 V | Solo se ven dos cables, azul y marrón. **Falta la tierra** |
| L298N, jumper de 5 V | **Puesto.** No debe estarlo con 24 V |
| Solenoide | Conectado a la salida del MOSFET. La entrada de potencia del MOSFET está **vacía**: no recibe tensión |
| Relé, contactos | Sin nada conectado |
| Relé, canal 1 (el usado) | **Jumper en Low:** se activa con nivel bajo. Debe ir en High |
| Relé, canal 2 | Jumper en High |

## Protoboard

Leído de las fotos `protoboard*.jpeg` y `protoboard-lado-*.jpg`. Las filas largas de los costados (+ y −) están vacías. En el medio, los agujeros se unen de a cinco por línea numerada: A a E por un lado, F a J por el otro. Los números de línea son aproximados.

| Grupo | Línea | Cables | Qué es |
| --- | --- | --- | --- |
| 1 | Última, junto al 60 (F a J) | F: amarillo grueso del conversor. G: los 2 rojos de los sensores IR. J: verde, + del relé | 5 V |
| 2 | Dos líneas más adentro (F a J) | F: negro grueso del conversor. G: los 2 negros de los sensores IR | Masa del conversor |
| 3 | Tres líneas más adentro que el grupo 2 (F a J) | Gris (balanza), negro largo, azul (MOSFET), amarillo (− del relé) | Masa del ESP32 |
| 4 | Otro extremo, cerca del 0 (A a E) | 3 negros y 1 blanco, hacia el expansor y los microswitches; azul corto | Masa del ESP32 |
| 5 | Unas líneas más adentro (A a E) | Azul corto (une con el grupo 4) y negro largo (une con el grupo 3) | Masa del ESP32 |

**Posible cable faltante:** no se ve ninguna unión entre el grupo 2 (masa del conversor) y el grupo 3 (masa del ESP32). El L298N tampoco tiene un cable de masa hacia el ESP32. Si es así:

- el relé no puede activarse, porque recibe 5 V pero no tiene retorno;
- la señal del sensor IR y las órdenes al motor no tienen referencia común.

**Confirmar con el tester, todo desenchufado:** continuidad entre el tornillo − del relé (cable amarillo) y el tornillo V− de la fuente. Si no pita, falta la unión. No agregar el cable hasta resolver la conexión del L298N.

## Comparación con la especificación v1.5

Actualizado el 11/12/2026 contra la spec de firmware v1.5 y `Argos_Mapa_Pines_v0.2.md`.

| Requisito de §3.4 (v1.5) | ¿Cumple el kit? |
| --- | --- |
| DT, SCK y PWM directo al ESP32 | Sí |
| Portador de 38 kHz directo al ESP32 | **No.** GPIO 27 está cableado como entrada del receptor IR. En el mapa v0.2 pasa a ser el portador, y los receptores van al expansor |
| INT de los MCP23017 directa al ESP32 | **No:** las INT del expansor no están cableadas (van a GPIO 5) |
| Datos LED (puerto y frente) directo al ESP32 | No hay tiras en el kit todavía |
| Motor, MOSFET y microswitches por el expansor | Sí |
| Cerradura por expansor (MOSFET) | **No:** hoy va por relé en GPIO 23. Para el banco se puede dejar así; el mapa v0.2 usa GPIO 23 para el LED del frente |
| Sin actuadores en GPIO 0, 2, 5, 12 y 15 | Sí (GPIO 5 se sumó a la lista en la v1.5) |
| Todo inactivo en el arranque | No: relé en Low, sin pull-down visibles y sin RESET en el expansor |

**Sensores del kit a verificar contra la v1.5**
- **Sensores IR (2):** confirmar el modelo. La v1.5 pide un emisor TSAL4400 y un receptor TSSP4038 o TSSP58038 (barrera de paso a 38 kHz). Si son TCRT5000 u otros reflectivos, ya no sirven: se reemplazan por los de §11.2.
- **Microswitches (4):**
  - El de "casete presente" se reemplaza por un sensor Hall DRV5032AJ con imán.
  - Se suma el de "pasó el tope" (KW12, por el contacto NC).
  - Quedan: tambor, cajón cerrado y pasó el tope.
- **Motor:** la v1.5 especifica un N20 de 400 rpm con sinfín y corona 20:1. Confirmar cuál trae el kit.

**Conclusión (v1.5):**
- Los cables de I2C, DT, SCK y PWM se mantienen.
- GPIO 27 se recablea al portador cuando lleguen el TSAL y el TSSP. La INT del MCP va a GPIO 5.
- El orden del expansor en el banco puede seguir siendo el de esta tabla hasta pasar al de `Argos_Mapa_Pines_v0.2.md`.
