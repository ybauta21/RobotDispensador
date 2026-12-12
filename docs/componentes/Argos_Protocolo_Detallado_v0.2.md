# Argos: protocolo detallado (propuesta v0.2)

Base del **anexo del hito 1** (fw v1.5 §4 y §11.1): formato JSON exacto de cada orden, respuesta y evento. Completa la especificación de firmware v1.5 (§4, §5, §6 y §10). Reemplaza a la v0.1, que estaba escrita sobre la v1.1.

Lo marcado **(propuesta)** no está en la v1.5 y falta acordarlo con Synexia. Los nombres de campos que la v1.5 no fija también son propuesta: la v1.5 delega el formato exacto en el programador. CONFIDENCIAL.

**Cambios respecto de v0.1**
- Se quitan `peso_unit_g`, `tol_g` y `delta_total_g`: el peso ya no decide.
- `eventos.leer/confirmar` pasan a `eventos.pendientes/ack`, y la cola crece de 128 a 256.
- `adu.reposicionar` pasa a `adu.reposo`.
- Se quitan la memoria de `op` en NVS y el motivo `interrumpida`, porque contradicen §9.1. También se quitan `sensor_cegado` y `vibrador_presente`.
- Se agregan `cajon.led`, `modulo.seguro`, `modulo.diagnostico`, `servicio.calibrar_puerto`, `servicio.leer_puerto`, 9 eventos nuevos y unos 25 parámetros.

## 1. Reglas generales

- USB serie 115200 8N1. Un JSON por línea, UTF-8, terminado en `\n`. Máximo 1024 bytes por línea **(propuesta)**. La depuración no sale por este puerto (§4).
- **Toda orden** lleva `op`, `cmd` y `cajon`.
  - `op` es un texto único de hasta 32 caracteres. Lo genera el controlador, que nunca lo reutiliza.
- **Toda respuesta** lleva `op`, `cajon` y `estado`. Los eventos causados por una orden también llevan su `op`. Que la respuesta lleve `cajon` es **propuesta** (C1): los ejemplos de la v1.5 lo omiten, pero hace falta en RS-485.
- Un módulo ignora los mensajes dirigidos a otro cajón. `cajon: 0` vale solo por USB y solo para `ping` y `config.leer`, para identificar un módulo nuevo **(propuesta)**.
- El controlador abre el puerto con DTR y RTS inactivas (§4), y descarta toda línea que no sea JSON (el ROM del ESP32 imprime texto al arrancar).
- **Colores:** siempre `"color":[r,g,b,w]`, con valores de 0 a 255, como en los ejemplos de la v1.5. Las tablas de §5 nombran `r, g, b, w` sueltos: se unifica en la lista **(propuesta, inconsistencia de la v1.5)**.
- **CRC (propuesta, C4, a decidir):** campo final `crc` con CRC-16 de la línea sin ese campo. Los ejemplos no lo incluyen. El campo `mac` queda reservado para producción (§12 punto 13).

| `estado` | Significado |
| --- | --- |
| `aceptada` | Orden larga iniciada. Habrá un resultado final con el mismo `op` |
| `ok` | Completada |
| `parcial` | Se aceptó, pero terminó antes de completarse, aunque haya entregado 0 |
| `error` | Rechazada sin mover nada (con `motivo`), o terminada en falla |

**Órdenes largas** (respuesta en dos tiempos, §4): `adu.entregar`, `adu.vaciar` y `adu.reposo`. También `cajon.abrir` y `adu.liberar_casete` **(propuesta, C7)**. Todas las demás responden en un solo tiempo.

**Resultado final de una orden larga:** lleva `seq` y `t_ms` y entra en la cola de eventos igual que un evento (§4).

## 2. Órdenes

### 2.1 Sistema

```json
{"op":"p1","cmd":"ping","cajon":1}
{"op":"p1","cajon":1,"estado":"ok","fw":"1.5.0","compilado":"2026-12-10T18:00:00","encendido_ms":88123,"arranque_id":57,"eventos_sin_ack":3,"cola_max":256}
```

`estado` (§5) habilita la operación tras un arranque (§9.8):

