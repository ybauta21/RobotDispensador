# Argos: protocolo detallado (propuesta v0.1)

Completa los huecos de formato de la especificación v1.1 (§4, §5, §6 y §10). Lo marcado **(propuesta)** no está en ella y falta acordarlo con Synexia. Los nombres de campos que la especificación no define también son propuesta. CONFIDENCIAL.

## 1. Reglas generales

- USB serie 115200 8N1. Un JSON por línea, UTF-8, terminado en `\n`. Máximo 1024 bytes por línea **(propuesta)**.
- Toda orden lleva `op`, `cmd` y `cajon`. `op` es un texto único de hasta 32 caracteres y el controlador nunca lo reutiliza.
- Toda respuesta lleva `op`, `cajon` y `estado`. Los eventos causados por una orden también llevan su `op`.
- Un módulo ignora los mensajes dirigidos a otro cajón. `cajon: 0` vale solo por USB y solo para `ping` y `config.leer`, para identificar un módulo nuevo **(propuesta)**.
- El controlador descarta toda línea que no sea JSON (el ESP32 imprime texto propio al arrancar).
- **CRC (propuesta, a decidir):** campo final `crc` con CRC-16 de la línea sin ese campo. Los ejemplos no lo incluyen.

| `estado` | Significado |
| --- | --- |
| `aceptada` | Operación iniciada. Habrá un resultado final |
| `ok` | Completada |
| `parcial` | Se aceptó, pero terminó antes de completarse, aunque haya entregado 0 **(propuesta)** |
| `error` | Rechazada sin mover nada, o interrumpida por un reinicio |

## 2. Órdenes

### 2.1 Sistema

```json
{"op":"p1","cmd":"ping","cajon":1}
{"op":"p1","cajon":1,"estado":"ok","fw":"0.1.0","encendido_ms":88123,"arranque":57}
```

`arranque` cuenta los encendidos y se guarda en memoria **(propuesta)**. Junto con `seq` identifica cada evento sin repetirse.

```json
{"op":"e1","cmd":"estado","cajon":1}
{"op":"e1","cajon":1,"estado":"ok","modo":"operativo","abierto":false,"op_en_curso":null,"adus":[{"adu":1,"casete":true,"peso_g":512.4,"estable":true,"puerto":"libre","tambor_reposo":true,"en_servicio":true,"ultima_falla":null}]}
```

`puerto` puede ser `libre`, `ocupado` o `cegado` **(el último es propuesta, A13)**. `modo` es `operativo` o `servicio`.

### 2.2 Configuración

```json
{"op":"c1","cmd":"config.leer","cajon":1}
{"op":"c1","cajon":1,"estado":"ok","config":{"cantidad_adu":3,"motor_pwm_pct":100}}
{"op":"c2","cmd":"config.escribir","cajon":1,"config":{"vuelta_max_ms":7000}}
{"op":"c2","cajon":1,"estado":"ok"}
```

Se pueden escribir uno o varios parámetros. Si uno es inválido, no se guarda ninguno. Se rechaza durante una operación.

### 2.3 Entrega

```json
{"op":"a7f3c2","cmd":"adu.entregar","cajon":1,"adu":2,"cantidad":2,"peso_unit_g":31.0,"tol_g":2.0}
{"op":"a7f3c2","cajon":1,"estado":"aceptada"}
{"op":"a7f3c2","cajon":1,"estado":"ok","entregadas":2,"delta_total_g":61.9,"peso_g":512.4}
```

Si no se completa:

```json
{"op":"a7f3c3","cajon":1,"estado":"parcial","motivo":"retiro_pendiente","entregadas":1,"delta_total_g":30.6,"peso_g":481.8}
```

`adu.vaciar` es igual, sin `cantidad`:

```json
{"op":"v1","cmd":"adu.vaciar","cajon":1,"adu":2,"peso_unit_g":31.0,"tol_g":2.0}
{"op":"v1","cajon":1,"estado":"aceptada"}
{"op":"v1","cajon":1,"estado":"ok","entregadas":5,"peso_g":326.8}
```

