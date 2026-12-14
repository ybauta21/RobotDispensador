# 11. Barrera IR del puerto

## 1. Objetivo

Detectar de forma confiable si hay una unidad en el puerto, incluso con ampollas transparentes y luz fuerte:
- portador de 38 kHz con potencia por ADU;
- un portador propio por módulo (decisión 004);
- autocalibración;
- autoprueba de 3 pasos;
- detección de falla y degradación.

**Al terminar:**
- `estado` informa el puerto de cada ADU.
- El tambor no gira con el puerto ocupado ni con el sensor en falla.

## 2. Dependencias y referencias

- **Depende de:** 06
- **Hardware (por llegar, §11.2):**
  - Emisor TSAL4400.
  - Receptores TSSP4038 y TSSP58038 (se comparan).
  - 74AHCT125 a 5 V y resistencia del emisor.
  - Cupón del piso del puerto con sus torres.
  - Ampollas de propofol y de etomidato (transparente).
  - Receptor en GPIO 27, como ya está cableado en el kit; emisor en GPIO 13 (mapa v0.3).
- **Referencias:**
  - Spec: §3.5, §5 (`servicio.calibrar_puerto`/`leer_puerto`), §6, §9.9, §10
  - Mapa de pines v0.3 §3
  - Pruebas de aceptación 29 a 33

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `servicio.calibrar_puerto{adu}`, `servicio.leer_puerto{adu, nivel}` |
| Eventos | `adu.sensor_falla{paso}`, `adu.sensor_degradado{minimo, minimo_instalacion, factor}`, `adu.puerto_ocupado` / `adu.puerto_libre` (S=false, fuera de una entrega), `adu.fuera_de_servicio{motivo:"sensor"}` |
| Motivos | `puerto_ocupado`, `sensor_falla` |
| Parámetros | `ir_modo`, `ir_rafaga_on/off`, `ir_nivel_trabajo` (ADU), `ir_factor_k`, `ir_lecturas`, `ir_autoprueba_s`, `ir_factor_degradacion` |
| Estado | `puerto` (`libre`/`ocupado`/`falla`), `ir_nivel`, `autoprueba` por ADU |

## 4. Tareas

### Firmware: lógica (`argos_core/puerto`)
- [ ] Lectura cada 20 ms de la barrera propia. Ya no hay planificador entre ADU (decisión 004).
- [ ] Filtro: "ocupado" y "libre" exigen `ir_lecturas` (5) lecturas coincidentes, una cada 20 ms.
- [ ] Autocalibración:
  - con el puerto vacío, bajar el nivel hasta el mínimo con el que el receptor todavía ve el portador (búsqueda binaria);
  - nivel de trabajo = k × mínimo;
  - guardar el mínimo y el nivel de trabajo en `argos_cal`;
  - la primera vez, guardar también el mínimo de instalación;
  - si el mínimo subió más que el factor de degradación respecto del de instalación → `adu.sensor_degradado`.
- [ ] Autoprueba (antes de cada giro y cada `ir_autoprueba_s` en reposo con el puerto libre):
  1. emisor apagado → tiene que estar callado;
  2. nivel de trabajo → tiene que ver;
  3. mitad del mínimo → no tiene que ver.
  Si falla el paso 1 o el 3 → `sensor_falla` + fuera de servicio. Si falla el paso 2 → se trata como ocupado.
- [ ] Regla §9.9 en el tambor: no arrancar si el puerto está ocupado, en falla o sin autoprueba vigente. Se agrega a `adu.reposo`, a `servicio.vuelta` y al reintento por atasco (A5, con el puerto ocupado durante el giro → no mover más).
- [ ] `adu.rehabilitar` con motivo "sensor": exige que la autoprueba pase.
- [ ] Una ADU sin `ir_nivel_trabajo` calibrado no gira (`sensor_falla`) *(propuesta)*.

### Firmware: driver (`BarreraIr`)
- [ ] LEDC a 38 kHz en GPIO 13. Ciclo de trabajo como nivel de 0 a 100; ciclo 0 = emisor apagado (pull-down al arrancar). Modo continuo o por ráfagas (`ir_rafaga_on/off`, en ciclos).
- [ ] Lectura del receptor en GPIO 27.

### Simulador
- [ ] Barrera virtual: ocupado o libre por estado, nivel mínimo simulado por ADU.
- [ ] `sim usuario.poner_puerto adu=1`, `usuario.retirar adu=1`.
- [ ] `sim falla.emisor adu=1`, `falla.receptor_masa adu=1`, `falla.luz_parasita adu=1`, `falla.degradar adu=1 x=2.5`.