```json
{"op":"e1","cmd":"estado","cajon":1}
{"op":"e1","cajon":1,"estado":"ok","modo":"operativo","cajon_estado":"cerrado","tope":"puesto","op_en_curso":null,
 "adus":[{"adu":1,"casete":true,"peso_g":512.4,"estable":true,"puerto":"libre","tambor_en_reposo":true,
          "en_servicio":true,"motivo_fuera":null,"ir_nivel":38,"autoprueba":{"ok":true,"t_ms":86000},"ultima_falla":null}]}
```

- `modo`: `operativo`, `seguro` o `sin_estado` (todavía no recibió `estado`).
- `cajon_estado`: `cerrado`, `abierto` o `pasado_tope`.
- `tope`: `puesto`, `liberado` o `no_presente`.
- `puerto`: `libre`, `ocupado` o `falla`.
- `motivo_fuera`: `atasco`, `sensor`, `tambor_movido` o `discrepancia`.

```json
{"op":"ms1","cmd":"modulo.seguro","cajon":1}
{"op":"ms1","cajon":1,"estado":"ok"}
{"op":"d1","cmd":"modulo.diagnostico","cajon":1}
{"op":"d1","cajon":1,"estado":"ok","i2c":"ok","expansores":[{"dir":32,"ok":true},{"dir":33,"ok":true}],
 "adus":[{"adu":1,"hx711":"ok","barrera":{"paso1":true,"paso2":true,"paso3":true},"microswitch":"reposo","hall":"presente",
          "contadores":{"vueltas":1250,"vueltas_vacias":14,"atascos":1,"liberaciones":9}}],
 "cajon_cerrado":true,"paso_tope":false}
```

`modulo.diagnostico` no mueve nada. Ejecuta los tres pasos de la autoprueba de la barrera (fw §3.5).

### 2.2 Configuración

Las claves por ADU se pasan como lista de 6 posiciones, o con `adu` para escribir una sola **(propuesta)**.

```json
{"op":"c1","cmd":"config.leer","cajon":1}
{"op":"c1","cajon":1,"estado":"ok","config":{"cantidad_adu":3,"motor_pwm_pct":[70,70,70,70,70,70]}}
{"op":"c2","cmd":"config.escribir","cajon":1,"config":{"vuelta_max_ms":7000}}
{"op":"c3","cmd":"config.escribir","cajon":1,"adu":2,"config":{"umbral_peso_cambio_g":2.5}}
{"op":"c2","cajon":1,"estado":"ok"}
```

- Se pueden escribir uno o varios parámetros. Si uno es inválido, no se guarda ninguno (`parametro_invalido`, con `clave`).
- Se rechaza con `ocupado` durante una operación de movimiento (§5).

### 2.3 Entrega

Ejemplo completo en fw §4. Resultado final:

```json
{"op":"a7f3c2","cmd":"adu.entregar","cajon":1,"adu":2,"cantidad":2,"color":[255,200,0,0]}
{"op":"a7f3c2","cajon":1,"estado":"aceptada"}
{"op":"a7f3c2","cajon":1,"estado":"ok","entregadas":2,"en_puerto":0,"vueltas_vacias":0,"peso_inicial_g":574.3,"peso_final_g":518.9,"seq":417,"t_ms":102215}
```

Si no se completa:

```json
{"op":"a7f3c3","cajon":1,"estado":"parcial","motivo":"retiro_pendiente","entregadas":0,"en_puerto":1,"vueltas_vacias":0,"peso_inicial_g":574.3,"peso_final_g":543.7,"seq":420,"t_ms":170000}
```

- `color` es opcional. Si viene, el módulo maneja la luz del puerto durante la entrega: fija mientras gira el tambor, titilando con la unidad en el puerto y apagada al terminar con el puerto libre (fw §7.1).
- `adu.vaciar` es igual, sin `cantidad`. Termina con dos vueltas vacías seguidas y estado `ok` (fw §7.3).

### 2.4 Balanza

