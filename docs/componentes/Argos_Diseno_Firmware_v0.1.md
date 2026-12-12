# Argos: diseño del firmware (propuesta v0.1)

Reemplaza, para el módulo de cajón, al diseño v0.1 con WiFi/TCP de `docs/arquitectura`. No hay código todavía. Los códigos A1, B2, C2... remiten a `Argos_Observaciones_v1.1.md`; esos comportamientos faltan acordar con Synexia. CONFIDENCIAL.

## 1. Módulos

| Módulo | Responsabilidad | Etapa |
| --- | --- | --- |
| `transporte` | Leer y escribir líneas por USB. Lo único que cambia con RS-485 | E1 |
| `protocolo` | Interpretar órdenes, armar respuestas y eventos, cola de eventos | E1 |
| `config` | Parámetros, tara, escala y umbrales en memoria permanente | E2 |
| `seguridad` | Señal de vida, vencimientos, watchdog y apagado general | E3 |
| `salidas` | Único módulo que acciona motores, solenoides y relé | E3 |
| `entradas` | Microswitches con antirrebote | E4 |
| `balanza` | Lectura simultánea de los HX711, mediana y estabilidad | E5 |
| `puerto` | Sensor IR: libre, ocupado o cegado | E6 |
| `luces` | Tiras SK6812 | E7 |
| `operaciones` | Una operación por vez, `op` repetidos, abortar | E8 |
| `tambor` | Vuelta, atasco, reversa y reposición | E9 |
| `cierres` | Cerradura, tope y traba del casete | E10 |
| `entrega` | Entregar y vaciar | E11, E12 |

**Reglas de diseño**

- Un solo ciclo principal sin esperas bloqueantes. Las secuencias son máquinas de estados.
- Nadie acciona hardware salvo `salidas`, y toda salida de cerradura o solenoide exige un vencimiento.
- `entrega`, `tambor` y `operaciones` no dependen del hardware: se prueban en la PC con sensores simulados.
- Watchdog de 1 s, que reinicia la placa sin imprimir por el puerto USB.

**Librerías:** se mantienen ArduinoJson y Adafruit MCP23017. La HX711 incluida hoy lee una balanza por vez y no sirve con SCK común: hace falta un driver propio. Para los LED RGBW hay que sumar Adafruit NeoPixel.

## 2. Estados del módulo

```mermaid
stateDiagram-v2
    [*] --> Bloqueado: arranque, todo apagado
    Bloqueado --> Operativo: orden estado
    Operativo --> EnOperacion: orden de movimiento aceptada
    EnOperacion --> Operativo: resultado final
    Operativo --> Bloqueado: 6 s sin señal de vida
    EnOperacion --> Bloqueado: 6 s sin señal de vida, aborta
```

`Bloqueado` cubre el arranque y el estado seguro: en ambos se exige `estado` antes de actuar. El evento `modulo.seguro` se emite solo en el segundo caso.

## 3. Entrega de una unidad

```mermaid
flowchart TD
    A[Casete, puerto libre, tambor en reposo, balanza bien] -->|falla algo| X[Rechazar con motivo]
    A --> B[Registrar op en memoria]
    B --> C[Pesar P0]
    C --> D[Girar una vuelta y recordar si el puerto se ocupó]
    D -->|sin reposo en 7 s| J[Secuencia de atasco]
    D --> E[Frenar, esperar 1 s y pesar P1]
    E --> F{Evaluar}
    F -->|una unidad y se ocupó| G[Entregada: guardar avance y emitir evento]
    F -->|cero y no se ocupó| H[Vuelta vacía]
    F -->|cualquier otro caso| I[Discrepancia: terminar parcial]
    H -->|menos de 3| C
    H -->|3 vueltas| K[Terminar parcial: sin_entrega]
    G -->|faltan unidades| L[Esperar puerto libre, hasta 60 s]
    G -->|completa| M[Terminar ok]
    L -->|libre| C
    L -->|vencido| N[Terminar parcial: retiro_pendiente]
```

"Se ocupó" significa que el sensor detectó una unidad en cualquier momento desde el inicio del giro (A3). Antes de **cada** giro se verifica de nuevo que el puerto esté libre. En vaciado, dos vueltas vacías seguidas terminan en `ok`.

**Limitación:** una mano en el puerto también cuenta como "se ocupó". Si la balanza no registra una baja, termina en discrepancia, que es el resultado prudente.

## 4. Atasco

1. Pasados 7 s sin llegar al reposo: frenar y emitir `adu.atasco`.
2. Pesar y mirar el puerto. Si se ocupó o bajó el peso, **no mover más**: terminar en discrepancia (A5).
3. Si la reversa está habilitada: girar al revés 1 s y frenar.
4. Verificar otra vez el puerto y reintentar el giro.
5. Si la reversa pasó por encima del reposo, ignorar la primera pulsación del reintento. Si no, se contaría como vuelta completa un giro de pocos grados.
6. Si vuelve a fallar: fuera de servicio hasta `adu.rehabilitar`, que no mueve el tambor. Después hace falta `adu.reposicionar`.

El estado "fuera de servicio" se guarda en memoria permanente: un reinicio no debe rehabilitar una ADU atascada. La especificación no lo aclara y hay que confirmarlo.

## 5. Protección contra doble entrega

1. Antes de mover, guardar `op`, parámetros y "iniciada". Si no se puede guardar, rechazar.
2. Después de cada unidad confirmada, guardar el avance.
3. Al terminar, guardar el resultado.
4. Si tras un reinicio se repite un `op` que quedó "iniciada", responder `interrumpida` sin mover nada.

Entre que cae la unidad y se guarda el avance hay una ventana de 1 a 2 s. Si el reinicio ocurre ahí, el avance informado puede tener una unidad menos que la real. Por eso el controlador debe comparar pesos y no confiar solo en el conteo.

## 6. Cómo se prueba

| Nivel | Qué | Dónde |
| --- | --- | --- |
| Unidad | Evaluación de entrega, atasco, `op` repetidos, vencimientos | PC, sin placa |
| Componente | Cada driver con `servicio.probar` | Banco |
| Secuencia | Entrega y vaciado | ADU real |
| Aceptación | Las 15 pruebas de §11.3 | Cajón de 3 ADU |
