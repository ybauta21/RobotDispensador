# 002. Lenguajes: C++ en el ESP32, Python + FastAPI en la Raspi

**Estado:** aceptada

**Decisión:**
- **ESP32:** C++ con el framework Arduino, compilado con VS Code + pioarduino (o Arduino IDE para pruebas rápidas).
- **Raspberry Pi:** Python 3.11+ con FastAPI (API), pyserial (USB serie) y pytest (tests).

**Motivo:**
- C++/Arduino tiene librerías probadas para el hardware de la placa (HX711, MCP23017, ArduinoJson) y tiempos predecibles para las protecciones de seguridad.
- Python es el estándar en Raspberry Pi, permite prototipar rápido, y FastAPI da una API documentada (OpenAPI) con validación de datos (pydantic).

**Alternativas consideradas:** MicroPython o .NET nanoFramework en el ESP32; .NET en la Raspi.
