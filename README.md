# RobotDispensador

Una Raspberry Pi recibe comandos de alto nivel ("despachar producto X"), los traduce a acciones concretas y se las ordena a una o más placas ESP32 conectadas por USB serie.

```
Sistema externo ──(API)──> Raspberry Pi ──(USB serie, JSON)──> ESP32 ──> motores / solenoides / sensores
```

## Estructura

| Carpeta | Contenido |
|---|---|
| `docs/componentes/` | Fotos de la placa y funciones de cada componente |
| `docs/` | Arquitectura, hardware, pinout y decisiones de diseño |
| `docs/protocolo/` | **Contrato** Raspi ↔ ESP32: comandos, respuestas y errores |
| `firmware/esp32-dispensador/` | Firmware del ESP32 (VS Code + pioarduino / Arduino) |
| `raspi/` | Aplicación de la Raspberry Pi (Python): API, orquestador, comunicación con placas y simulador |
| `deploy/` | Instalación en la Raspi: servicio systemd y binarios de firmware versionados |
| `scripts/` | Utilidades: instalar esptool, flashear placas, listar puertos, etc. |

## Regla principal

El ESP32 ejecuta acciones simples y se protege a sí mismo. La lógica de negocio vive en la Raspi. Lo único que comparten es `docs/protocolo/`.
