# 004. Un ESP32 por ADU en el MVP

**Estado:** decidido para el MVP (13/12/2026). **Se aparta de la spec de firmware v1.5**, que define un módulo (un ESP32) por cajón con hasta 6 ADU. Falta acordarlo con Synexia.

## Decisión

1. **Un ESP32 por ADU.** Cada ESP32 controla su ADU: motor, microswitch del tambor, barrera IR, luz del puerto, balanza, Hall y solenoide del casete. El firmware queda preparado para controlar varias ADU más adelante (la lógica sigue trabajando con listas de ADU), pero en el MVP cada módulo tiene una sola.
2. **Rol de cajón en el ESP32 de la ADU 1.** El hardware propio del cajón (cerradura, pestillo del tope, microswitch de cajón cerrado, "pasó el tope" y LED del frente) lo maneja el ESP32 de la ADU 1 de cada cajón. Es el mismo firmware en todos: el rol se activa con el parámetro `rol_cajon` en NVS.
3. **Un USB por ESP32.** Cada módulo es un puerto serie en la Raspi, a través de un hub USB. La Raspi identifica cada módulo por el `cajon` y la `adu` que guarda en NVS y que informa en `ping`, nunca por el orden de enumeración de los puertos. RS-485 queda para una etapa posterior.
4. **El protocolo mantiene `cajon` + `adu`.** Mismo JSON que la spec v1.5. Cada módulo conoce su dirección (`cajon`, `adu`) y rechaza las órdenes `adu.*` para otra ADU. Las respuestas suman `adu` (detalle en `Argos_Protocolo_Detallado_v0.2`, revisión del 13/12/2026).
5. **La coordinación por cajón pasa a la Raspi.** La regla "una operación de movimiento por cajón" (fw §9.6) la sigue cumpliendo cada módulo para su ADU; entre las ADU de un mismo cajón la garantiza la Raspi, que nunca manda dos órdenes de movimiento a la vez al mismo cajón. Eso también mantiene "un motor por vez" por cajón (consumo).

## Por qué

- Simplifica el hardware y el firmware del MVP: sin MCP23017, sin bus I2C, sin portador IR compartido, sin SCK común de balanzas, sin planificador de lectura de barreras.
- El microswitch del tambor va a un pin directo: el freno en ≤ 10 ms (fw §3.4) queda en microsegundos, sin depender de la interrupción del expansor.
- Una falla de un ESP32 deja fuera una sola ADU, no el cajón entero (salvo la ADU 1, que además lleva el cajón).
- El kit ya tiene cableado buena parte de lo que usa una ADU (balanza en GPIO 32/33, PWM en GPIO 25, relé en GPIO 26).

## Consecuencias

| Tema | Qué cambia | Dónde |
|---|---|---|
| Pines | Mapa nuevo, todo directo al ESP32 | `Argos_Mapa_Pines_v0.3` (la v0.2 queda como variante de un ESP32 por cajón) |
| Protocolo | `adu` en respuestas y en `ping`; parámetros `adu` y `rol_cajon` en lugar de `cantidad_adu`; claves por ADU como valor único; motivo `no_soportada` para órdenes de cajón en un módulo sin el rol; sin `i2c` ni `expansores` | `Argos_Protocolo_Detallado_v0.2` |
| Firmware | Sin driver de MCP23017 ni HX711 de SCK común; barrera sin multiplexar; rol de cajón por configuración | `Argos_Diseno_Firmware_v0.2` |
| Raspi | Un cliente por módulo; descubrimiento e identificación de módulos; coordinación por cajón; marca del último movimiento del cajón calculada en la Raspi | Planes 02, 03, 05, 15, 17 |
| Simulador | Un módulo virtual por ADU, cada uno en su puerto TCP | Planes 01, 02 |
| Hardware | 1 ESP32 por ADU (3 para el prototipo), hub USB alimentado, una fuente de lógica por módulo | Mapa v0.3 §5 |

## Riesgos y pendientes

- **Synexia:** la spec v1.5 §3.3–§3.4 describe un módulo por cajón con expansores. Hay que acordar el cambio antes del hito 2.
- **Pruebas de aceptación:** las que esperan `ocupado` ante una segunda orden en el mismo cajón pasan si las dos van a la misma ADU. Con ADU distintas, el rechazo lo hace la Raspi y no el módulo: acordar con Synexia cómo se evalúan.
- **Diafonía IR entre ADU vecinas:** con cada barrera en su propio módulo, los emisores vecinos pueden estar encendidos a la vez. Un emisor vecino que llegue al receptor haría ver "libre" un puerto ocupado. Verificar en el banco (planes 11 y 19); si aparece, desfasar las ráfagas o que la Raspi coordine las autopruebas.
- **Cableado y enumeración USB:** varios USB por cajón y un hub. Usar `/dev/serial/by-id` y verificar siempre la identidad con `ping`.
- **RS-485 (etapa posterior):** con varios módulos por cajón en un mismo bus, todas las órdenes van a necesitar `adu` para el direccionamiento. Se define en esa etapa.