```json
{"op":"b1","cmd":"adu.peso","cajon":1,"adu":2,"muestras":20}
{"op":"b1","cajon":1,"estado":"ok","peso_g":512.4,"estable":true,"dispersion_g":0.21,"muestras_validas":19}
{"op":"b2","cmd":"adu.tara","cajon":1,"adu":2}
{"op":"b2","cajon":1,"estado":"ok"}
{"op":"b3","cmd":"adu.calibrar","cajon":1,"adu":2,"peso_patron_g":500.0}
{"op":"b3","cajon":1,"estado":"ok","factor":412.7}
```

- `muestras` va de 1 a 50 (5 por defecto).
- Si esa ADU está girando o tiene el solenoide energizado, `adu.peso` devuelve la última lectura estable con `"vigente":false` **(propuesta, A9)**.
- Tara y calibración se rechazan si la lectura no es estable (`balanza_inestable`, **propuesta**).

### 2.5 Cajón, casete y luces

```json
{"op":"k1","cmd":"cajon.abrir","cajon":1,"modo":"parcial","ttl_s":30}
{"op":"k1","cajon":1,"estado":"aceptada"}
{"op":"k1","cajon":1,"estado":"ok","abierto":true,"seq":430,"t_ms":90410}
{"op":"k2","cmd":"adu.liberar_casete","cajon":1,"adu":2,"ttl_s":20}
{"op":"k2","cajon":1,"estado":"aceptada"}
{"op":"k2","cajon":1,"estado":"parcial","motivo":"vencida","seq":431,"t_ms":110400}
{"op":"l1","cmd":"adu.led","cajon":1,"adu":2,"color":[0,255,0,0],"modo":"parpadeo","periodo_ms":1000}
{"op":"l2","cmd":"cajon.led","cajon":1,"color":[0,0,255,0],"modo":"parpadeo","periodo_ms":500}
{"op":"l1","cajon":1,"estado":"ok"}
```

- `modo` de las luces: `fijo`, `parpadeo` o `apagado`.
- `ttl_s` mayor que el máximo configurado → `parametro_invalido` (§9.5).
- El resultado final de `cajon.abrir` es **propuesta (C7)**: `ok` con `abierto: true` si se abrió, o `parcial` + `vencida` si no se abrió dentro de `ttl_s`.
- `adu.liberar_casete` que vence emite además el evento `adu.liberacion_vencida` (§6).
- `adu.led` durante una entrega con `color` se rechaza con `ocupado` **(propuesta)**: en ese momento la luz la maneja el módulo.

### 2.6 Recuperación y servicio

```json
{"op":"r1","cmd":"adu.rehabilitar","cajon":1,"adu":2}
{"op":"r1","cajon":1,"estado":"ok"}
{"op":"r2","cmd":"adu.reposo","cajon":1,"adu":2}
{"op":"r2","cajon":1,"estado":"aceptada"}
{"op":"r2","cajon":1,"estado":"ok","llego_al_puerto":false,"t_vuelta_ms":2105,"seq":2,"t_ms":9880}
{"op":"x1","cmd":"abortar","cajon":1,"op_objetivo":"a7f3c2"}
{"op":"x1","cajon":1,"estado":"ok"}
{"op":"a7f3c2","cajon":1,"estado":"parcial","motivo":"abortada","entregadas":1,"en_puerto":0,"tambor_en_reposo":false,"seq":440,"t_ms":120000}
{"op":"s1","cmd":"servicio.probar","cajon":1,"salida":"solenoide","adu":2,"ttl_ms":500}
{"op":"s1","cajon":1,"estado":"ok"}
{"op":"s2","cmd":"servicio.probar","cajon":1,"entrada":"hall","adu":2}
{"op":"s2","cajon":1,"estado":"ok","valor":0}
{"op":"s3","cmd":"servicio.calibrar_puerto","cajon":1,"adu":2}
{"op":"s3","cajon":1,"estado":"ok","minimo":12,"nivel_trabajo":36,"minimo_instalacion":11}
{"op":"s4","cmd":"servicio.leer_puerto","cajon":1,"adu":2,"nivel":36}
{"op":"s4","cajon":1,"estado":"ok","ve_portador":true,"lecturas":[0,0,0,0,0]}
```

