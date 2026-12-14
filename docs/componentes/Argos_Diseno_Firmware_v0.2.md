# Argos: diseño del firmware (propuesta v0.2)

Basado en la especificación de firmware v1.5. Reemplaza a la v0.1 (escrita sobre la v1.1) y, para el módulo de cajón, al diseño WiFi/TCP de `docs/arquitectura`. Los códigos A1, B2, C2... remiten a `Argos_Observaciones_v1.1.md`; lo marcado **(propuesta)** falta acordarlo con Synexia. CONFIDENCIAL.

**Cambios respecto de v0.1:**
- Capa HAL con implementación virtual, para el simulador del hito 1.
- Barrera de 38 kHz en lugar del sensor reflectivo.
- El peso no decide la entrega.
- Se quita la memoria de `op` en NVS (contradice §9.1).
- Se agregan vigilancia en reposo, luz del frente, diagnóstico, contadores y el sensor de tope.
- Se quita el vibrador.

**Revisión del 13/12/2026: un ESP32 por ADU (decisión 004).** Cada módulo controla una ADU; el de la ADU 1 tiene además `rol_cajon` y maneja el cajón. Sin MCP23017 ni SCK común de balanzas (mapa de pines v0.3). La lógica sigue trabajando con una lista de ADU (de un elemento en el MVP), para poder volver a varias ADU por módulo sin rehacerla.

## 1. Capas y módulos

```
┌──────────────────────────────────────────────────────────────┐
│ protocolo · operaciones · cola_eventos · config               │  lógica portable (C++ sin Arduino)
│ entrega · tambor · casete · cajon · vigilancia · luces_logica │  ← se compila para ESP32 y para PC
├──────────────────────────────────────────────────────────────┤
│ HAL: interfaces Motor, Entradas, Barrera, Balanza, Salidas,   │
│      Luces, Reloj, Almacen(NVS), Transporte                   │
├───────────────────────────────┬──────────────────────────────┤
│ hal_esp32: GPIO directo, LEDC,│ hal_virtual: modelo físico   │
│ HX711, NeoPixel (RMT),        │ de tambor/puerto/balanza/    │
│ NVS, UART, watchdog/brownout  │ cajón + inyección de fallas  │
└───────────────────────────────┴──────────────────────────────┘
```

| Módulo | Responsabilidad | Etapa del plan |
| --- | --- | --- |
| `transporte` | Líneas por USB, serie virtual o TCP; RS-485 en el futuro. Lo único que cambia con el medio | E1 |
| `protocolo` | Parseo y validación de órdenes; armado de respuestas y eventos (`seq`, `t_ms`, `arranque_id`) | E1 |
| `cola_eventos` | Cola en RAM de ≥ 256, con `ack`, `pendientes` y `perdidos` | E3 |
| `config` | Parámetros de §10 del módulo (dirección `cajon`/`adu`, `rol_cajon`, parámetros de la ADU y, con el rol, del cajón); tara, escala, mínimo IR y contadores en NVS con versión de esquema | E2, E15 |
| `operaciones` | Una operación de movimiento por módulo (la coordinación por cajón la hace la Raspi), últimos 16 `op` en RAM, abortar, tabla de órdenes aceptadas, verificación de la dirección `adu` | E3 |
| `seguridad` | Señal de vida, estado seguro, `estado_no_leido`, tiempo máximo de cada actuador (§9.12) | E3, E6 |
| `entrega` | §7.1 y §7.3: entregar y vaciar, evaluación con microswitch y barrera, espera de retiro y retiro tardío | E4 |
| `tambor` | Vuelta, regulación de PWM, los dos tipos de atasco, reversa, `adu.reposo` | E4, E11 |
| `puerto` | Barrera: portador propio, 5 coincidencias, calibración, autoprueba de 3 pasos, degradación | E4, E9 |
| `casete` | Hall, asentado, liberación con corte al salir el casete, retiro no autorizado | E4, E12 |
| `cajon` | Solo con `rol_cajon`: cerradura (pulso o nivel), tope, "pasó el tope", luz del frente, cajón abierto excedido. Sin el rol, las órdenes `cajon.*` responden `no_soportada` | E4, E12 |
| `vigilancia` | §7.7: tambor movido, peso cambiado o inestable, cambios sin orden; marca del último movimiento del cajón (solo con `rol_cajon`; para las demás ADU la calcula la Raspi) | E4 |
| `balanza` | HX711 propio del módulo, mediana con descarte, estabilidad y saturación | E8 |
| `luces` | SK6812 RGBW por ADU y del frente, con modos y período | E10 |
| `diagnostico` | `modulo.diagnostico` sin mover nada | E15 |
| `sim` (solo PC) | Ejecutable del simulador: un módulo virtual por ADU (cada uno en su puerto TCP), canal de control para fallas y para simular al usuario | E5 |

