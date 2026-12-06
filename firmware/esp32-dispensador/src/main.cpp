// Punto de entrada del firmware.
// setup(): inicializa drivers y serie.  loop(): lee comandos y los despacha.
#include <Arduino.h>
#include "config.h"

void setup() {
  Serial.begin(SERIAL_BAUD);
}

void loop() {
  // TODO: leer línea JSON -> protocolo/despachar -> drivers -> responder
}
