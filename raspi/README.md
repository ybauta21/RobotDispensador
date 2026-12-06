# Aplicación de la Raspberry Pi

```
src/dispensador/
  api/          Recibe las peticiones de alto nivel (HTTP/REST u otra interfaz)
  orquestador/  Traduce cada comando de alto nivel a una secuencia de pasos y la ejecuta
  placas/       Comunicación con los ESP32: puerto serie, cliente del protocolo, registro de placas
  modelos/      Tipos y estructuras: comandos, respuestas, estado de cada placa
  config/       Configuración: qué placa está en qué puerto, mapeo producto → posición
tests/          Tests (pytest)
sim/            Simulador de ESP32 que responde al protocolo, para probar sin hardware
```