**Reglas de diseño**

- Un solo ciclo principal sin esperas bloqueantes. Las secuencias son máquinas de estados que avanzan con el reloj del HAL. En PC el reloj puede acelerarse para las pruebas.
- Nadie acciona hardware salvo la capa HAL de salidas. Toda salida tiene tiempo máximo (§9.12), y el HAL la corta aunque la lógica falle.
- La lógica no incluye `Arduino.h`: se prueba con `pio test -e native`.
- Una interrupción en pin directo (GPIO 34) captura el flanco del microswitch del tambor. El freno se aplica desde el manejador en ≤ 10 ms (§3.4), sin pasar por el ciclo principal.
- Watchdog de hardware y brownout activos. Ningún texto propio sale por el puerto del protocolo.
- WiFi y BT apagados y sin inicializar (§9.10).

**Librerías:**
- Se mantiene ArduinoJson. Adafruit MCP23017 sale (sin expansores en el MVP).
- Con un HX711 por módulo sirve una librería HX711 estándar; el driver propio para SCK común queda solo para la variante de varias ADU por módulo.
- Se suman Adafruit NeoPixel para RGBW y LEDC (incluido en ESP32) para el portador.

## 2. Estados del módulo

```mermaid
stateDiagram-v2
    [*] --> SinEstado: arranque, todo apagado, emite modulo.arranque
    SinEstado --> Operativo: orden estado
    Operativo --> EnMovimiento: orden de movimiento aceptada
    EnMovimiento --> Operativo: resultado final (entra en la cola)
    Operativo --> Seguro: 6 s sin señal de vida u orden modulo.seguro
    EnMovimiento --> Seguro: idem, aborta la operación
    Seguro --> Operativo: orden estado
```

| Estado | Una orden de movimiento se rechaza con |
| --- | --- |
| `SinEstado` | `estado_no_leido` |
| `Seguro` | `modo_seguro` |
| `EnMovimiento` | `ocupado` (segunda orden) |

`modulo.seguro` se emite al entrar en `Seguro`.

Estado por ADU: `en_servicio` o `fuera_de_servicio(motivo)`, más `tambor_en_reposo`. Después de un reinicio, una ADU fuera de servicio sigue fuera de servicio hasta `adu.rehabilitar`, y el motivo se guarda en NVS **(propuesta: la v1.5 no lo aclara; evita que un reinicio rehabilite una ADU atascada)**.

## 3. Entrega de una unidad (§7.1)

```mermaid
flowchart TD
    A[Casete, ADU en servicio, tambor en reposo, puerto libre, sin movimiento en el módulo] -->|falla algo| X[Rechazar con motivo]
    A --> S{Autoprueba de la barrera}
    S -->|falla| SF[sensor_falla, fuera de servicio, error]
    S --> C[Pesar P0, informativo]
    C --> D[Luz fija si hay color. Girar y registrar transiciones del puerto]
    D -->|no se liberó en 1,5 s o no volvió en 7 s| J[Atasco, sección 4]
    D --> E[Frenar. Seguir mirando el puerto 0,8 s. Reposo y P1]
    E --> F{Microswitch + transiciones}
    F -->|vuelta completa, ocupado una vez| G[unidad_en_puerto, luz titila]
    F -->|vuelta completa, siguió libre| H[vuelta_vacia]
    F -->|ocupado-libre-ocupado, u ocupado con el switch en reposo| I[discrepancia, fuera de servicio, parcial]
    H -->|quedan intentos| HX[Acción entre reintentos: vacía] --> C
    H -->|agotadas| K[parcial: sin_entrega, peso final]
    G --> L{Puerto libre en 60 s}
    L -->|sí| LE[unidad_entregada]
    L -->|no| N[parcial: retiro_pendiente, en_puerto = 1, luz sigue]
    LE -->|faltan| W[Esperar 1 s, confirmar libre] --> S
    LE -->|completa| M[ok, luz apagada]
    N -.retiro posterior.-> RT[retiro_tardio con el op original]
```