### 2.4 Balanza

```json
{"op":"b1","cmd":"adu.peso","cajon":1,"adu":2}
{"op":"b1","cajon":1,"estado":"ok","peso_g":512.4,"estable":true}
{"op":"b2","cmd":"adu.tara","cajon":1,"adu":2}
{"op":"b2","cajon":1,"estado":"ok"}
{"op":"b3","cmd":"adu.calibrar","cajon":1,"adu":2,"peso_patron_g":500.0}
{"op":"b3","cajon":1,"estado":"ok","factor":412.7}
```

Con el motor en marcha, `adu.peso` devuelve la última lectura con `estable: false` **(propuesta)**. Si la lectura no es estable, tara y calibración se rechazan.

### 2.5 Cajón, casete y luz

```json
{"op":"k1","cmd":"cajon.abrir","cajon":1,"modo":"total","ttl_s":10}
{"op":"k1","cajon":1,"estado":"aceptada"}
{"op":"k1","cajon":1,"estado":"ok"}
{"op":"k2","cmd":"adu.liberar_casete","cajon":1,"adu":2,"ttl_s":20}
{"op":"k2","cajon":1,"estado":"aceptada"}
{"op":"k2","cajon":1,"estado":"parcial","motivo":"vencida"}
{"op":"l1","cmd":"adu.led","cajon":1,"adu":2,"r":0,"g":255,"b":0,"w":0,"modo":"parpadeo"}
{"op":"l1","cajon":1,"estado":"ok"}
```

El resultado final de `cajon.abrir` y `adu.liberar_casete` es **propuesta** (C7).

### 2.6 Recuperación y servicio

```json
{"op":"r1","cmd":"adu.rehabilitar","cajon":1,"adu":2}
{"op":"r1","cajon":1,"estado":"ok"}
{"op":"r2","cmd":"adu.reposicionar","cajon":1,"adu":2}
{"op":"r2","cajon":1,"estado":"aceptada"}
{"op":"r2","cajon":1,"estado":"ok","delta_total_g":0.1,"puerto":"libre"}
{"op":"x1","cmd":"abortar","cajon":1,"op_objetivo":"a7f3c2"}
{"op":"x1","cajon":1,"estado":"ok"}
{"op":"a7f3c2","cajon":1,"estado":"parcial","motivo":"abortada","entregadas":1,"tambor_reposo":false}
{"op":"s1","cmd":"servicio.probar","cajon":1,"salida":"solenoide","adu":2,"ttl_ms":500}
{"op":"s1","cajon":1,"estado":"ok"}
{"op":"s2","cmd":"servicio.probar","cajon":1,"entrada":"ir","adu":2}
{"op":"s2","cajon":1,"estado":"ok","apagado":3012,"encendido":1204,"diferencia":1808}
```

- `adu.reposicionar` **(propuesta, A4)** gira hasta el reposo y mide el peso antes y después, porque puede caer una unidad.
- `abortar` usa `op_objetivo` porque `op` ya identifica a la propia orden **(propuesta)**.
- `servicio.probar` respeta las reglas 9.5, 9.6 y 9.9, con `ttl_ms` obligatorio en salidas **(propuesta, A10)**.

### 2.7 Cola de eventos (propuesta, C2)

```json
{"op":"q1","cmd":"eventos.leer","cajon":1,"desde_seq":410}
{"op":"q1","cajon":1,"estado":"ok","arranque":57,"pendientes":3,"perdidos":0}
{"op":"q2","cmd":"eventos.confirmar","cajon":1,"arranque":57,"hasta_seq":414}
{"op":"q2","cajon":1,"estado":"ok"}
```

Los eventos se emiten al momento y se conservan en RAM hasta confirmarse (los últimos 128). Tras reconectar, el controlador pide los pendientes y el módulo los reenvía con su `seq` original. Un reinicio borra la cola, salvo que Synexia pida guardarla.