### Raspi
- [ ] Consola:
  - `calibrar_puerto adu=1`;
  - `leer_puerto adu=1 nivel=40`;
  - `barrido_puerto adu=1` (lee del nivel 0 al 100 y dibuja dónde empieza a ver: ayuda a elegir el receptor);
  - `puerto monitor adu=1`.
- [ ] Registro de los niveles y mínimos por ADU (historial de degradación).

## 5. Pruebas automáticas

**Firmware:**
- Filtro de 5 coincidencias.
- Búsqueda del mínimo.
- Los 3 pasos de la autoprueba con fallas inyectadas.
- Degradación.
- El tambor se niega a girar con el puerto ocupado o en falla.

## 6. Validación manual

**Preparación:**
- Cupón del piso con las torres, emisor y receptor montados.
- Probar primero con el TSSP4038 y después con el TSSP58038.
- Modo `continuo` (después `rafagas` si hace falta).
- Luz ambiente normal.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | `barrido_puerto adu=1` con el puerto vacío | Se ve el umbral donde el receptor empieza a ver. Anotar el nivel | | |
| 2 | `calibrar_puerto adu=1` | `ok` con `minimo`, `nivel_trabajo` = 3 × mínimo y `minimo_instalacion` | | |
| 3 | Prueba 33: `calibrar_puerto adu=1` 5 veces seguidas | Mínimos dentro de ±20 %; el nivel de trabajo queda guardado y se usa | | |
| 4 | Apoyar una ampolla de propofol en la cuna | `adu.puerto_ocupado` en ≤ 150 ms (5 × 20 ms + margen), sin titileo | | |
| 5 | Retirarla | `adu.puerto_libre` | | |
| 6 | Prueba 29: propofol y etomidato, en las dos orientaciones y corridos ±2 mm, 50 veces cada caso | "Ocupado" en el 100 % de los casos, sin titileo. **La prueba crítica es el etomidato transparente** | | |
| 7 | Prueba 30: lámpara LED de ≥ 1000 lm a 30 cm durante 10 minutos (y las luces del puerto en blanco, cuando estén, plan 12) | Ningún cambio de estado falso | | |
| 8 | Prueba 31a: desconectar el emisor | Falla el paso 2 → "ocupado" y el tambor no gira. Con la autoprueba periódica → `sensor_falla` según el diseño. Anotar el paso | | |
| 9 | Prueba 31b: desconectar el receptor | Se lee "ocupado" (falla segura). La autoprueba falla y llega `adu.sensor_falla` | | |
| 10 | Prueba 31c: poner a masa la salida del receptor | Falla el paso 1 → `adu.sensor_falla{paso:1}` + `fuera_de_servicio` | | |
| 11 | Con el sensor en falla: `vuelta adu=1 n=1` y `reposo adu=1` | Rechazo con `sensor_falla`; el tambor no se mueve (§9.9) | | |
| 12 | Con una ampolla en el puerto: `reposo adu=1` (tambor a mitad) | Rechazo con `puerto_ocupado` | | |
| 13 | Reparar el sensor y `rehabilitar adu=1` | `ok` solo si la autoprueba pasa | | |
| 14 | Ensuciar las ventanas (cinta translúcida) y `calibrar_puerto` | Si el mínimo subió más de 2 veces → `adu.sensor_degradado` | | |
| 15 | Prueba 32 (requiere 2 barreras): dos cupones pegados, tapar uno | El otro no cambia (sin diafonía) | | |
| 16 | Repetir los pasos 4 a 7 con el otro receptor | Anotar cuál se comporta mejor. Decisión §12.1 | | |
| 17 | Simulador: `falla.receptor_masa`, `falla.degradar` | Mismos eventos que en los pasos 10 y 14 | | |

**Registro:** `docs/planes/validaciones/11_<fecha>.md`, con la tabla de los 4 × 50 casos de la prueba 29 y la recomendación de receptor y modo.

## 7. Terminado cuando

Los 17 pasos pasan (el 15 con el material disponible). Las pruebas 29 a 33 quedan aprobadas en el cupón, y se informa a Synexia la decisión de receptor y modo.

## 8. Pendientes y riesgos

- **El etomidato transparente** es el caso que puede obligar a cambiar de receptor o de modo. Hacer los pasos 1, 4 y 6 lo antes posible apenas llegue el material.
- Corriente del emisor con el 74AHCT125: dimensionar la resistencia en el paso 1 (mapa v0.3 §3).
- **Diafonía entre ADU vecinas (decisión 004):** cada módulo enciende su emisor sin coordinarse. Verificarla en el plan 19 con las 3 ADU montadas; si aparece, ráfagas desfasadas o autopruebas coordinadas por la Raspi.
- Hasta que llegue el material: validar todo en el simulador y anotarlo como "validado en simulador".
