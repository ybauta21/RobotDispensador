# 001. Comunicación Raspi ↔ ESP32 por USB serie

**Estado:** aceptada

**Decisión:** cada ESP32 se conecta a la Raspi por USB. Mensajes JSON, uno por línea, a 115200 baudios.

**Motivo:** es lo más simple de cablear y depurar, y alimenta y permite flashear por el mismo cable. Si más adelante hace falta mayor distancia o muchas placas, se evalúa RS-485 manteniendo el mismo protocolo.