## 3. Qué se acepta en cada situación

| Orden | Sin `estado` leído | Operativo | Operación en curso |
| --- | --- | --- | --- |
| `ping`, `estado`, `adu.peso`, `config.leer`, `eventos.*` | Sí | Sí | Sí |
| `adu.led` | Sí | Sí | Sí |
| `abortar` | Sí | Sí | Sí |
| `config.escribir`, `adu.tara`, `adu.calibrar`, `adu.rehabilitar` | `estado_no_leido` | Sí | `ocupado` |
| `adu.entregar`, `adu.vaciar`, `adu.reposicionar`, `cajon.abrir`, `adu.liberar_casete` | `estado_no_leido` | Sí | `ocupado` |
| `servicio.probar` | `estado_no_leido` | Sí | `ocupado` |

La especificación solo garantiza `ping`, `estado` y `adu.peso` durante una operación. El resto de la tabla es propuesta (A9).

## 4. Órdenes repetidas

Aplica a `adu.entregar`, `adu.vaciar`, `adu.reposicionar`, `cajon.abrir` y `adu.liberar_casete`. Se guardan las últimas 16 en memoria permanente **(propuesta, A1 y A2)**. Esta verificación va antes que cualquier otra.

| Llega un `op`... | Respuesta |
| --- | --- |
| En curso, con los mismos parámetros | `aceptada` con `repetida: true`. No inicia otra |
| Terminado | El resultado original con `repetida: true`. No mueve nada |
| Iniciado antes de un reinicio y sin resultado | `error`, motivo `interrumpida`, con las entregas confirmadas hasta ahí. No mueve nada |
| Conocido, pero con otros parámetros | `error`, motivo `op_repetida` |
| Rechazado antes | Se evalúa de nuevo: los rechazos no se guardan |

Ante `interrumpida`, el controlador lee `estado`, compara pesos y decide con el usuario. Nunca reintenta solo.

## 5. Motivos

| Motivo | Cuándo | `estado` | Origen |
| --- | --- | --- | --- |
| `ocupado` | Hay otra operación en curso | `error` | §5 |
| `casete_ausente` | No hay casete | `error` | §5 |
| `puerto_ocupado` | Hay una unidad en el puerto | `error` | §5 |
| `fuera_de_servicio` | ADU deshabilitada por atasco | `error` | §5 |
| `estado_no_leido` | Falta la orden `estado` | `error` | §5 |
| `parametro_invalido` | Falta, sobra o está fuera de rango. También `tol_g` ≥ la mitad de `peso_unit_g` | `error` | §5, A11 |
| `orden_desconocida` | No existe | `error` | §5 |
| `op_repetida` | `op` conocido con otros parámetros | `error` | Propuesta |
| `interrumpida` | Reinicio durante la operación | `error` | Propuesta |
| `tambor_fuera_de_reposo` | Requiere `adu.reposicionar` | `error` | Propuesta |
| `sensor_cegado` | Luz ambiente excesiva | `error` o `parcial` | Propuesta |
| `balanza_falla` | Sin respuesta o sin lectura estable | `error` o `parcial` | Propuesta |
| `memoria_falla` | No se pudo registrar la operación: no se inicia | `error` | Propuesta |
| `sin_entrega` | 3 vueltas vacías | `parcial` | §7.1 |
| `retiro_pendiente` | No se liberó el puerto en 60 s | `parcial` | §7.1 |
| `discrepancia` | Balanza y sensor no coinciden | `parcial` | §7.1 |
| `atasco` | Falló también el reintento | `parcial` | §7.2 |
| `casete_retirado` | Se quitó durante la operación | `parcial` | Propuesta |
| `abortada` | Orden `abortar` | `parcial` | Propuesta |
| `estado_seguro` | Se perdió la señal de vida | `parcial` | Propuesta |
| `vencida` | Pasó `ttl_s` sin apertura ni retiro | `parcial` | Propuesta |

