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

### Eventos y registro local (plan 03)

Los eventos se guardan en un registro inmutable (`--registro`, por defecto `registro.sqlite`; `--carro` da el nombre del carro). Al conectar, la consola pide `eventos.pendientes`; detecta huecos y duplicados y confirma con `eventos.ack` cada 1 s o cada 10 eventos.

- `ack on|off`: confirmar o no (off: los eventos se acumulan en el módulo).
- `pendientes`: pide el reenvío de lo no confirmado.
- `registro ultimos [n]` y `registro verificar` (recalcula la cadena de hash).
- `sim <orden>`: canal de control del simulador (`falla.desconexion seg=10`, `prueba n=5`, `prueba.auto ms=500|off`).

El registro rechaza UPDATE y DELETE por triggers. Si alguien los saca y cambia un asiento, `registro verificar` informa el primer asiento roto. Borrar el último asiento no se detecta con la cadena sola: eso queda para la sincronización con el backend.
