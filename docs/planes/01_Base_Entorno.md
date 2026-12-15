# 01. Base del proyecto y entorno

## 1. Objetivo

Esqueleto de código y herramientas para que todos los planes siguientes solo agreguen funcionalidad.

**Al terminar:**
- El firmware compila para la placa y para PC.
- Las pruebas corren en la PC.
- El simulador arranca.
- La Raspi tiene la estructura de paquetes y la consola arranca.

## 2. Dependencias y referencias

- **Depende de:** –
- **Hardware:** ESP32 DevKit por USB, PC con Windows (VS Code + pioarduino), Raspi con `/opt/dispensador`.
- **Requisito previo en la PC:** los entornos `native` y `sim` compilan con gcc/g++ del sistema, que hoy **no está instalado**. Opciones: MinGW-w64 (por ejemplo con MSYS2, `pacman -S mingw-w64-ucrt-x86_64-gcc`, y su `bin` en el PATH) o compilar `native`/`sim` desde WSL. **Elegido: MSYS2 UCRT64 (g++ 16.2.0)**, registro del 13/12/2026.
- **Referencias:** `Argos_Diseno_Firmware_v0.2` §1 y §6, plan general §2, decisión 002.

## 3. Alcance de protocolo

Ninguno: solo infraestructura.

## 4. Tareas

### Firmware
- [x] `platformio.ini` con tres entornos:
  - `esp32dev`: placa, con `-DARGOS_HAL_ESP32`.
  - `native`: pruebas con Unity.
  - `sim`: ejecutable del simulador, `build_src_filter` hacia `sim/`.
- [x] Estructura `lib/argos_core/`, `lib/hal/`, `src/hal_esp32/`, `sim/`, `test/`. El HAL virtual quedó en `lib/hal_virtual/` (y no en `sim/hal_virtual/`) porque lo usan también las pruebas `native`; `sim/` tiene el ejecutable y el transporte TCP.
- [x] Interfaces HAL iniciales: `Reloj` (`ms()`), `Transporte` (leer bytes disponibles, escribir), `Almacen` (NVS clave-valor), `Sistema` (causa del último reinicio y `reiniciar()`; en el ESP32 envuelve `esp_reset_reason()`, así `argos_core` no depende del SDK).
  - En ESP32: `millis()`, `Serial` y `Preferences`.
  - Virtuales: reloj controlable, TCP o stdin/stdout y archivo JSON.
- [x] `main.cpp`: inicializa el HAL y llama a `argos::Nucleo::tick()` en `loop()`, sin bloquear.
- [x] Deshabilitar WiFi y BT (§9.10): no se inicializan, y `esp_wifi_stop`/`esp_bt_controller_disable` por las dudas.
- [x] Watchdog de tareas activo (1 s) y brownout habilitado (§9.3).
- [x] `include/version.h` con versión de firmware y del protocolo, y fecha de compilación generada.
- [x] Mantener una librería HX711 estándar en `lib_deps` (con un HX711 por módulo sirve, decisión 004). Quitar Adafruit MCP23017. Agregar Adafruit NeoPixel cuando se necesite (plan 12).

### Simulador
- [x] `sim/main_sim.cpp`: argumentos `--tcp <puerto>`, `--cajon <n>`, `--adu <n>`, `--rol-cajon` y `--estado <archivo NVS>`. Un proceso por módulo (por ADU, decisión 004).
- [x] Lanzador `scripts/sim_cajon.py` (fuera de `firmware/`: es una herramienta de la PC): arranca los módulos de un cajón, por ejemplo 3 ADU en los puertos 7011 a 7013, con `--rol-cajon` en la ADU 1.
- [x] Imprime en stderr "simulador listo en puerto X" y se queda esperando una conexión.
- [x] Capa mínima de sockets en `sim/hal_virtual/` que compile con Winsock (Windows, `-lws2_32`) y con POSIX (WSL/Linux): `#ifdef _WIN32` solo en ese archivo.

### Raspi
- [x] Estructura de paquetes del plan general §2: `placas/`, `registro/`, `modelos/`, `config/`, `consola/`, `api/`.
- [x] Eliminar `raspi/sim/` (el simulador es C++).
- [x] `consola/__main__.py`: arranca, muestra la versión y sale con `salir`. La conexión real llega en el plan 02.
- [x] `config/ejemplo.yaml`: carro con N cajones y, por cajón, un módulo por ADU con `serie: /dev/serial/by-id/...` o `tcp: localhost:7011` (decisión 004).
- [x] Dependencias: `pyserial`, `pydantic`, `pyyaml`, `fastapi` y `uvicorn` (ya están); `prompt_toolkit` para la consola.

### Scripts
- [x] `scripts/sim.bat` / `sim.sh`: compila y lanza el simulador.
- [x] `scripts/flash.bat`: `pio run -e esp32dev -t upload --upload-port COMx`.
- [x] `scripts/test.bat`: `pio test -e native` + `pytest`.

## 5. Pruebas automáticas

- `pio test -e native`: una prueba trivial del reloj virtual y del almacén virtual.
- `pytest`: `test_health` (existente) + importación de todos los paquetes.

## 6. Validación manual

**Preparación:** solo el ESP32 conectado por USB a la PC. Nada más conectado a la placa.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | `pio run -e esp32dev` | Compila sin errores ni advertencias nuevas | | |
| 2 | `scripts\flash.bat COMx` | Graba y la placa reinicia | | |
| 3 | Abrir el monitor serie a 115200 | Solo aparece el texto del ROM de arranque; ningún texto propio del firmware | | |
| 4 | Dejar la placa 5 minutos | No se reinicia (el watchdog no salta) | | |
| 5 | `pio test -e native` | Todas las pruebas pasan | | |
| 6 | `scripts\sim.bat` | El simulador informa "listo en puerto 7001" | | |
| 7 | `python -m dispensador.consola` en la PC | Muestra la versión y sale con `salir` | | |
| 8 | En la Raspi: `pytest` en `/opt/dispensador` | Pasa | | |
| 9 | Escaneo WiFi desde el celular con la placa encendida | No aparece ninguna red del ESP32 | | |

**Registro:** `docs/planes/validaciones/01_<fecha>.md`.

## 7. Terminado cuando

Los 9 pasos pasan y la estructura queda commiteada.

## 8. Riesgos

- La placa del kit puede ser una variante con otro chip USB (CP2102 o CH340). Anotar cuál es y si reinicia al abrir el puerto (lo usa el plan 02).