## 6. Eventos

Todos llevan `evento`, `cajon`, `seq` y `t_ms`. Los `adu.*` agregan `adu`.

| Evento | Campos propios |
| --- | --- |
| `modulo.arranque` | `fw`, `causa`, `arranque` |
| `modulo.seguro` | `op_abortada` |
| `cajon.abierto`, `cajon.cerrado` | `solicitado` |
| `cajon.abierto_excedido` | `abierto_ms` |
| `adu.unidad_entregada` | `n`, `delta_g` |
| `adu.vuelta_vacia` | `vuelta`, `delta_g` |
| `adu.puerto_ocupado`, `adu.puerto_libre` | – |
| `adu.discrepancia` | `puerto`, `delta_g`, `peso_unit_g`, `tol_g` |
| `adu.atasco` | `intento` |
| `adu.fuera_de_servicio` | `motivo` |
| `adu.casete_presente` | – |
| `adu.casete_ausente` | `solicitado` |
| `adu.casete_asentado` | `peso_g` |
| `adu.peso_cambio` | `antes_g`, `ahora_g` |
| `error` | `componente`, `codigo`, `adu` si corresponde |

Entrega de 2 unidades, con los eventos que faltaban en el ejemplo de §4:

```json
{"evento":"adu.puerto_ocupado","op":"a7f3c2","cajon":1,"adu":2,"seq":411,"t_ms":86400}
{"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,"n":1,"delta_g":30.6,"seq":412,"t_ms":88123}
{"evento":"adu.puerto_libre","op":"a7f3c2","cajon":1,"adu":2,"seq":413,"t_ms":91540}
{"evento":"adu.puerto_ocupado","op":"a7f3c2","cajon":1,"adu":2,"seq":414,"t_ms":95300}
{"evento":"adu.unidad_entregada","op":"a7f3c2","cajon":1,"adu":2,"n":2,"delta_g":31.3,"seq":415,"t_ms":97001}
```

## 7. Parámetros de configuración

Los valores iniciales son los de §10. Los rangos son **propuesta**, y sus máximos quedan fijos en el firmware.

| Clave | Inicial | Rango |
| --- | --- | --- |
| `cajon` | 1 | 1 a 32 |
| `cantidad_adu` | 3 | 1 a 6 |
| `led_por_adu` (lista por ADU) | 6 | 0 a 6 |
| `motor_pwm_pct` | 100 | 30 a 100 |
| `vuelta_max_ms` | 7000 | 2000 a 15000 |
| `reposo_pesada_ms` | 1000 | 200 a 5000 |
| `ventana_estable_g` | 0,5 | 0,1 a 10 |
| `vueltas_vacias_entregar` | 3 | 1 a 5 |
| `vueltas_vacias_vaciar` | 2 | 1 a 5 |
| `reversa` | true | true o false |
| `reversa_ms` | 1000 | 100 a 2000 |
| `reintentos_atasco` | 1 | 0 a 3 |
| `espera_retiro_s` | 60 | 5 a 300 |
| `senal_vida_ms` | 6000 | 3000 a 10000 |
| `ttl_max_cerradura_s` | 30 | 1 a 30 |
| `ttl_max_solenoide_s` | 30 | 1 a 30, a revisar con el solenoide definitivo |
| `cajon_abierto_s` | 120 | 10 a 3600 |
| `umbral_peso_cambio_g` | 3 | 0,5 a 50 |
| `antirrebote_ms` | 30 | 5 a 100 |
| `ir_umbral` (lista por ADU) | A calibrar | 1 a 4095 |
| `ir_lecturas` | 5 | 1 a 20 |
| `tope_presente` | false | true o false |
| `vibrador_presente` (lista por ADU) | false | true o false |

Tara y factor de escala no van acá: los guardan `adu.tara` y `adu.calibrar`. Una ADU con `ir_umbral` sin calibrar no entrega.
