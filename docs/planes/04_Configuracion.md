# 04. Configuración persistente

## 1. Objetivo

Todos los parámetros de §10 configurables desde la Raspi, guardados en NVS, validados y conservados ante reinicios y actualizaciones de firmware. Ningún valor queda fijo en el código.

**Al terminar:** la consola lee y escribe la configuración, y cada plan siguiente toma sus tiempos y umbrales de acá.

## 2. Dependencias y referencias

- **Depende de:** 02
- **Hardware:** solo ESP32 por USB.
- **Referencias:**
  - Spec: §5 (`config.*`), §10, §11.1 (sobrevivir a la actualización)
  - Protocolo detallado: §2.2, §7, §8.6

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `config.leer` (todas, algunas `claves`, o por `adu`), `config.escribir{config, adu?}` |
| Motivos | `parametro_invalido` (con `clave` y `detalle`), `ocupado` (cuando haya movimiento, desde el plan 05) |
| Parámetros | La tabla completa de Prot. §7 + `protocolo_crc` (§8.6). Se cargan todos ahora aunque los usen planes posteriores |

## 4. Tareas

### Firmware: lógica (`argos_core/config`)
- [ ] Tabla de descriptores declarativa: clave, tipo (entero, decimal, booleano, enumerado), alcance (cajón o ADU), valor inicial, mínimo y máximo **absoluto**, unidad.
  - Una sola tabla genera la validación, los valores iniciales y la respuesta de `config.leer`.
- [ ] `config.escribir` es transaccional: se validan todas las claves y, si una falla, no se guarda ninguna.
  - Se rechaza `ttl_max_*` por encima del máximo absoluto.
- [ ] Parámetros por ADU: lista de 6, o `adu` + valor.
- [ ] Persistencia: espacio de nombres NVS `argos_cfg` con versión de esquema.
  - Al arrancar: si no hay nada, valores iniciales.
  - Si el esquema es más viejo, se migra conservando lo que existe y se agregan las claves nuevas con su valor inicial.
- [ ] Espacios separados: `argos_cal` (taras, escalas, mínimos IR) y `argos_cnt` (contadores), para que no se borren con la configuración.
- [ ] Al cambiar `cajon` o `protocolo_crc`, se aplican en caliente.

### Firmware: driver
- [ ] `AlmacenNvs` con `Preferences`. Agrupar las escrituras: una por `config.escribir`, no una por clave.

### Simulador
- [ ] `AlmacenArchivo`: JSON en el disco, por cajón, para que la configuración sobreviva a reiniciar el simulador.

### Raspi
- [ ] `modelos/config.py`: espejo de la tabla de parámetros (nombre, tipo, rango) para validar antes de enviar. Se genera del JSON Schema cuando exista.
- [ ] Consola:
  - `config` (lista todo, con el valor y su valor inicial; marca los distintos).
  - `config clave=valor ...`, `config adu=2 umbral_peso_cambio_g=2.5`.
  - `config exportar archivo.json` / `config importar archivo.json`.
- [ ] `config/`: configuración del controlador (carro, cajones, puertos) en YAML, separada de la del módulo.

## 5. Pruebas automáticas

**Firmware:**
- Cada clave con un valor válido, en el borde e inválido.
- Escritura con una clave mala → nada cambia.
- Migración de un esquema v1 a v2 conservando los valores.
- Lista por ADU de largo incorrecto → `parametro_invalido`.

**Raspi:** validación local de la tabla y conversión de tipos en la consola.

## 6. Validación manual

**Preparación:** ESP32 por USB y consola.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Borrar la NVS (`pio run -t erase` y regrabar) y después `config` | Todos los parámetros en el valor inicial de §10 (por ejemplo `motor_pwm_pct: [70,...]`, `vuelta_max_ms: 7000`) | | |
| 2 | `config vuelta_max_ms=8000` | `ok`. `config` lo muestra cambiado | | |
| 3 | Pulsar EN y repetir `config` | Sigue en 8000 | | |
| 4 | Cortar la alimentación USB 10 s y volver | Sigue en 8000 | | |
| 5 | `config vuelta_max_ms=999999` | `error` + `parametro_invalido`, con `clave` y el rango. El valor no cambió | | |
| 6 | `config vuelta_max_ms=6000 reversa_ms=99999` | `error` y **ninguno** cambia (transaccional) | | |
| 7 | `config adu=2 umbral_peso_cambio_g=2.5` | Solo cambia la ADU 2 | | |
| 8 | `config ttl_max_cerradura_s=60` | Rechazado: supera el máximo absoluto de 30 | | |
| 9 | `config cajon=3` y `ping` con la consola en `cajon` 1 | No responde. Con `cajon 3` en la consola, responde. Volver a 1 | | |
| 10 | `config protocolo_crc=true` y `crudo` sin CRC | No responde. Con CRC, sí. Volver a `false` | | |
| 11 | `config exportar cfg.json`, cambiar 3 valores, `config importar cfg.json` | Vuelven los valores exportados | | |
| 12 | Grabar de nuevo el **mismo** firmware sin borrar la NVS | La configuración se conserva (adelanto de la prueba 37) | | |
| 13 | Grabar un firmware con el esquema +1 y una clave nueva de prueba | Se conservan los valores viejos y la clave nueva aparece con su valor inicial | | |

**Registro:** `docs/planes/validaciones/04_<fecha>.md`.

## 7. Terminado cuando

Los 13 pasos pasan y la tabla de parámetros del firmware coincide 1 a 1 con Prot. §7.

## 8. Pendientes y riesgos

- Los rangos son propuesta (A10): validarlos con Synexia junto con el anexo del hito 1.
- La NVS tiene ciclos de escritura limitados. La configuración se escribe poco, pero los contadores (plan 18) se agrupan.
