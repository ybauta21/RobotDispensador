# RobotDispensador — Argos, módulo de cajón

Firmware del **módulo de electrónica del cajón** de Argos (Synexia), un carro dispensador seguro de medicación hospitalaria. Hay un controlador por carro, una Raspberry Pi con pantalla táctil, que corre la aplicación y ordena a un módulo ESP32 por cajón. Cada módulo maneja hasta 6 ADU: motor del tambor, barrera IR del puerto, balanza, traba del casete, luces, cerradura y tope del cajón.

```
Backend/portal (nube) ⇄ Raspberry Pi (app) ──USB serie, JSON por línea──> ESP32 por cajón ──> ADU (motor, sensores, balanza, luces)
```

La especificación vigente es **firmware v1.5** + **funcional de software v2.3** (en `docs/componentes/`). El resumen del sistema está en `CLAUDE.md`.

## Estructura

| Carpeta | Contenido |
|---|---|
| `docs/componentes/` | Specs del cliente (`.docx` + `.md`) y documentos de trabajo `Argos_*` (plan, protocolo detallado, diseño, mapa de pines, kit) |
| `docs/protocolo/` | **Contrato** controlador ↔ módulo: órdenes, eventos, motivos y ejemplos |
| `docs/decisiones/` | Registro de decisiones de diseño |
| `firmware/esp32-dispensador/` | Firmware del ESP32 (VS Code + pioarduino / PlatformIO). El simulador para PC del hito 1 se compila desde la misma lógica (propuesta) |
| `raspi/` | Aplicación de la Raspberry Pi (Python + FastAPI), hoy un esqueleto. La app la gobierna la spec de software v2.3 |
| `deploy/` | Instalación en la Raspi: servicio systemd y binarios de firmware versionados |
| `scripts/` | Utilidades: esptool, flasheo, puertos |

## Regla principal

El firmware no conoce drogas, pacientes, usuarios ni permisos: solo posiciones físicas, gramos y tiempos. Ejecuta órdenes simples, se protege a sí mismo y **lo entregado lo confirman los sensores** (microswitch del tambor + barrera del puerto), nunca el motor ni la orden. La lógica clínica vive en el controlador. Lo único que comparten es `docs/protocolo/`.
