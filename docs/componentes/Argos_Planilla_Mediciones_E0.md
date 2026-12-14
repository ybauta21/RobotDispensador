# Argos: planilla de mediciones del kit (E0)

Para completar con el tester antes de conectar actuadores. CONFIDENCIAL.

## Antes de empezar

- **La fuente tiene 220 V en sus borneras.** Desenchufá antes de tocar cualquier cable, esperá un minuto y cubrí las borneras. Si no tenés experiencia con 220 V, pedile a un electricista que revise esa conexión.
- Verificá que la fuente tenga la tierra conectada.
- Cambios de cables siempre con todo desenchufado. Enchufado, solo se mide del lado de baja tensión.
- Si algo se calienta, huele o hace ruido, desenchufá.

## 1. Relevamiento, con todo desenchufado

Anotar a dónde va hoy cada cable. Sin esto no se puede comparar con el mapa propuesto.

| Cable | Va a | Anotar |
| --- | --- | --- |
| HX711: VCC / DT / SCK | Debe ser 3,3 V en VCC | |
| MCP23017: VCC / SDA / SCL | Debe ser 3,3 V en VCC | |
| MCP23017: ¿tiene pin RESET? ¿Qué dirección marca? | | |
| L298N: alimentación del motor | ¿24 V o 12 V? | |
| L298N: IN1 / IN2 / ENA | | |
| L298N: jumper de 5 V | En la foto está puesto: quitarlo | |
| MOSFET: señal y alimentación | | |
| Relé: señal y posición del jumper | Debe ser High. En la foto, el canal 1 está en Low | |
| Sensores IR: rojo / negro / blanco | | |
| Microswitches (4) | | |

**Jumper de 5 V del L298N:** si el módulo recibe más de 12 V, ese jumper debe estar quitado y los 5 V deben venir de afuera. Con 24 V y el jumper puesto se puede quemar su regulador. **En las fotos parece estar así: jumper puesto y cables que van hacia la fuente de 24 V. No vuelvas a enchufar el kit sin revisar esto.** Como ya estuvo enchufado, mirá si el módulo tiene marcas de calor.

## 2. Desconectar

- [ ] Solenoide
- [ ] Alimentación del L298N
- [ ] Motor
- [ ] Cable USB del ESP32
- [ ] Alimentación de 5 V del ESP32
- [ ] VCC del HX711, del MCP23017 y de los sensores IR

## 3. Resistencias, con todo desenchufado

| Medición | Esperado | Medido |
| --- | --- | --- |
| Bobina del solenoide | Unos 42 Ω si es el de 24 V y 0,57 A que pide la spec v1.5. Unos 40 Ω si es el de 12 V y 300 mA | |
| Entre + y − de la salida de 24 V | Sin cortocircuito | |
| Entre + y − de la salida de 5 V | Sin cortocircuito | |

## 4. Tensiones, con la fuente enchufada

| Medición | Esperado | Medido |
| --- | --- | --- |
| Salida de la fuente | 24 V (± 0,5) | |
| Salida del conversor SC200 | 5 V (± 0,25) | |
| Cable que alimentaba el L298N (suelto y aislado) | 12 V. Si da 24 V, no reconectar | |
| Salida de 12 V, si existe | 12 V | |

## 5. ESP32 solo por USB, con la fuente desenchufada

| Medición | Esperado | Medido |
| --- | --- | --- |
| Pin 3V3 | 3,3 V (± 0,1) | |
| Pin 5V | Entre 4,5 y 5 V | |

**USB y 5 V externos a la vez:** algunas placas unen las dos alimentaciones sin protección. No conectar ambas hasta confirmar que la placa tiene un diodo entre USB y el pin 5V.

## 6. Resultado

| Pregunta | Respuesta |
| --- | --- |
| ¿El solenoide es de 24 V (spec v1.5) o de 12 V? | |
| ¿Hay 12 V disponibles para el motor, la cerradura y el pestillo? | |
| ¿El MCP23017 tiene RESET accesible? ¿Y los pines INTA/INTB? | |
| ¿Qué modelo son los sensores IR del kit? (v1.5: TSAL4400 + TSSP4038/58038) | |
| ¿Qué motor trae? (v1.5: N20 de 400 rpm con sinfín 20:1) | |
| ¿Qué falta del kit según la §11.2 de la v1.5? (Hall DRV5032 con imán, TSAL/TSSP, 2 tiras SK6812, cerradura 12 V, pestillo 12 V Adafruit 1512, conversor a 12 V) | |