- **`adu.reposo`** exige el puerto libre. Si el tambor ya estaba en reposo, responde `ok` sin mover nada y sin `t_vuelta_ms`.
- **`adu.rehabilitar`** no mueve el tambor. Si el motivo fue el sensor, exige que la autoprueba pase; si no pasa, responde `sensor_falla`.
- **`abortar`** usa `op_objetivo` porque `op` ya identifica a la propia orden **(propuesta)**.
- **`servicio.probar`** exige `ttl_ms` en las salidas y respeta los máximos de §9.12.
- **`nivel`** del emisor: 0 = apagado y 100 = ciclo de trabajo máximo del portador **(propuesta: escala 0–100)**.
- **`servicio.calibrar_puerto`** exige el puerto vacío; con el puerto ocupado responde `puerto_ocupado`.

### 2.7 Cola de eventos (fw §4)

```json
{"op":"q1","cmd":"eventos.pendientes","cajon":1}
{"op":"q1","cajon":1,"estado":"ok","arranque_id":57,"cantidad":3}
  ...siguen los 3 eventos con su seq original...
{"op":"q2","cmd":"eventos.ack","cajon":1,"hasta_seq":417}
{"op":"q2","cajon":1,"estado":"ok","sin_ack":0}
```

- Cola en RAM, de 256 eventos como mínimo (fijo en compilación). Un reinicio la borra; el controlador lo detecta porque cambia `arranque_id`.
- Si la cola se llena, se descarta el evento más viejo y se emite `eventos.perdidos`.
- El controlador descarta los eventos repetidos por el par (`arranque_id`, `seq`).

## 3. Qué se acepta en cada situación

| Orden | Sin `estado` leído | Modo seguro | Operativo | Con movimiento en curso |
| --- | --- | --- | --- | --- |
| `ping`, `estado`, `adu.peso`, `config.leer`, `eventos.*`, `modulo.diagnostico` | Sí | Sí | Sí | Sí |
| `abortar`, `modulo.seguro` | Sí | Sí | Sí | Sí |
| `adu.led`, `cajon.led` | Sí | `modo_seguro` | Sí | Sí, salvo la luz del puerto que maneja la entrega |
| `config.escribir`, `adu.tara`, `adu.calibrar`, `adu.rehabilitar` | `estado_no_leido` | `modo_seguro` | Sí | `ocupado` |
| `adu.entregar`, `adu.vaciar`, `adu.reposo`, `cajon.abrir`, `adu.liberar_casete` | `estado_no_leido` | `modo_seguro` | Sí | `ocupado` |
| `servicio.*` | `estado_no_leido` | `modo_seguro` | Sí | `ocupado` |

- La v1.5 garantiza `ping`, `estado`, `adu.peso` y `eventos.pendientes` durante un movimiento (§9.6). El resto de la tabla es propuesta (A9).
- El modo seguro termina con una orden `estado` (§7.6, prueba 35).

## 4. Órdenes repetidas (fw §9.1)

Aplica a toda orden que actúa: `adu.*` de movimiento, `cajon.abrir`, `adu.liberar_casete`, `adu.tara`, `adu.calibrar` y `config.escribir`. Se guardan las últimas 16 **en RAM**: un reinicio las borra, y el controlador lo sabe por `arranque_id` (§9.1). Esta verificación va antes que cualquier otra.

| Llega un `op`... | Respuesta |
| --- | --- |
| En curso | `aceptada` con `repetida: true`. No inicia otra |
| Terminado | El resultado original con `repetida: true`. No mueve nada |
| Conocido, pero con otros parámetros | `error`, motivo `op_repetida` **(propuesta, A2)** |
| Rechazado antes | Se evalúa de nuevo: los rechazos no se guardan **(propuesta)** |

`ping` y las lecturas no ocupan lugar entre las 16 **(propuesta, A2)**.

Después de un reinicio el `op` no se reconoce. El controlador, al ver un `arranque_id` nuevo, nunca reenvía una orden de entrega pendiente: lee `estado`, recupera lo que haya en la cola y decide.

## 5. Motivos

