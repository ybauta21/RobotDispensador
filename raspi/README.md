# Aplicación de la Raspberry Pi

```
src/dispensador/
  api/          Recibe las peticiones de alto nivel (HTTP/REST u otra interfaz)
  orquestador/  Traduce cada comando de alto nivel a una secuencia de pasos y la ejecuta
  placas/       Comunicación con los ESP32 (uno por ADU): transporte, NDJSON+CRC, cliente, eventos, supervisor
  registro/     Registro local inmutable de órdenes y eventos (SQLite + hash encadenado)
  modelos/      Tipos pydantic de órdenes, respuestas y eventos
  config/       Configuración del carro: cajones y módulos por ADU (YAML)
  consola/      Consola de pruebas: python -m dispensador.consola
tests/          Tests (pytest)
```

El simulador del módulo es el firmware compilado para PC (`firmware/esp32-dispensador`, entorno `sim`); ver `docs/planes/01_Base_Entorno.md`.

## Consola de pruebas (plan 02)

```
python -m dispensador.consola --tcp localhost:7011 --tcp localhost:7012 --tcp localhost:7013 --log val02.jsonl
python -m dispensador.consola --serie COM5
```

Un `--serie` o `--tcp` por módulo (un ESP32 por ADU). Al conectar hace `ping` a cada uno y lo nombra `cajon.adu`. `ayuda` lista los comandos: `ping`, `<cmd> k=v`, `crudo`, `crc on|off`, `repetir`, `ping auto`, `modulos`, `usar`.
