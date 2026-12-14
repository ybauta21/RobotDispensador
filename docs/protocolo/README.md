# Protocolo controlador (Raspi) ↔ módulo de cajón (ESP32)

Contrato entre los dos programas. **Cualquier cambio se hace acá primero**, y después en el firmware, el simulador y la Raspi.

## Fuentes

| Documento | Qué define |
| --- | --- |
| `docs/componentes/Argos_Especificacion_Firmware_Modulo_Cajon_v1.5` §4, §5, §6 y §10 | Especificación del cliente: medio, órdenes, eventos, parámetros y reglas |
| `docs/componentes/Argos_Protocolo_Detallado_v0.2.md` | **Formato JSON exacto** propuesto (base del anexo del hito 1): campos, motivos, tabla de aceptación y nombres de parámetros |

El borrador anterior (`id`/`cmd`/`status`, con `motor_to`, `solenoid` y `read_weight`) quedó **obsoleto** con la spec v1.5.

## Resumen

- USB serie 115200 8N1 (después RS-485), un JSON por línea en UTF-8.
- **MVP: un ESP32 por ADU (decisión 004).** Cada módulo es un USB propio, con dirección (`cajon`, `adu`) en NVS; el de la ADU 1 atiende además las órdenes `cajon.*` (`rol_cajon`). Detalle en `Argos_Protocolo_Detallado_v0.2`, revisión del 13/12/2026.
- Toda orden lleva `op` (único, lo genera el controlador), `cmd` y `cajon`. Las respuestas repiten `op` y suman `cajon` y `adu`, y `estado` es `aceptada`, `ok`, `parcial` o `error` (con `motivo`).
- Órdenes largas (`adu.entregar`, `adu.vaciar`, `adu.reposo`): `aceptada` inmediata, después eventos y un resultado final con el mismo `op`.
- Los eventos llevan `seq`, `t_ms` y (`arranque_id` en el arranque). Se guardan en una cola de ≥ 256 hasta `eventos.ack`, y se recuperan con `eventos.pendientes`.
- `ping` cada 2 s. Sin órdenes válidas durante 6 s, el módulo pasa a estado seguro.

Ver ejemplos en `ejemplos/`.
