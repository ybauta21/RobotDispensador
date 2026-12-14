# 08. Balanza

## 1. Objetivo

Pesar con precisión y en forma estable cada ADU: driver de HX711 (uno por módulo, decisión 004), mediana con descarte, tara y calibración persistentes, y detección de falla y saturación.

**Al terminar:** la Raspi pesa cualquier ADU y calibra desde la consola.

## 2. Dependencias y referencias

- **Depende de:** 05 (se puede hacer en paralelo con 06 y 07)
- **Hardware:**
  - HX711 y célula del kit (DT en GPIO 32, SCK en GPIO 33; verificar con continuidad, `Relevamiento_Kit`).
  - Peso patrón conocido: 500 g o lo disponible, pesado antes en una balanza de referencia.
- **Referencias:**
  - Spec: §3.1, §5 (`adu.peso`/`tara`/`calibrar`), §8, §6 (`error`)
  - Protocolo detallado: §2.4
  - Prueba de aceptación 26

## 3. Alcance de protocolo

| Tipo | Elementos |
|---|---|
| Órdenes | `adu.peso{adu, muestras?}`, `adu.tara{adu}`, `adu.calibrar{adu, peso_patron_g}` |
| Respuesta | `peso_g` (1 decimal), `estable`, `dispersion_g`, `muestras_validas` |
| Eventos | `error{componente:"hx711", codigo:"hx711_sin_respuesta"|"balanza_saturada", adu}` |
| Motivos | `balanza_inestable` (tara o calibración sin lectura estable) |
| Parámetros | `muestras_lectura`, `ventana_estable_g`, `limite_anomala_g`, `reposo_pesada_ms` |
| Estado | `peso_g` y `estable` (última lectura estable) por ADU |

## 4. Tareas

### Firmware: lógica (`argos_core/balanza`)
- [ ] Lectura = mediana de n muestras.
  - Descartar las que se apartan de la mediana más que `limite_anomala_g`.
  - Estable si las restantes caben en `ventana_estable_g`.
  - Dispersión = desvío estándar de las válidas.
- [ ] Conversión: `(crudo − tara) / escala`, con tara y escala por ADU en `argos_cal`.
- [ ] `adu.tara`: lectura de 20 muestras; si no es estable → `balanza_inestable`.
- [ ] `adu.calibrar`: escala = (crudo − tara) / `peso_patron_g`. Valida que sea positiva y razonable.
- [ ] Saturación: crudo en ±(2²³ − 1), o encima del máximo de la célula configurada → `error` + `balanza_saturada`.
- [ ] Muestreo de fondo cada ~100 ms de todas las ADU (para la vigilancia del plan 17). `adu.peso` usa sus propias muestras.
- [ ] Regla §8: no pesar con el motor o el solenoide de esa ADU activos (consulta al HAL de salidas). Por ahora se registra; se aplica en los planes 14 y 15.

### Firmware: driver (`BalanzaHx711`)
- [ ] Driver sobre una librería HX711 estándar (DT en GPIO 32, SCK en GPIO 33): espera a que DT esté en bajo (listo) y lee 24 + 1 pulsos.
  - Ganancia 128, canal A.
  - Timeout de 200 ms → `hx711_sin_respuesta`, sin bloquear el ciclo principal.
  - El driver de SCK común (N DT en paralelo) queda solo para la variante de varias ADU por módulo.
- [ ] Desactivar interrupciones solo durante cada pulso (< 50 µs; el HX711 se apaga si SCK queda alto más de 60 µs).

### Simulador
- [ ] Balanza virtual: peso = casete + unidades × peso unitario + ruido gaussiano (σ configurable).
- [ ] `sim balanza.peso adu=1 g=574.3`, `falla.hx711 adu=1`, `falla.saturada adu=1`.

### Raspi
- [ ] Consola:
  - `peso adu=1 [muestras=20]`;
  - `tara adu=1`;
  - `calibrar adu=1 g=500`;
  - `peso monitor adu=1` (lectura cada 1 s, con gráfico de texto de la dispersión).

## 5. Pruebas automáticas

**Firmware:**
- Mediana con valores atípicos.
- Ventana estable e inestable.
- Conversión con tara y escala.
- Saturación.
- Un DT sin respuesta no bloquea a los otros (con un HX711 virtual).

## 6. Validación manual

**Preparación:**
- Célula montada sobre una base firme, sin vibraciones.
- `config muestras_lectura=5 ventana_estable_g=0.5`.

| # | Acción | Resultado esperado | ✔/✘ | Notas |
|---|---|---|---|---|
| 1 | Sin nada sobre la célula: `tara adu=1` | `ok` | | |
| 2 | `peso adu=1` | `peso_g` ≈ 0,0 (±0,5) y `estable: true` | | |
| 3 | Apoyar el patrón: `calibrar adu=1 g=<patrón>` | `ok` con `factor` | | |
| 4 | `peso adu=1` | El valor del patrón ±0,5 g | | |
| 5 | Pulsar EN y repetir el 4 | Mismo valor: tara y escala persistidas | | |
| 6 | Prueba 26: `peso adu=1 muestras=5` 20 veces con el patrón quieto | Dispersión entre lecturas dentro de 0,5 g. Anotar el mínimo, el máximo y el desvío | | |
| 7 | `peso adu=1 muestras=50` | `dispersion_g` informada; `muestras_validas` ≥ 45 | | |
| 8 | Tocar la célula con el dedo durante la lectura | `estable: false` o descarte de las muestras atípicas | | |
| 9 | `tara adu=1` mientras se mueve el patrón | `error` + `balanza_inestable` | | |
| 10 | Desconectar el DT del HX711 | `error{codigo:"hx711_sin_respuesta", adu:1}`. `ping` sigue respondiendo y no se cuelga | | |
| 11 | Reconectar | Vuelven las lecturas normales | | |
| 12 | Presionar la célula por encima de su capacidad (con cuidado y sin superar el 120 %) | `error` + `balanza_saturada`, o lectura alta coherente. Anotar el comportamiento | | |
| 13 | `peso monitor adu=1` durante 30 minutos con el patrón quieto | Deriva < 1 g. Anotar la temperatura ambiente | | |
| 14 | Simulador: `sim balanza.peso`, `falla.hx711` | Mismo comportamiento que en los pasos 4 y 10 | | |

**Registro:** `docs/planes/validaciones/08_<fecha>.md`, con la tabla de las 20 lecturas.

## 7. Terminado cuando

Los 14 pasos pasan. La prueba 26 queda aprobada con la célula del kit; se repite con la de 5 kg de la ADU-L.

## 8. Pendientes y riesgos

- La célula del kit puede no ser la de 5 kg de la ADU-L. Los resultados de dispersión no se trasladan.
- Resolución de la célula de 1 kg con unidades de unos 5 g (fentanilo): medir cuando esté disponible (§12.10, B7).