| Motivo | Cuándo | `estado` | Origen |
| --- | --- | --- | --- |
| `ocupado` | Hay otra operación de movimiento en el cajón | `error` | §5, §9.6 |
| `casete_ausente` | No hay casete | `error` | §5 |
| `puerto_ocupado` | Hay algo en el puerto | `error` | §5, §9.9 |
| `fuera_de_servicio` | ADU deshabilitada | `error` | §5 |
| `estado_no_leido` | Falta la orden `estado` | `error` | §5, §7.6 |
| `tambor_fuera_de_reposo` | Requiere `adu.reposo` | `error` | §5, §7.6 |
| `sensor_falla` | Falló la autoprueba de la barrera | `error` | §5, §7.1 |
| `modo_seguro` | Módulo en estado seguro | `error` | §5 |
| `parametro_invalido` | Falta, sobra, está fuera de rango, o `ttl_s` supera el máximo | `error` | §5, §9.5 |
| `orden_desconocida` | No existe | `error` | §5 |
| `op_repetida` | `op` conocido con otros parámetros | `error` | Propuesta (A2) |
| `balanza_inestable` | Tara o calibración sin lectura estable | `error` | Propuesta |
| `sin_entrega` | Se agotaron las vueltas sin entrega | `parcial` | §7.1 |
| `retiro_pendiente` | Venció la espera de retiro con la unidad en el puerto | `parcial` | §7.1 |
| `discrepancia` | El microswitch y la barrera no coinciden | `parcial` | §7.1 |
| `atasco` | Falló también el reintento | `parcial` | §7.2 |
| `sensor_falla` | Falló la autoprueba antes de un giro, en mitad de una orden | `error` | §7.1 |
| `casete_retirado` | Se quitó el casete durante la operación | `parcial` | Propuesta (A12) |
| `abortada` | Orden `abortar` | `parcial` | §5 |
| `modo_seguro` | Se perdió la señal de vida o llegó `modulo.seguro` durante la operación | `parcial` | §7.6 |
| `vencida` | Pasó `ttl_s` sin apertura ni retiro | `parcial` | Propuesta (C7) |

Con varias causas a la vez, el motivo final es el primero que ocurrió **(propuesta, C6)**.

## 6. Eventos

Todos llevan `evento`, `cajon`, `seq` y `t_ms`. Los `adu.*` agregan `adu`. Los que resultan de una orden llevan `op`. Los marcados con (S) llevan `solicitado`.

| Evento | Campos propios |
| --- | --- |
| `modulo.arranque` | `version`, `causa` (`encendido`, `watchdog`, `caida_tension`, `reinicio_externo`), `arranque_id` |
| `modulo.seguro` | `motivo` (`senal_vida` u `orden`), `op_abortada` |
| `cajon.abierto`, `cajon.cerrado` (S) | – |
| `cajon.paso_tope` (S) | – |
| `cajon.abierto_excedido` | `abierto_ms` |
| `adu.unidad_en_puerto` | `n`, `t_vuelta_ms`, `pwm`, `delta_g` |
| `adu.unidad_entregada` | `n`, `t_retiro_ms` |
| `adu.retiro_tardio` | `op` de la orden original, `t_retiro_ms` |
| `adu.vuelta_vacia` | `vuelta`, `t_vuelta_ms` |
| `adu.puerto_ocupado`, `adu.puerto_libre` (S, siempre `false`) | – |
| `adu.discrepancia` | `tipo` (`doble_transicion` o `ocupado_en_reposo`), `transiciones`, `microswitch` |
| `adu.atasco` | `tipo` (`no_arranco` o `no_volvio_al_reposo`), `reintento` |
| `adu.fuera_de_servicio` | `motivo` (`atasco`, `sensor`, `tambor_movido` o `discrepancia`) |
| `adu.tambor_movido` | – |
| `adu.casete_presente`, `adu.casete_ausente` (S) | – |
| `adu.casete_asentado` | `peso_g` |
| `adu.liberacion_vencida` | `op` |
| `adu.peso_cambio` | `antes_g`, `ahora_g`, `desde_mov_cajon_ms` |
| `adu.peso_inestable` | `duracion_ms` |
| `adu.sensor_falla` | `paso` (1, 2 o 3) |
| `adu.sensor_degradado` | `minimo`, `minimo_instalacion`, `factor` |
| `eventos.perdidos` | `cantidad` |
| `error` | `componente`, `codigo` (`hx711_sin_respuesta`, `balanza_saturada`, `i2c`, `expansor` o `tope_incoherente`), `adu` si corresponde |

