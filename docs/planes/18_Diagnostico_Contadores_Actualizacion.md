# 18. Diagnóstico, contadores y actualización de firmware

## 1. Objetivo

Cerrar los entregables transversales de §11.1 y el hito 2:
- `modulo.diagnostico` sin mover nada;
- contadores por ADU en NVS;
- actualización del firmware desde la Raspi conservando la configuración y las calibraciones;
- documentación de grabación y calibración;
- tabla de pines final.

**Al terminar:** el hito 2 queda listo para entregar.

## 2. Dependencias y referencias

- **Depende de:** 05 a 17 (el diagnóstico crece con cada componente; se puede ir completando)
- **Hardware:** Raspi + módulo por USB + una ADU.
- **Referencias:**
  - Spec: §5 (`modulo.diagnostico`), §11.1 (entregables), §11.3 prueba 37
  - Spec de software: §13.2, §13.3
  - Prueba de aceptación 37

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `modulo.diagnostico` |
| Respuesta | Por ADU: `hx711`, `barrera` (los 3 pasos), `microswitch`, `hall`, `contadores{vueltas, vueltas_vacias, atascos, liberaciones}`. Además: `cajon_cerrado` y `paso_tope` (`null` sin `rol_cajon`), `lineas_descartadas`. Sin `i2c` ni `expansores` (decisión 004) |

## 4. Tareas

### Firmware
- [ ] `modulo.diagnostico`: recorre cada componente **sin mover actuadores**. Se atiende siempre (Prot. §3). Durante un movimiento, la barrera de la ADU que entrega informa su última autoprueba en lugar de repetirla, para no interferir con la detección del puerto *(propuesta)*.
- [ ] Contadores en `argos_cnt`, escritos cada 50 vueltas y al entrar en estado seguro (§11.1). En RAM entre escrituras.
- [ ] Particiones: `nvs` separada de `app`. La actualización graba solo la aplicación (`0x10000`) y no toca la NVS.
- [ ] Verificar que la versión de entrega no compile `-DARGOS_PRUEBAS`.
- [ ] Documento `firmware/esp32-dispensador/README.md`:
  - entorno;
  - cómo compilar, grabar y actualizar;
  - cómo calibrar las balanzas y la barrera;
  - tabla de pines final (mapa v0.3 confirmado) y circuitos de interfaz.

### Raspi
- [ ] `scripts/actualizar_firmware.sh <cajon> <adu|todas> <binario>` (y su equivalente en `placas/`). Con un ESP32 por ADU (decisión 004) se actualiza módulo por módulo, de a uno, y el de la ADU 1 (`rol_cajon`) al final:
  1. verificar que no haya operación en curso (`estado`);
  2. `modulo.seguro`;
  3. cerrar el puerto en la app;
  4. `esptool.py --chip esp32 --port /dev/ttyUSBx --baud 460800 write_flash 0x10000 firmware.bin`;
  5. reabrir;
  6. esperar `modulo.arranque`;
  7. verificar la versión con `ping`;
  8. `estado`.
- [ ] Binarios versionados en `deploy/firmware-releases/` con su hash SHA-256 verificado antes de grabar.
- [ ] Consola: `diagnostico` (tabla por componente, en verde o rojo), `actualizar archivo.bin`.
- [ ] Endpoint API `GET /modulos` (estado, versión, `arranque_id`, eventos sin confirmar) para la pantalla de diagnóstico de la app (sw §13.2).

## 5. Pruebas automáticas

**Firmware:** el diagnóstico con fallas inyectadas en el HAL virtual devuelve el componente correcto en error. Los contadores persisten según el umbral de escritura.

**Raspi:** el script de actualización en modo simulado (sin esptool) respeta el orden de los pasos.

## 6. Validación manual

**Preparación:** módulo conectado a la Raspi por USB, ADU con calibraciones hechas (balanza y barrera) y configuración distinta de la de fábrica.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | `diagnostico` con todo bien | Todos los componentes OK y los contadores con valores | | |
| 2 | Desconectar el HX711 y `diagnostico` | `hx711: error` en esa ADU; el resto OK; nada se movió | | |
| 3 | Desconectar el emisor IR y `diagnostico` | La barrera falla en el paso correspondiente | | |
| 4 | Durante `entregar`: `diagnostico` | Responde sin interrumpir la entrega. La barrera de la ADU que entrega muestra su última autoprueba; la entrega termina normalmente | | |
| 5 | Hacer 60 vueltas, pulsar EN y `diagnostico` | `vueltas` ≥ 50 (último guardado) | | |
| 6 | `modulo.seguro` y `diagnostico` | Los contadores se guardaron al entrar en el estado seguro | | |
| 7 | Anotar `config`, la tara/escala (`peso` con el patrón) y el nivel IR | Línea de base | | |
| 8 | Prueba 37: `actualizar firmware_nuevo.bin` desde la Raspi con el cajón cerrado | La versión nueva aparece en `ping`. La configuración, la tara, las calibraciones y los contadores se conservan (comparar con el 7) | | |
| 9 | Grabar un binario con el hash alterado | Rechazado antes de grabar | | |
| 10 | Intentar actualizar con una operación en curso | El script se niega | | |
| 11 | Seguir el `README.md` del firmware en una PC limpia (otra persona, si es posible) | Compila, graba y calibra solo con las instrucciones | | |
| 12 | `GET /modulos` en la Raspi | JSON con el estado de cada módulo | | |

**Registro:** `docs/planes/validaciones/18_<fecha>.md`.

## 7. Terminado cuando

Los 12 pasos pasan y la prueba 37 queda aprobada. El paquete del hito 2 incluye:
- firmware en banco;
- tabla de pines;
- circuitos de interfaz;
- instrucciones de grabación y calibración.

## 8. Pendientes y riesgos

- Si el reinicio por DTR/RTS del plan 02 molesta a esptool (lo necesita para entrar en el modo de grabación): la actualización sí usa DTR/RTS; la app no. Confirmar que funciona desde la Raspi sin tocar el botón BOOT.
- Seguridad de producción (§12.13: arranque seguro, cifrado de la flash, firma): fuera de esta etapa.
