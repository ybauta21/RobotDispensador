# RobotDispensador: función de cada componente de la placa

Documento armado a partir de las fotos de esta carpeta. Las funciones salen de qué es cada componente y de cómo está cableado en las fotos. Lo que no se pudo confirmar está marcado como **(a confirmar)**.

Foto de referencia: `placa-completa-vista-general.jpeg`

---

## 1. Control

### ESP32 sobre placa de expansión con borneras
Fotos: `esp32-placa-expansion.jpeg`, `esp32-placa-expansion-2.jpeg`

Es el **controlador principal** de la placa. Lee los sensores, maneja los actuadores (motor, solenoide, relés) y ejecuta la lógica de despacho. Tiene WiFi y Bluetooth integrados, así que puede recibir órdenes de la Raspberry Pi por red o por serie (a confirmar). La placa de expansión le agrega borneras de tornillo para fijar los cables sin soldar.

### Expansor de entradas/salidas MCP23017
Foto: `expansor-io-mcp23017.jpeg`

Le **agrega 16 pines digitales** al ESP32 usando solo 2 cables (bus I2C). Se usa para leer entradas que no entran en los pines libres del ESP32. Por el recorrido de los cables, los finales de carrera parecen ir a este módulo (a confirmar).

---

## 2. Sensores

### Finales de carrera (4 microswitches con rueda)
Foto: `finales-de-carrera-microswitch.jpeg`

Detectan cuándo una parte móvil **llega a una posición límite**. Sirven para:
- hacer el *homing* (posición de inicio) al arrancar,
- confirmar que el mecanismo llegó a la posición de cada producto o compartimento,
- cortar el movimiento antes de que el mecanismo choque.

### Celda de carga (1 kg)
Foto: `celda-de-carga.jpeg`

Barra de aluminio con galgas extensiométricas que **mide peso**. En un dispensador se usa para confirmar que el producto efectivamente salió o cayó, o para pesar lo que se entrega.

### Amplificador HX711
Foto: `amplificador-hx711.jpeg`

La señal de la celda de carga es de milivoltios, muy chica para leerla directo. El HX711 **la amplifica y la convierte a digital** (24 bits), y el ESP32 la lee con 2 pines (datos y reloj).

### Sensores infrarrojos (2, cajas negras)
Sin foto propia: aparecen en `modulo-mosfet-doble.jpeg` y en la vista general.

Detectan **presencia o paso de un objeto** sin contacto. Probablemente confirman que el producto pasó por la salida o que hay algo en una posición (a confirmar).

---

## 3. Actuadores y potencia

### Solenoide JF-0530B (12 VDC, 300 mA, carrera de 10 mm, 5 N)
Foto: `solenoide-jf-0530b.jpeg`

Actuador lineal: al energizarse **mueve el vástago 10 mm** y el resorte lo devuelve al cortar la corriente. En el dispensador funciona como **empujador o traba** para liberar o empujar el producto.

### Módulo MOSFET doble
Foto: `modulo-mosfet-doble.jpeg`

**Interruptor electrónico de potencia**: con una señal de 3,3 V del ESP32 conmuta la corriente del solenoide (en la vista general, el cable del solenoide llega a este módulo). Hace falta porque el ESP32 no puede entregar 300 mA ni manejar 12/24 V.

### Driver de motor L298N + micro motorreductor N20
Foto: `driver-l298n-motorreductor-n20.jpeg`

- **N20:** motor de continua con caja reductora (gira lento y con fuerza). Mueve el mecanismo del dispensador.
- **L298N:** puente H que deja al ESP32 controlar el **sentido de giro** y la **velocidad (PWM)** del motor. Tiene capacidad para un segundo motor.

### Módulo de relé de 2 canales (SRD-05VDC, hasta 10 A)
Foto: `modulo-rele-2-canales.jpeg`

**Conmuta cargas on/off** con aislamiento eléctrico respecto del ESP32. Se puede configurar para activarse con nivel alto o bajo (jumper *high/low level trigger*). En las fotos no se ve qué carga controla cada canal (a confirmar).

---

## 4. Alimentación

### Fuente S-100-24 (220 VAC → 24 VDC, 4,2 A)
Foto: `fuente-24v-s-100-24.jpeg`

**Fuente principal**: convierte los 220 V de la red en 24 V de continua para toda la placa.

### Conversor DC-DC SC200 (12/24 V → 5 V, 3 A)
Foto: `conversor-dc-dc-12-24v-a-5v.jpeg`

**Baja los 24 V a 5 V** para la lógica: ESP32, relés, HX711, sensores y otros módulos.

### Protoboard
Foto: `protoboard.jpeg`

**Distribuye la alimentación y la masa** (rieles + y −) entre los módulos, y sirve de punto de unión para el cableado.

---

## Flujo general (cómo trabajan juntos)

1. La fuente da 24 V y el conversor genera 5 V para la lógica.
2. El ESP32 recibe la orden de despachar.
3. Mueve el motor N20 con el L298N hasta que el final de carrera correspondiente indica que llegó a la posición.
4. Activa el solenoide con el MOSFET para empujar o liberar el producto.
5. Confirma el despacho con la celda de carga (cambio de peso) y/o con los sensores infrarrojos.

## A verificar

- **Tensión del solenoide:** es de 12 V, pero la única fuente es de 24 V. Si lo alimenta directo con 24 V por el MOSFET se va a recalentar; convendría usar PWM al 50 % o un regulador de 12 V.
- **Tensión del motor N20:** casi todos son de 6 o 12 V. Hay que revisar con qué tensión llega al L298N.