Ejemplos completos de mensajes en los anexos C y §4 de la v1.5.

## 7. Parámetros de configuración (fw §10)

Los valores iniciales son los de §10. Los rangos son **propuesta (A10)**, y sus máximos absolutos quedan fijos en el firmware. "ADU" = lista por ADU.

| Clave | Inicial | Rango | |
| --- | --- | --- | --- |
| `cajon` | 1 | 1 a 32 | |
| `cantidad_adu` | 3 | 1 a 6 | |
| `tipo_adu` | `entrega` | `entrega` (`devolucion` reservado, anexo A) | ADU |
| `led_puerto` | 6 | 0 a 8 | ADU |
| `led_frente` | 10 | 0 a 60 | |
| `parpadeo_puerto_ms` | 500 | 100 a 2000 | |
| `motor_pwm_pct` | 70 | 30 a 100 | ADU |
| `regulacion_vuelta` | false | true o false | |
| `vuelta_objetivo_ms` | 4300 | 2000 a 8000 | |
| `pwm_min_pct`, `pwm_max_pct` | 50 / 100 | 30 a 100 | |
| `arranque_max_ms` | 1500 | 300 a 5000 | |
| `vuelta_max_ms` | 7000 | 2000 a 15000 | |
| `asentamiento_ms` | 800 | 100 a 3000 | |
| `espera_retiro_s` | 60 | 5 a 300 | |
| `espera_puerto_libre_ms` | 1000 | 0 a 5000 | |
| `reposo_pesada_ms` | 1000 | 200 a 5000 | |
| `muestras_lectura` | 5 | 1 a 50 | |
| `ventana_estable_g` | 0,5 | 0,1 a 10 | |
| `limite_anomala_g` | 5 | 0,5 a 50 | |
| `vueltas_vacias_entregar` | 3 | 1 a 5 | |
| `vueltas_vacias_vaciar` | 2 | 1 a 5 | |
| `reversa` | true | true o false | |
| `reversa_ms` | 1000 | 100 a 2000 | |
| `reintentos_atasco` | 1 | 0 a 3 | |
| `senal_vida_ms` | 6000 | 3000 a 10000 | |
| `cerradura_modo` | `nivel` | `pulso` o `nivel` | |
| `cerradura_pulso_ms` | 500 | 100 a 2000 | |
| `ttl_max_cerradura_s` | 30 | 1 a 30 | |
| `ttl_max_solenoide_s` | 30 | 1 a 30 (a revisar con el solenoide definitivo, B1) | |
| `tope_presente` | false | true o false | |
| `sensor_tope_presente` | false | true o false | |
| `tope_max_ms` | 10000 | 1000 a 10000 | |
| `cajon_abierto_s` | 120 | 10 a 3600 | |
| `umbral_peso_cambio_g` | 3 | 0,5 a 50 | ADU |
| `peso_inestable_s` | 10 | 2 a 120 | |
| `antirrebote_ms` | 30 | 5 a 100 | |
| `hall_activo_bajo` | true | true o false | |
| `hall_antirrebote_ms` | 100 | 50 a 500 | |
| `ir_modo` | `continuo` | `continuo` o `rafagas` | |
| `ir_rafaga_on`, `ir_rafaga_off` (ciclos) | 20 / 20 | 6 a 100 | |
| `ir_nivel_trabajo` | por calibración | 1 a 100 | ADU |
| `ir_factor_k` | 3 | 1,5 a 10 | |
| `ir_lecturas` | 5 | 2 a 20 (para ocupado y para libre) | |
| `ir_autoprueba_s` | 60 | 10 a 600 | |
| `ir_factor_degradacion` | 2 | 1,2 a 10 | |

- Tara, factor de escala, mínimo de instalación del IR y contadores no van acá: se guardan con sus órdenes propias y sobreviven a una actualización de firmware (§11.1).
- El tamaño de la cola es fijo y se informa en `ping`.
- Una ADU con `ir_nivel_trabajo` sin calibrar no entrega (`sensor_falla`) **(propuesta)**.
