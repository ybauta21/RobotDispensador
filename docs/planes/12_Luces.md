# 12. Luces del puerto y del frente

## 1. Objetivo

Manejar las tiras SK6812 RGBW:
- la luz de cada puerto: color de la familia, fija o titilando;
- la luz oculta del frente del cajón, que indica cuál abrir.

**Al terminar:** la Raspi enciende cualquier luz con color, modo y período. La luz automática durante una entrega se completa en el plan 15.

## 2. Dependencias y referencias

- **Depende de:** 04
- **Hardware (por llegar):**
  - 2 tiras SK6812 RGBW: una de 6 LED (puerto) y otra para el frente (10 LED por defecto).
  - Fuente de 5 V con capacidad suficiente.
  - Opcional: 74AHCT125 como adaptador de nivel.
- **Referencias:**
  - Spec: §3.1, §3.2, §5 (`adu.led`, `cajon.led`), §7.1 (luz en la entrega), §7.5, §10
  - Protocolo detallado: §2.5
  - Prueba de aceptación 11

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.led{adu, color:[r,g,b,w], modo:"fijo"|"parpadeo"|"apagado", periodo_ms}`, `cajon.led{color, modo, periodo_ms}` |
| Motivos | `parametro_invalido` (color fuera de 0–255, modo desconocido) |
| Parámetros | `led_puerto` (ADU), `led_frente`, `parpadeo_puerto_ms` |

## 4. Tareas

### Firmware: lógica (`argos_core/luces`)
- [ ] Estado por luz: color, modo, período y fase. El ciclo principal calcula encendido o apagado con el reloj; no hay temporizadores bloqueantes.
- [ ] La luz del puerto tiene dueño: `controlador` (por `adu.led`) o `entrega` (durante `adu.entregar` con `color`). Mientras el dueño sea `entrega`, `adu.led` se rechaza con `ocupado` *(propuesta)*.
- [ ] Al apagar todo (estado seguro), las luces **no** se apagan: no son actuadores *(propuesta, confirmar con Synexia)*.
- [ ] Límite de brillo total, configurable, para no exceder la fuente de 5 V *(propuesta, B10)*.

### Firmware: driver (`LucesNeoPixel`)
- [ ] Adafruit NeoPixel (RGBW, `NEO_GRBW + NEO_KHZ800`) o el driver RMT de ESP-IDF. Una instancia por línea: GPIO 4 (puerto) y, con `rol_cajon`, GPIO 22 (frente). Sin el rol, `cajon.led` → `no_soportada`.
- [ ] Refrescar **solo cuando cambia** algo (cada flanco de parpadeo), para no cargar el RMT ni generar ruido.

### Simulador
- [ ] Luces virtuales: `sim luces` muestra el estado (color, modo) de cada una.

### Raspi
- [ ] Tabla de colores AS/NZS 4375 por familia en la configuración del controlador (la usa la app; acá, la consola).
- [ ] Consola:
  - `luz adu=1 color=amarillo modo=parpadeo periodo=500` (nombre de familia o `[r,g,b,w]`);
  - `luz_cajon color=azul modo=parpadeo`;
  - `luz apagar todo`.

## 5. Pruebas automáticas

**Firmware:**
- Fase de parpadeo con el reloj virtual.
- Validación de color y modo.
- Dueño de la luz: `adu.led` rechazado durante una entrega con color.

## 6. Validación manual

**Preparación:**
- Tira del puerto en GPIO 4, tira del frente en GPIO 22 (módulo con `rol_cajon`).
- 5 V de la fuente, con **masa común con el ESP32**.
- Primero sin adaptador de nivel.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Encender el sistema | Las tiras quedan apagadas (sin colores al azar) | | |
| 2 | `luz adu=1 color=[255,0,0,0] modo=fijo` | Los 6 LED en rojo | | |
| 3 | Repetir con verde, azul, blanco (`[0,0,0,255]`) y amarillo de la familia | Color correcto; el blanco usa el canal W | | |
| 4 | `luz adu=1 color=verde modo=parpadeo periodo=1000` | Titila lento (1 s) | | |
| 5 | `periodo=250` | Titila rápido | | |
| 6 | Prueba 11: `luz_cajon color=azul modo=parpadeo periodo=500` y después `modo=apagado` | Titila en azul a 500 ms; después se apaga | | |
| 7 | `config led_puerto=[4,...]` y `luz adu=1 color=rojo modo=fijo` | Solo 4 LED encendidos (ADU chica) | | |
| 8 | `luz adu=1 color=[300,0,0,0] modo=fijo` | `parametro_invalido` | | |
| 9 | Todas las luces en blanco fijo durante 10 minutos con la consola haciendo `ping` | Sin titileos falsos ni errores de comunicación. Medir la corriente de 5 V y anotarla | | |
| 10 | Si en el 2 o el 9 hay colores erráticos: agregar el 74AHCT125 y repetir | Estable con el adaptador. Conclusión para §12.7 | | |
| 11 | Durante el parpadeo, `ping auto off` hasta el estado seguro | Anotar el comportamiento acordado (la propuesta es que la luz siga) | | |
| 12 | Simulador: `sim luces` después de los pasos 2 a 6 | Refleja los mismos estados | | |

**Registro:** `docs/planes/validaciones/12_<fecha>.md`, con la corriente medida y la conclusión sobre el adaptador de nivel.

## 7. Terminado cuando

Los 12 pasos pasan. La prueba 11 queda aprobada, y la necesidad del adaptador de nivel queda documentada (§12.7).

## 8. Pendientes y riesgos

- B10: con 6 puertos × 6 LED + 10 en el frente en blanco pleno se superan los 2 A a 5 V. Definir la fuente y el límite de brillo.
- Ubicación y cantidad de la tira del frente (§12.4).
- Qué pasa con las luces en el estado seguro: confirmar con Synexia.