- Si el usuario retira la unidad antes de que termine el asentamiento (ocupado → libre dentro de la ventana), se informan llegada y retiro, y no es discrepancia (tabla §7.1, fila 1).
- El peso nunca decide: P0, P1 y `delta_g` son informativos.
- En vaciado, dos vueltas vacías seguidas terminan en `ok`.
- Antes de **cada** giro se repiten la autoprueba y la verificación de puerto libre (§9.9).

## 4. Atasco (§7.2)

1. **Disparo:**
   - `no_arranco`: el switch no se libera en 1,5 s.
   - `no_volvio_al_reposo`: el switch no vuelve a pulsarse en 7 s.
   En los dos casos: frenar y emitir `adu.atasco` con el tipo.
2. Si el puerto se ocupó durante el giro, **no mover más**: terminar en discrepancia **(propuesta, A5)**.
3. Si la reversa está habilitada: girar al revés 1 s y frenar.
4. Verificar otra vez el puerto y reintentar el giro de entrega.
5. Si la reversa pasó por encima del reposo, ignorar la primera pulsación del reintento. Si no, se contaría como vuelta completa un giro de pocos grados.
6. Si vuelve a fallar: `adu.fuera_de_servicio` (`atasco`) y resultado `parcial`.
   - `adu.rehabilitar` no mueve el tambor.
   - Si el tambor quedó fuera de reposo, el controlador manda después `adu.reposo`.

## 5. Protección contra doble entrega (§9.1)

- Los últimos 16 `op` (con sus parámetros y su resultado) se guardan **en RAM**. Un `op` repetido devuelve el resultado original o `aceptada` si está en curso.
- Después de un reinicio la memoria se pierde, y es aceptado así por la v1.5. Lo que protege es:
  - el controlador ve un `arranque_id` nuevo y nunca reenvía una entrega pendiente;
  - el módulo arranca sin mover nada y exige `estado` (§7.6);
  - un tambor a mitad de vuelta se informa y bloquea las entregas hasta `adu.reposo`, que informa si llegó algo al puerto;
  - los eventos ya emitidos y confirmados están en el controlador, y los no confirmados se pierden con la RAM. El controlador concilia con el peso (gramos contra gramos, spec sw §15.2).
- Riesgo residual (A1): si el reinicio cae entre la llegada de una unidad y el envío de su evento, el controlador no se entera de esa llegada. `adu.reposo` y el puerto ocupado lo hacen visible (`puerto_ocupado` en `estado`).

## 6. Simulador (hito 1)

- Mismo binario lógico que el firmware, con `hal_virtual`.
- **Transporte:** TCP, un puerto por módulo (por ADU), o un par de puertos serie virtuales por módulo (com0com en Windows, `socat` en Linux). Un lanzador arranca los módulos de un cajón (por ejemplo, 3 ADU en los puertos 7011 a 7013, el de la ADU 1 con `rol_cajon`).
- **Modelo físico:**
  - tambor con duración de vuelta según el PWM;
  - casete con N unidades;
  - probabilidad de vuelta vacía;
  - balanza con ruido y "efecto de capas" (salto variable);
  - cajón con tope;
  - Hall.
- **Canal de control (propuesta):** JSON por otro puerto. Comandos como `usuario.retirar`, `usuario.abrir_cajon`, `falla.atasco`, `falla.sensor_puerto`, `falla.reinicio`, `falla.casete_sin_orden`, `falla.peso`, `falla.tambor_movido`, y `reloj.factor` para acelerar el tiempo.
- **Modo automático:** el usuario virtual retira las unidades a los X s, para que la app pueda probar sin intervención.

## 7. Cómo se prueba

| Nivel | Qué | Dónde |
| --- | --- | --- |
| Unidad | Evaluación de la entrega (5 casos), atasco, `op` repetidos, cola, temporizadores §9.12, estados | PC (`native`), con reloj simulado |
| Simulación | Escenarios completos y fallas de §11.1; las pruebas de aceptación que no dependen del hardware | PC, simulador + consola |
| Componente | Cada driver con `servicio.probar` y `modulo.diagnostico` | Banco |
| Secuencia | Entrega, vaciado y ciclo del casete | ADU real (hito 2) |
| Aceptación | Las 37 pruebas de §11.3 | Cajón de 3 ADU, con 3 módulos (hito 3) |
