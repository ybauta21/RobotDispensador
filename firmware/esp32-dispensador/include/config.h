#pragma once
// Pines y límites de seguridad. Completar con el pinout real de la placa.

#define SERIAL_BAUD        115200
#define FW_VERSION         "0.1.0"

// #define PIN_MOSFET_SOLENOIDE  ?
// #define PIN_L298N_IN1         ?
// #define PIN_L298N_IN2         ?
// #define PIN_L298N_ENA         ?
// #define PIN_HX711_DOUT        ?
// #define PIN_HX711_SCK         ?
// #define PIN_RELE_1            ?
// #define PIN_RELE_2            ?

#define SOLENOIDE_MAX_MS   1000   // tope de seguridad
#define MOTOR_TIMEOUT_MS   5000   // corta si no llega al final de carrera
