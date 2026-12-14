> Conversión automática a Markdown de `ARGOS_Especificacion_Funcional_Software_v2.3.docx` (11/12/2026). El .docx es la fuente oficial; ante duda, consultarlo. CONFIDENCIAL.

ARGOS

Especificación funcional de software

Aplicación del dispensador y portal web

Versión 2.3  |  10 de diciembre de 2026

Synexia  |  Proyecto Argos  |  Responsable de producto: Gastón Duarte

Confidencial. Se entrega bajo acuerdo de confidencialidad.

Documento hermano: Especificación de firmware del módulo de cajón v1.5, que gobierna todo lo que ocurre dentro del equipo.

# 1. Alcance del encargo

Este documento especifica el software de Argos: la aplicación que corre en el dispensador y el portal web que la acompaña. Define los flujos de usuario, las pantallas, los mensajes, la lógica de negocio y las reglas operativas que el sistema debe implementar.

## Qué se entrega

- Un backend con su base de datos, que mantiene usuarios, pacientes, catálogo de presentaciones, inventario y un registro inmutable de toda operación.

- La aplicación del dispensador: las pantallas de las secciones 7 a 14, corriendo en una Raspberry Pi con pantalla táctil, una por carro.

- El portal web de gestión, informes y administración.

- La integración con los módulos de cajón, según la Especificación de firmware v1.5.

## Primer objetivo

Un carro con tres unidades de dispensación funcionando en una instalación de validación, con el flujo clínico completo: retiro, devolución, reposición y auditoría.

## Queda fuera de este encargo

- El firmware del módulo de electrónica del cajón. Lo especifica el documento hermano y lo desarrolla un programador externo.

- El diseño mecánico y eléctrico del equipo.

- Los modelos de predicción de consumo. La sección 19 define qué se promete y qué datos hay que registrar para hacerlos posibles más adelante; no son parte de esta entrega.

## Cómo se trabaja sin el equipo

El firmware incluye entre sus entregables un simulador del módulo de cajón para PC, que implementa el mismo protocolo. La aplicación se construye y se prueba contra ese simulador, de modo que el desarrollo del software no depende de que el hardware esté disponible.

# 2. El sistema en una página

| Parte | Qué es | Qué hace |
|---|---|---|
| Backend y portal web | Base de datos y aplicación web, en la nube. | Usuarios, catálogo, inventario consolidado, informes, alertas y registro inmutable. |
| Controlador | Raspberry Pi con pantalla táctil, una por carro. | Corre la aplicación. Decide qué se entrega, a quién y cuándo. Envía órdenes a los módulos y recibe sus eventos. Es lo que especifica este documento. |
| Módulo de cajón | Un ESP32 por cajón. | Ejecuta las órdenes sobre el hardware del cajón: motores, cerraduras, luces, balanzas y sensores. Lo especifica el documento hermano. |
| ADU | Unidad de dispensación. Hasta 6 por cajón, 3 en el prototipo. | Contiene una sola presentación, a granel, dentro de un casete removible. |

Regla de frontera: el firmware no conoce drogas, pacientes, usuarios ni permisos. Solo conoce posiciones físicas, gramos y tiempos. Toda decisión clínica y de autorización la toma la aplicación, que es la que este documento especifica.

## 2.1 Puntos de acceso

- Dispensador con pantalla táctil, en el block quirúrgico: operación clínica.

- Portal web: gestión, informes, administración y validaciones diferidas.

Toda acción genera un registro inmutable con marca de tiempo real y turno lógico asociado.

# 3. Cómo dispensa el equipo

Esta sección describe el comportamiento físico del equipo. Conviene leerla antes que los flujos de usuario, porque de ella salen casi todas las reglas de las pantallas.

## 3.1 La unidad de dispensación (ADU)

El carro tiene varios cajones. Cada cajón contiene hasta seis ADU. Cada ADU contiene una sola presentación: una ADU es de fentanilo, otra de propofol. Las ampollas van sueltas a granel dentro de un casete removible.

Las ADU vienen en cuatro tamaños según la presentación: S, M, L y XL. Cada ADU tiene una carga máxima configurada, que depende de su tamaño y de la presentación que contiene.

Los cajones son monofamilia: todas las ADU de un cajón pertenecen a la misma familia de color. Esto permite que la luz del frente del cajón tenga un color con significado.

## 3.2 La secuencia de entrega

Un motor hace girar un tambor. Cada vuelta completa saca una ampolla del casete y la deja en el puerto de retiro. Una vuelta dura unos 4,3 segundos.

El cajón no se abre para que el tambor trabaje. El tambor despacha con el cajón cerrado, y el cajón se habilita recién cuando la primera ampolla ya está esperando en el puerto.

| Paso | Qué pasa |
|---|---|
| 1 | Confirmado el pedido, el módulo del primer cajón gira el tambor de la primera ADU con el cajón cerrado. La luz del puerto queda fija: está despachando. |
| 2 | La ampolla llega al puerto. La luz del puerto pasa a titilar: hay una ampolla esperando. |
| 3 | Recién ahora se habilita la cerradura del cajón. Las luces ocultas en el frente del cajón se encienden titilando en el color de la familia de ese cajón, y la pantalla muestra cuál es (sección 3.3). |
| 4 | El usuario abre el cajón. No hay resorte: el cajón no salta, lo abre el usuario. Al abrirse, la luz del frente se apaga y la atención queda en la luz del puerto. |
| 5 | El usuario retira la ampolla. Si quedan más de la misma ADU, la siguiente sale con el cajón abierto: no hay que cerrar y volver a abrir. |
| 6 | Si el pedido sigue en otra ADU del mismo cajón, se despacha de izquierda a derecha visto de frente, siempre con el cajón abierto. |
| 7 | Terminado el cajón, el usuario lo cierra y, si el pedido continúa en otro cajón, se repite desde el paso 1. |

El cajón se abre hasta un tope mecánico, a unos 110 mm: lo suficiente para alcanzar los puertos de retiro, no para acceder a los casetes. El tope solo se libera para reponer.

### Qué cuenta como una ampolla entregada

Una ampolla se considera entregada cuando se cumplen tres cosas: el tambor completó su vuelta, el sensor del puerto detectó la llegada, y el sensor detectó el retiro dentro del tiempo de espera configurado. El valor inicial de esa espera es de 60 segundos, y en la primera ampolla incluye el tiempo que el usuario tarda en abrir el cajón.

- Si la ampolla no se retira dentro de ese plazo, el pedido queda parcial y esa ampolla figura como "en el puerto, sin retirar".

- Si se retira después, eso se registra aparte como retiro tardío, con su propia marca de tiempo. La ampolla no se pierde del registro.

La balanza no interviene en la confirmación de cada entrega. Sus funciones son otras y están en la sección 3.6.

## 3.3 Cómo se le indica al usuario qué cajón abrir

Los cajones no llevan número impreso en el frente: un carro de quirófano con números pintados afuera se ve peor y además obliga al usuario a traducir un número a una posición física.

En su lugar, la pantalla dibuja el carro de frente, con sus cajones, y resalta el que se tiene que abrir con una animación corta de apertura. El dibujo se genera de la configuración del carro —cuántos cajones y de qué alto—, no es una foto: así sirve para cualquier carro sin mantener imágenes por modelo.

- El cajón resaltado se dibuja en el color de la familia de ese cajón, el mismo que titila en su frente. La pantalla y el equipo dicen lo mismo de dos maneras.

- La animación es corta y se repite mientras el cajón siga cerrado. Al abrirse, el dibujo pasa a mostrarlo abierto y se queda quieto.

- Los cajones se numeran internamente de 1 a n, de arriba hacia abajo. Ese número no se imprime en el producto, pero sí aparece en el registro, en los informes y en la pantalla de diagnóstico, donde hace falta nombrar la posición sin ambigüedad.

## 3.4 Un cajón abierto por vez

Cuando un pedido abarca drogas de dos cajones, se abre uno solo a la vez.

- Mientras el usuario retira del primer cajón, el módulo del segundo deja su primera ampolla lista en el puerto, con el cajón cerrado.

- Al cerrarse el primero, el segundo se habilita de inmediato, ya con la ampolla esperando: el usuario no espera los 4,3 segundos del giro.

- Si el usuario cierra un cajón con ampollas todavía pendientes de esa ADU, la siguiente queda en el puerto y el cajón se vuelve a habilitar, con su luz y su mensaje.

## 3.5 El pedido es por presentación, no por ADU

Una misma presentación puede estar en varias ADU del carro. El usuario pide una droga y una cantidad; el sistema decide de qué ADU sale cada ampolla.

- Si una ADU se queda sin entregar y quedan otras con la misma presentación, el sistema pasa a la siguiente automáticamente.

- Un pedido de 3 ampollas puede resolverse sacando 2 de una ADU y 1 de otra. En pantalla sigue siendo "Fentanilo 3 de 3".

- Solo cuando no queda ninguna ADU con esa presentación capaz de entregar, el sistema informa que la droga no está disponible.

El usuario no ve posiciones de ADU. Sí ve qué cajón abrir, porque lo tiene que abrir él: si el pase automático lleva el pedido a otro cajón, la pantalla lo dice y la luz de ese cajón se enciende.

El stock se lleva en dos niveles a la vez, y los dos importan:

| Nivel | Qué es | Para qué sirve |
|---|---|---|
| Por presentación | La suma de todas las ADU que contienen esa presentación. | Es lo que ve el usuario clínico y lo que decide si puede pedir esa droga. "Sin stock" es una condición de este nivel. |
| Por ADU | Las unidades que quedan en cada casete. | Es lo que ve farmacia y lo que dispara el aviso de reposición. Se repone un casete, no una presentación. |

Los dos niveles son necesarios: con tres ADU de fentanilo, dos vacías y una llena, el total de la presentación puede dar "normal" mientras hay dos casetes esperando reposición. Por eso los umbrales Normal, Bajo y Crítico se evalúan por ADU, y además existe un aviso de nivel crítico para la presentación entera.

## 3.6 Qué hace la balanza

Cada casete se apoya sobre una célula de carga. La balanza no confirma cada entrega; eso lo hacen el microswitch del tambor y el sensor del puerto. Sus funciones son cuatro:

- Verificar la carga declarada al insertar el casete, con la tapa frontal puesta.

- Confirmar que el casete quedó vacío.

- Vigilar en reposo: si el peso cambia sin que haya una entrega en curso, se levanta una alarma de integridad.

- Dar una tendencia de inventario, no una confirmación por ampolla.

Por qué: con la pila de ampollas en varias capas, parte del peso descansa sobre piezas fijas, así que el salto de peso de una sola entrega no es confiable. El cierre de inventario se hace por casete: cuando el casete queda vacío, las entregas contadas tienen que coincidir con la carga declarada.

Abrir y cerrar el cajón mueve la lectura de la balanza entre 5 y 12 gramos, y en algunos casos bastante más, sin que salga nada. Como con este flujo el cajón se abre en cada retiro, la aplicación no levanta alarma de peso si hubo un movimiento del cajón en los 10 segundos previos. El firmware informa en cada aviso de peso cuánto tiempo pasó desde el último movimiento del cajón.

Contra una extracción forzada quedan la alarma de tambor movido sin orden y el registro de aperturas de cajón, que no dependen de la balanza.

## 3.7 Lo que el usuario clínico no ve

El anestesista no toca casetes, no conoce posiciones de ADU y no tiene la llave de nada. Pide una droga y una cantidad, abre el cajón que se le indica y retira ampollas del puerto. Toda la mecánica queda del lado del equipo.

# 4. Turnos y vigencia de los pacientes

El sistema opera con tres turnos diarios. Cada evento registra dos valores de tiempo a la vez:

- Marca de tiempo real: fecha y hora exacta del evento. Es el registro legal, inmutable.

- Turno lógico: el turno al que pertenece el evento según la tabla. Se usa para estadísticas, listas e informes.

| Turno | Horario | Convención de fecha |
|---|---|---|
| Mañana | 08:00 a 14:00 | Fecha del día calendario |
| Tarde | 14:00 a 20:00 | Fecha del día calendario |
| Noche | 20:00 a 08:00 | Fecha del día de INICIO (la noche del 2 de mayo abarca la madrugada del 3) |

Los turnos y sus horarios son configurables por institución (sección 12.3).

## 4.1 Vigencia de un paciente

Un paciente es seleccionable mientras esté vigente. La vigencia depende de si tiene retiros o no, y no del turno:

| Situación del paciente | Cuánto permanece seleccionable |
|---|---|
| Tiene al menos un retiro a su nombre | 12 horas contadas desde el primer retiro |
| Ingresado, sin retiros todavía | 48 horas contadas desde que se lo ingresó |

- Un paciente con retiros no puede darse de baja de la lista.

- La ventana de 12 horas se cuenta desde el primer retiro, no desde el ingreso ni desde el último retiro. Un retiro complementario a las 11 horas no la extiende.

- Vencida la vigencia, el paciente deja de aparecer en la lista de selección. Sus registros no se tocan: siguen en el histórico y en los informes.

La ventana de 48 horas para pacientes sin retiros permite cargar la lista del día siguiente por adelantado, y cubre la cirugía que se suspende y se reprograma. La de 12 horas acompaña una jornada larga: un paciente iniciado a las 09:00 sigue disponible a las 20:00 para retiros complementarios, sin importar que haya cambiado el turno.

## 4.2 Reingreso y continuación de cirugía

Si una cirugía se prolonga más allá de la vigencia del paciente, el anestesista lo vuelve a ingresar.

Cuando el reingreso ocurre dentro de las 6 horas siguientes al vencimiento de un paciente que estuvo activo, el sistema pregunta si continúa la misma cirugía:

| ARGOS │ Continuación de cirugía |
|---|
| Este paciente tuvo una cirugía iniciada el [fecha] a las [hora]. /  / ¿Continúa la misma cirugía? /  / [ Sí, es la misma cirugía ] / [ No, es una cirugía nueva ] |

- Si responde que sí, el nuevo ingreso queda asociado al primero y los dos tramos se consolidan como un único episodio quirúrgico.

- Si responde que no, o si el reingreso ocurre pasadas esas 6 horas, se abre un episodio nuevo y no se pregunta nada.

Por qué una ventana de 6 horas: pasado ese plazo, que el mismo paciente vuelva a estar en el block es casi siempre una cirugía distinta, y preguntarlo convierte la pregunta en un trámite que se responde sin leer.

# 5. Usuarios y roles

El sistema define 7 tipos de usuario. Un mismo usuario puede tener varios roles asignados; al autenticarse, si tiene más de uno, el sistema le pide que elija con cuál va a operar en esa sesión. El registro guarda en todo momento el rol activo con el que se realizó cada acción.

| ID | Tipo | Dispensador | Portal web |
|---|---|---|---|
| A | Anestesista staff | Sí | No |
| B | Anestesista coordinador / Nurse de block | Sí | Sí — retiros, stock y carga de pacientes por archivo |
| C | Anestesista jefe / Secretario administrativo | Sí | Sí — acceso completo |
| D | Economato / Farmacia | Sí | Sí — solo stock |
| E | Administrador institucional | Sí | Sí — acceso completo |
| F | Soporte técnico Argos | Sí — con autorización de E | Sí — con autorización de E, sin datos clínicos |
| G | Enfermero de anestesia | Sí | No |

La asignación de roles a personas la edita el servicio (usuarios B, C y E según la sección 12.2).

## 5.1 Datos del usuario

- Cédula de identidad — obligatorio, es la base del PIN inicial

- Nombre y apellido

- Correo electrónico — para alertas y notificaciones

- Celular — para notificaciones por SMS en una versión futura

- Número de Caja Profesional — opcional, solo usuarios médicos

- Rol o roles asignados

## 5.2 Autenticación

Tres métodos, en orden de prioridad:

- Reconocimiento facial — método principal. La cámara detecta al usuario al acercarse, lo identifica y muestra pantalla de confirmación. Manos libres.

- Huella dactilar — alternativa si el reconocimiento facial no está disponible o falla.

- PIN de 4 dígitos — último recurso. PIN inicial: los primeros 4 dígitos de la cédula.

Los dos métodos biométricos dependen del pendiente legal 7 (sección 20.1): el tratamiento de datos biométricos en Uruguay todavía no está resuelto con el estudio jurídico. El PIN tiene que funcionar de forma autónoma y completa, de modo que el sistema sea operable aunque la biometría quede para una etapa posterior.

### Reglas del PIN

- Se almacena siempre hasheado, nunca en texto plano.

- En el primer ingreso el sistema solicita cambio de PIN; el usuario puede mantener el mismo.

- 5 intentos fallidos consecutivos bloquean al usuario.

- El bloqueo lo levanta el Coordinador, el Jefe, el Administrador o el soporte de Argos.

- El Administrador puede resetear el PIN: vuelve a los 4 dígitos de la cédula y se notifica al usuario por correo.

### Tarjeta RFID

Se contempla como método adicional. Pendiente de evaluación de costo y complejidad; no es parte de esta entrega.

## 5.3 Cámara y registro fotográfico

El dispensador tiene una cámara integrada en la pantalla, con dos funciones: el reconocimiento facial, y el registro fotográfico de sesión — varias fotos durante cada sesión de operación, asociadas al usuario, fecha, hora y turno. Ante un retiro cuestionado, ese registro permite verificar quién operó el equipo.

También sujeto al pendiente legal 8 (sección 20.1).

# 6. Catálogo de presentaciones y asignación

Ningún peso, medida ni nombre de droga va escrito dentro del software. Todo es configurable por la institución, de modo que un cambio de presentación o de proveedor se resuelva en una pantalla y no en una actualización del sistema.

La configuración vive en dos tablas separadas. Una misma presentación ocupa varias ADU: si el peso se cargara por ADU habría que repetirlo tantas veces como ADU la contengan, con la certeza de que algún día van a divergir.

## 6.1 Catálogo de presentaciones

Una fila por presentación comercial, independiente de dónde esté cargada.

| Campo | Para qué sirve |
|---|---|
| Droga y concentración | Identificación clínica. Es lo que ve el usuario en pantalla. |
| Laboratorio y presentación | Distingue dos ampollas de la misma droga con pesos distintos. |
| Peso unitario | Lo usa el controlador para verificar la carga declarada de un casete y para estimar el inventario. No se envía al firmware: el módulo no conoce pesos de presentaciones. Se obtiene por calibración en el equipo, no se tipea. |
| Tolerancia | Desviación aceptada al verificar una carga antes de declarar que no coincide. Sin esto, la variación normal del vidrio entre lotes dispara falsas alarmas. |
| Diámetro y largo | Validación de compatibilidad con el chasis. No interviene en el conteo. |
| Chasis compatible | S, M, L o XL. El sistema rechaza una asignación imposible antes de que alguien cargue un casete que no entra. |
| Familia de color | Código AS/NZS 4375 / ISO 26825, para el LED del puerto y las etiquetas en pantalla. |
| Carga máxima por ADU | Tope de unidades que admite el casete de cada tamaño de ADU para esa presentación. La carga declarada no puede superarlo. Para la ADU-L de propofol son 20 unidades, en dos capas. |
| Estado | Activa o inactiva. Una presentación inactiva no se puede asignar a una ADU nueva, pero sus registros históricos se conservan. |

## 6.2 Asignación

Una fila por ADU: qué presentación del catálogo contiene, en qué carro y en qué cajón. Nada más. El peso, la tolerancia y el color los hereda del catálogo, así que un cambio en el catálogo alcanza a todas las ADU que lo usan.

## 6.3 Calibración del peso en el equipo

El peso unitario no se carga a mano. Lo mide el propio equipo, en farmacia, una vez por presentación y cada vez que cambia el lote.

Las ampollas se cargan de a una y el sistema pesa después de cada una. Así obtiene n pesos individuales, y de ellos el peso unitario y su dispersión real. Pesar las n juntas y dividir daría el promedio pero ninguna dispersión, y la dispersión es justamente el dato que define la tolerancia.

| Paso | Qué pasa |
|---|---|
| 1 | El casete se monta vacío, con la tapa frontal puesta, y se tara. La tapa tiene que estar puesta para que la pila apoye entera sobre el casete y no sobre el tambor. |
| 2 | El operador va dejando las ampollas de a una. No confirma cada una: el sistema detecta cada incorporación por el salto de peso y las cuenta solo. |
| 3 | Al terminar, la pantalla muestra cuántas contó. El operador confirma únicamente ese número. |
| 4 | El sistema calcula el peso unitario y la dispersión, y los envía al Administrador junto con una tolerancia propuesta. |

El operador de farmacia confirma la cantidad y nada más. El peso y la dispersión se muestran como información, no como algo a aprobar: pedirle que valide un peso sobre el que no tiene forma de opinar es pedirle que apriete "sí" sin mirar.

La tolerancia la aprueba el Administrador al crear la versión del catálogo (sección 6.4), que es el rol que sí tiene por qué entenderla.

## 6.4 Versionado del catálogo

Cada cambio en el catálogo crea una versión nueva con fecha, autor y motivo. Los registros históricos siguen apuntando a la versión vigente el día del evento.

Esta regla no es opcional: si al reconfigurar un peso se recalculara el histórico, todo registro anterior pasaría a leerse con un dato que no era el de ese momento, y la auditoría del sistema se cae entera. El catálogo se versiona, nunca se sobrescribe.

## 6.5 Reglas operativas

- Cambiar la presentación asignada a una ADU exige vaciarla y tararla primero. No se cambia la droga con stock adentro.

- El cambio de catálogo lo ejecuta el Administrador institucional y queda registrado como acción crítica: está modificando la regla que define si el conteo es confiable.

- Una ADU cuya presentación cambió de peso queda marcada para recalibración antes de volver a operar.

# 7. Flujo de ingreso

## Pantalla L1 — Identificación

| ARGOS │ Pantalla de inicio |
|---|
| Bienvenido a Argos /  / Identifíquese con su rostro, huella o PIN /  / [ Usar huella ] / [ Usar PIN ] /  / * La cámara se activa automáticamente al detectar presencia |

## Pantalla L2 — Confirmación facial

| ARGOS │ Reconocimiento facial |
|---|
| Dr. [Nombre Apellido] / Identificado por reconocimiento facial /  / ¿Es usted? /  / [ Sí, soy yo ] / [ No, usar otro método ] |

## Pantalla L3 — Primer ingreso

| ARGOS │ Primer acceso |
|---|
| Bienvenido/a, [Nombre Apellido]. / Es su primer acceso al sistema. /  / Su PIN inicial son los primeros 4 dígitos de su cédula. / Puede mantenerlo o cambiarlo ahora. /  / [ Cambiar PIN ] / [ Mantener PIN ] |

## Pantalla L4 — Selección de rol

Solo aparece si el usuario tiene más de un rol asignado.

| ARGOS │ Selección de rol |
|---|
| Bienvenido/a, [Nombre Apellido]. / ¿En qué rol va a trabajar hoy? /  / [ Anestesista ] / [ Coordinador ] /  / * Se muestran solo los roles asignados al usuario |

## Pantalla L5 — Validación pendiente de enfermería

Si el usuario tiene retiros hechos por enfermería pendientes de validación, esta pantalla aparece ANTES del menú principal, inmediatamente después del ingreso.

| ARGOS │ Validación pendiente |
|---|
| Dr. [Nombre Apellido] — Turno Mañana — 08:00 a 14:00 /  / Tiene [X] retiro(s) hechos por enfermería pendientes de validación. /  / Enfermero      Paciente      Droga        Cantidad   Hora / [Nombre]       [Paciente]    Fentanilo    3 amp      09:42 /  / [ Validar ahora ] / [ Validar después ] |

## Pantalla L6 — Menú principal del Anestesista

| ARGOS │ Menú principal |
|---|
| Bienvenido/a, Dr. [Nombre Apellido] / Turno Mañana — 08:00 a 14:00 /  / ¿Qué desea hacer? /  / [ Retirar medicación ] / [ Devolver medicación ] / [ Ver stock ] |

# 8. Usuario A — Anestesista

## 8.1 Retiro de medicación

### Pantalla R1 — Selección de paciente

Orden de la lista:

- Primero: los pacientes ya atendidos por el médico en la jornada actual (08:00–20:00), en orden cronológico inverso. Se muestran atenuados.

- Después: el resto de los pacientes del turno activo, en orden alfabético por primer apellido.

Los pacientes atenuados son los que ya tienen retiros registrados por cualquier anestesista. El usuario interpreta visualmente que ese paciente ya fue asociado. Si necesita retirar medicación para una cirugía iniciada por un colega, lo busca entre los atenuados.

| ARGOS │ Selección de paciente |
|---|
| Seleccione su paciente /  / Buscar:  [ R________________ ] /  / [atenuado] Rodríguez, Luis    Colecistectomía lap.   Dr. Pérez   08:42 / ────────────────────────────────────────────────────── / Ramírez, Carlos              Hernioplastia inguinal / Rivero, Ana                  Colecistectomía lap. / Rossi, Gabriela              No definido /  / [ Dar de alta paciente nuevo ] /  / * Sin texto en el buscador se muestra la lista completa, en el orden de arriba |

### Búsqueda por tipeo

La lista completa puede tener decenas de pacientes y recorrerla con el dedo en una pantalla táctil es lento. Un campo de búsqueda filtra la lista a medida que se escribe: con la R aparecen Rodríguez, Ramírez, Rivero y Rossi; con RO quedan Rodríguez y Rossi.

- El filtro se aplica sobre apellido y nombre, sin distinguir mayúsculas ni acentos.

- El orden de la lista filtrada es el mismo de la lista completa: primero los pacientes ya atendidos por ese médico en la jornada, después el resto.

- El teclado en pantalla aparece al tocar el campo y se oculta al elegir un paciente.

### Pantalla R2 — Alta de paciente nuevo

| ARGOS │ Alta de paciente |
|---|
| [ ⚡ EMERGENCIA — paciente sin identificar ] /  / ────────────────────────────────────────────── /  / O ingrese los datos del paciente: /  / Cédula de identidad:  [campo] / Nombre:               [campo] / Apellido:             [campo] / Edad:                 [campo] / Peso estimado (kg):   [campo] / Procedimiento:        [campo con autocompletado] /                       (escriba para buscar en el nomenclador) /                       Opción: No definido / Carácter:             [ Coordinada ] [ Urgencia ] /  / [ Confirmar ] / [ Cancelar ] /  / * Al confirmar, el paciente queda asociado y se avanza a la selección de drogas |

Edad, peso estimado y carácter de la cirugía no se usan en la operación diaria: se registran porque son los predictores que hacen posible la sección 19. Casi toda la dosificación en anestesia es por mg/kg; sin el peso, cualquier modelo posterior va a ser flojo. Son tres campos hoy y dos años de datos aprovechables después.

### Pantalla R2-E — Paciente de emergencia

El botón de emergencia va arriba de todo, antes de cualquier dato patronímico, porque es el caso en que nadie sabe quién es el paciente y hay que dispensar ya.

| ARGOS │ Paciente de emergencia |
|---|
| Se creó el paciente de emergencia /  /           EM-261208-1437-01 /  / Puede retirar medicación normalmente con esta identificación. / Los datos reales se asocian después desde el portal o el equipo. /  / Edad aproximada:      [campo]   (opcional) / Peso estimado (kg):   [campo]   (opcional) /  / [ Continuar al retiro ] |

### Reglas del paciente de emergencia

- Formato del identificador: prefijo EM, fecha (AAMMDD), hora (HHMM) y un correlativo de dos dígitos. Se lee en voz alta, se ordena solo, y la hora es justamente lo que permite reencontrarlo después.

- Desde que se crea se comporta como cualquier otro paciente: retiros, devoluciones, retiros complementarios de otro anestesista, todo.

- Aparece en la lista de pacientes marcado como emergencia, para que el colega que sigue lo encuentre.

- Edad y peso son opcionales: en una emergencia se estiman, y un valor estimado sirve más que ninguno. Si no se cargan, quedan vacíos.

- El carácter de la cirugía se marca automáticamente como urgencia: no hay que tipearlo.

La identificación posterior es una vinculación, no una edición. Los retiros quedan registrados contra el número de emergencia y el registro guarda que el paciente se identificó después, quién lo hizo y cuándo. El histórico no se reescribe nunca.

Control asociado: el sistema mantiene una lista de pacientes de emergencia sin identificar y alerta al Jefe a las 48 horas de cada uno. Sin ese control, en un año hay cientos de retiros de estupefacientes contra pacientes anónimos, y eso en una auditoría no se sostiene.

### Pantalla R3 — Selección de drogas

Las drogas se muestran en el orden físico de las ADU, con formato etiqueta: fondo del color AS/NZS 4375 de la familia y texto en negro. Las que no tienen stock aparecen en gris y no son seleccionables.

| ARGOS │ Selección de medicación |
|---|
| Seleccione la medicación para [Nombre Paciente] — [Procedimiento] /  / [AMARILLO] Propofol      [AMARILLO] Etomidato    [AMARILLO] Ketamina / [AZUL]     Fentanilo     [AZUL]     Morfina      [AZUL]     Remifentanilo / [NARANJA]  Midazolam     [GRIS]     Diazepam (sin stock) /  / * Solo las drogas con stock disponible se muestran en color |

### Pantalla R4 — Cantidad

| ARGOS │ Cantidad |
|---|
| ¿Cuántas ampollas de [Droga] desea retirar? /  /    [ 1 ]  [ 2 ]  [ 3 ] /    [ 4 ]  [ 5 ]  [ 6 ] /    [ 7 ]  [ 8 ]  [ 9 ] /    [   ]  [ 0 ]  [ < ] /  / [ Confirmar ] / [ Cancelar ] /  / * Sin límite máximo por droga por paciente. El sistema sí limita por stock disponible. |

### Pantalla R5 — Más medicación para este paciente

| ARGOS │ Continuar pedido |
|---|
| ¿Desea retirar más medicación para [Nombre Paciente]? /  / [ Sí ] / [ No, confirmar pedido ] |

### Pantalla R6 — Confirmación del pedido

| ARGOS │ Confirme su pedido |
|---|
| Por favor confirme su pedido para [Nombre Paciente]: /  / Droga              Cantidad / Fentanilo          3 ampollas / Propofol           2 ampollas /  / [ Confirmar ] / [ Modificar ] |

### Pantalla R7 — Dispensación

El sistema resuelve el pedido droga por droga, siguiendo la secuencia de la sección 3.2. El usuario no confirma cada ampolla: el sensor del puerto detecta que la retiró y el equipo entrega la siguiente. La confirmación se pide una vez por droga, al completarse esa droga del pedido.

La pantalla nunca muestra la posición de la ADU, pero sí el cajón: el usuario lo tiene que abrir él.

Primero el equipo despacha con el cajón cerrado:

| ARGOS │ Preparando — Fentanilo (1 de 2 drogas) |
|---|
| Preparando la medicación… /  / [AZUL] FENTANILO 0,05 mg/mL /  / Aguarde unos segundos. |

Con la primera ampolla ya en el puerto, se habilita el cajón. La pantalla dibuja el carro y anima la apertura del cajón que corresponde, en el color de la familia (sección 3.3):

| ARGOS │ Abra el cajón señalado |
|---|
| ABRA EL CAJÓN SEÑALADO PARA RETIRAR /  /       ┌──────────────────┐ /       │ ▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭ │ /       │ ▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭ │ /       │ ◀════ AZUL ══════╡   ← animado, titilando /       │ ▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭ │ /       │ ▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭ │ /       └──────────────────┘ /  / [AZUL] FENTANILO 0,05 mg/mL /  / Entregadas:  0 de 3        ○  ○  ○ /  / El frente del cajón está titilando en azul. / La ampolla lo espera en el puerto iluminado. |

Abierto el cajón, la luz del frente se apaga y la secuencia continúa sin más intervención:

| ARGOS │ Retirando — Fentanilo |
|---|
| Retire las ampollas del puerto a medida que salen. /  / [AZUL] FENTANILO 0,05 mg/mL /  / Entregadas:  2 de 3 / ●  ●  ○ /  / * La siguiente ampolla sale cuando retire la que está en el puerto / * No cierre el cajón hasta terminar esta droga |

| ARGOS │ Fentanilo entregado |
|---|
| Se entregaron las 3 ampollas de Fentanilo. /  / El pedido continúa con Propofol, en otro cajón. / Cierre este cajón para seguir. /  / [ Confirmar ] |

Mientras el usuario retira de un cajón, el módulo del siguiente ya dejó su primera ampolla en el puerto con el cajón cerrado. Al cerrarse el primero, el segundo se habilita de inmediato y el usuario no espera el giro.

### Estados de excepción durante la entrega

| Situación | Qué muestra y qué hace el sistema |
|---|---|
| La ampolla no se retira del puerto | Vencida la espera configurada, el equipo deja de esperar. Pantalla: "Retire la ampolla del puerto para continuar". El pedido queda parcial y esa ampolla figura como "en el puerto, sin retirar". |
| Retiro tardío | Si la ampolla se retira después de vencida la espera, el sensor lo detecta igual y se registra aparte, como retiro tardío con su propia marca de tiempo. La ampolla no desaparece del registro. |
| El usuario cierra el cajón con ampollas pendientes | La siguiente ampolla queda en el puerto y el cajón se vuelve a habilitar: luz del frente titilando y el dibujo del carro señalándolo otra vez. |
| Vuelta vacía | El equipo reintenta solo, hasta 3 veces. El usuario ve "Acomodando…" sin más detalle. |
| Sin entrega tras los reintentos | El sistema pasa automáticamente a la siguiente ADU con la misma presentación, sin avisar. Solo si no queda ninguna: "Sin stock de [droga]" cuando el peso indica casetes vacíos, o "[Droga] no disponible — avise a farmacia" cuando indica que quedan ampollas, con esa ADU fuera de servicio y alerta. |
| Atasco del tambor | Esa ADU queda fuera de servicio y el sistema continúa el pedido en otra ADU de la misma presentación, sin interrumpir al usuario. Alerta a Coordinador y Jefe. Si no hay otra: "[Droga] no disponible en este momento". |
| Discrepancia entre sensores | Se detiene la entrega, la ADU queda en revisión y se registra el evento con los valores medidos. El pedido queda parcial. |
| Pedido parcial | Pantalla con lo entregado y lo que falta. El registro guarda lo efectivamente entregado, nunca lo pedido. |

Regla de fondo: el sistema registra lo que el equipo midió, nunca lo que se ordenó. Un pedido de 3 que entregó 2 se registra como 2.

### Pantalla R8 — Fin del retiro

| ARGOS │ Retiro registrado |
|---|
| Retiro registrado correctamente. /  / Dr. [Nombre]  │  [Fecha]  │  [Hora]  │  Turno Mañana / Paciente: [Nombre Paciente]  │  [Procedimiento] /  / Fentanilo    3 ampollas / Propofol     2 ampollas /  / ¿Desea realizar otra operación? /  / [ Sí ] / [ No, cerrar sesión ] |

## 8.2 Devolución de medicación

Decisión pendiente (sección 20.3). La Especificación de firmware v1.5 define que la devolución no tiene hardware en el equipo: es un flujo de software. Lo que sigue especifica esa variante. El buzón físico de devolución con celda propia y cámara queda para la v2.

En la v1, el sistema registra la devolución y la institución define el circuito físico de la medicación devuelta — normalmente, entrega a farmacia contra el comprobante que emite el sistema.

### Pantalla D1 — Sin pacientes vinculados

El sistema busca automáticamente los pacientes vinculados al usuario en las últimas 24 horas.

| ARGOS │ Sin pacientes vinculados |
|---|
| ⚠  No se registran pacientes vinculados en las últimas 24 horas. /  / Debe comunicarse con su Coordinador. /  / [ Cerrar sesión ] |

### Pantalla D2 — Selección de paciente

| ARGOS │ Selección de paciente |
|---|
| Seleccione el paciente para el cual desea devolver: /  / García, Juan     Colecistectomía    Fentanilo x3, Propofol x2 / López, María     Apendicectomía     Fentanilo x2 /  / [ Cancelar ] |

### Pantalla D3 — Drogas y cantidades

| ARGOS │ Devolución de medicación |
|---|
| Devolución para [Nombre Paciente] — [Procedimiento] /  / Ingrese la cantidad a devolver de cada droga. / No puede superar la cantidad retirada. /  / Droga          Retiradas    A devolver / Fentanilo      3 amp        [ 3 ]   ← editable / Propofol       2 amp        [ 2 ]   ← editable /  / [ Confirmar ] / [ Cancelar ] /  / * Solo se devuelven ampollas intactas |

### Pantalla D4 — Confirmación y comprobante

| ARGOS │ Devolución registrada |
|---|
| Devolución registrada correctamente. /  / Dr. [Nombre]  │  [Fecha]  │  [Hora]  │  Turno Mañana / Paciente: [Nombre Paciente] /  / Fentanilo    2 ampollas /  / Entregue la medicación a farmacia según el procedimiento / de la institución. Comprobante N.º [XXXX]. /  / [ Imprimir comprobante ] / [ Cerrar sesión ] |

El consumo neto de un paciente es lo retirado menos lo devuelto. Esa es la cifra que alimenta los informes y la predicción, no el retiro bruto.

## 8.3 Ver stock

Solo lectura. Ver sección 9.4.

Argumento clínico: el anestesista puede verificar el stock disponible antes de planificar una anestesia, y así sabe que cuenta con todos los recursos antes de entrar al quirófano.

# 9. Usuario B — Coordinador / Nurse de block

El Coordinador tiene todos los permisos del Anestesista — los flujos de retiro y devolución son idénticos a la sección 8 — más las funciones propias de su rol.

## 9.1 Menú principal

| ARGOS │ Menú Coordinador |
|---|
| Bienvenido/a, [Nombre] — Turno Mañana — 08:00 a 14:00 /  / ¿Qué desea hacer? /  / [ Gestionar pacientes del turno ] / [ Ver retiros del turno ] / [ Ver stock ] / [ Retirar medicación ] / [ Devolver medicación ] |

## 9.2 Gestión de pacientes del turno

| ARGOS │ Gestión de pacientes |
|---|
| Lista de pacientes del turno /  / [atenuado] García, Juan      Colecistectomía   Dr. Pérez   08:42 / Fernández, Carlos            Hernioplastia / Martínez, Ana                No definido /  / [ Agregar paciente ] / [ Modificar paciente ] / [ Cancelar paciente ] /  / * Cancelar solo aparece para pacientes sin retiros registrados |

### Reglas de gestión

- Agregar: en cualquier momento del turno.

- Modificar: se pueden cambiar todos los datos (nombre, apellido, cédula, edad, peso, procedimiento) en cualquier momento. El registro guarda los datos previos y los posteriores a la modificación.

- Cancelar: solo si el paciente NO tiene retiros registrados. El botón no aparece si los tiene.

- Un paciente con retiros puede recibir retiros adicionales, devoluciones y cambios de procedimiento, pero no puede cancelarse.

- Carga masiva por archivo: disponible en el portal web. Cualquier usuario con acceso al portal sube el archivo antes del turno. El formato lo define el desarrollador (pendiente 20.3).

### Identificar un paciente de emergencia

El Coordinador y el Jefe pueden asociar los datos reales a un paciente creado como emergencia (sección 8.1). La operación es una vinculación: los retiros siguen registrados contra el número de emergencia y queda asentado quién identificó al paciente y cuándo.

| ARGOS │ Identificar paciente de emergencia |
|---|
| Pacientes de emergencia sin identificar: /  / EM-261208-1437-01   8 dic 14:37   Dr. Pérez   Fentanilo x4, Propofol x2 / EM-261207-0312-01   7 dic 03:12   Dr. Gómez   Fentanilo x2      ⚠ +48 h /  / Al seleccionar uno: /  / Cédula de identidad:  [campo] / Nombre:               [campo] / Apellido:             [campo] / Procedimiento:        [campo con autocompletado] /  / [ Vincular ] / [ Cancelar ] /  / * Los retiros ya registrados no se modifican: quedan asociados al /   número de emergencia, que a partir de ahora apunta al paciente. |

A las 48 horas de creado, un paciente de emergencia sin identificar genera una alerta al Jefe.

### Pantalla C3 — Agregar paciente

Idéntica a la pantalla R2 de la sección 8.

### Pantalla C4 — Modificar paciente

| ARGOS │ Modificar paciente |
|---|
| Seleccione el paciente a modificar: /  / [lista de pacientes del turno] /  / Al seleccionar, muestra campos editables: /  / Cédula:         [editable] / Nombre:         [editable] / Apellido:       [editable] / Edad:           [editable] / Peso estimado:  [editable] / Procedimiento:  [editable, autocompletado] /  / [ Confirmar ] / [ Cancelar ] |

### Pantalla C5 — Cancelar paciente

| ARGOS │ Cancelar paciente |
|---|
| ¿Confirma la cancelación de [Nombre Paciente] — [Procedimiento]? /  / Esta acción no puede deshacerse. /  / [ Confirmar cancelación ] / [ Cancelar ] |

## 9.3 Ver retiros del turno

| ARGOS │ Retiros del turno |
|---|
| Retiros del Turno Mañana — 3 de mayo de 2026 /  / Hora   Paciente        Procedimiento     Anestesista  Droga      Cant. / 08:42  García, Juan    Colecistectomía   Dr. Pérez    Fentanilo  3 amp / 08:42  García, Juan    Colecistectomía   Dr. Pérez    Propofol   2 amp / 09:15  López, María    Apendicectomía    Dr. Gómez    Fentanilo  2 amp /  / Filtrar por:  [Anestesista ▾]  [Paciente ▾]  [Droga ▾] /  / [ Buscar turno anterior ] /  / * Los turnos anteriores son de solo lectura |

Buscar turno anterior: selector de fecha más turno (Mañana / Tarde / Noche), todo en modo solo lectura.

## 9.4 Ver stock

| ARGOS │ Stock disponible |
|---|
| Stock disponible al [Fecha] [Hora] /  / [AMARILLO] INDUCCIÓN / HIPNÓTICOS / Propofol 20 mL      12 amp    Normal / Etomidato            8 amp    Normal / Ketamina             2 amp    Bajo /  / [AZUL] OPIÁCEOS / Fentanilo            0 amp    Sin stock / Morfina              6 amp    Normal / Remifentanilo        9 amp    Normal /  / [NARANJA] BENZODIAZEPINAS / Midazolam           14 amp    Normal /  / * Solo lectura. Totales por presentación, sumando todas sus ADU. / * El mix de drogas lo define cada institución (pendiente 20.3). |

Esta vista es por presentación, que es lo que le importa a quien va a dispensar. La vista por ADU, con el estado de cada casete, es la del Economato (sección 11.2).

# 10. Usuario C — Jefe / Secretario administrativo

El Jefe tiene todos los permisos del Coordinador más el módulo de informes. Puede retirar y devolver medicación, y validar retiros de enfermería desde el portal web.

## 10.1 Menú principal

| ARGOS │ Menú Jefe |
|---|
| Bienvenido/a, [Nombre] — Turno Mañana — 08:00 a 14:00 /  / [ Ver informes ] / [ Gestionar pacientes del turno ] / [ Ver retiros del turno ] / [ Ver stock ] / [ Retirar medicación ] / [ Devolver medicación ] / [ Validar retiros de enfermería ] /  / * Validar retiros aparece solo si hay pendientes |

## 10.2 Módulo de informes

| ARGOS │ Informes |
|---|
| ¿Qué tipo de informe desea generar? /  / INFORMES PREDEFINIDOS / [ Drogas retiradas por anestesista ] / [ Drogas retiradas por paciente ] / [ Drogas retiradas por tipo de procedimiento ] / [ Promedio de droga X por tipo de procedimiento ] / [ Consumo total por droga ] / [ Devoluciones por anestesista ] / [ Tasa de devolución por droga ] / [ Histórico de stock por droga ] / [ Rotación de casetes ] / [ Trazabilidad por lote ] /  / [ Informe personalizado ] |

Todos los informes trabajan sobre consumo neto (retirado menos devuelto) y lo indican explícitamente. El informe personalizado tiene que permitir cruzar cualquier combinación de las variables que el sistema registra (sección 18).

Trazabilidad por lote: dado un lote, devuelve todas las ampollas dispensadas de ese lote, con paciente, anestesista, fecha y hora. Es el informe que se necesita ante un retiro de plaza o una auditoría, y es la razón de que el lote se cargue al reponer.

### Pantalla J3 — Informe predefinido con filtros encadenados

| ARGOS │ Drogas retiradas por anestesista |
|---|
| Seleccione los filtros: /  / Anestesista:  [Todos ▾]  o seleccione uno / Droga:        [Todas ▾]  o seleccione una / Período:      [Turno ▾] [Día ▾] [Semana ▾] [Mes ▾] [Año ▾] / Fecha:        [selector de fecha] /  / [ Generar informe ] /  / RESULTADO / Anestesista    Droga       Neto      Período / Dr. Pérez      Fentanilo   45 amp    Abril 2026 / Dr. Gómez      Fentanilo   38 amp    Abril 2026 /  / [ Exportar ] |

### Pantalla J4 — Informe personalizado

| ARGOS │ Informe personalizado |
|---|
| Seleccione las variables que desea cruzar: /  / [ ] Anestesista     [ ] Paciente        [ ] Droga / [ ] Procedimiento   [ ] Turno           [ ] Fecha / [ ] Cantidad ret.   [ ] Cantidad dev.   [ ] Consumo neto / [ ] Edad            [ ] Peso            [ ] Carácter (coord./urg.) / [ ] Ventana ret.    [ ] Enfermero       [ ] ADU / posición /  / Período: [fecha inicio] a [fecha fin] /  / [ Generar informe ] / [ Exportar ] / [ Cancelar ] |

Alcance del piloto: si hace falta recortar para la primera instalación, el módulo completo de informes es lo primero que puede salir. Con tres informes predefinidos y exportación a planilla, un cliente con un solo carro queda cubierto. El informe personalizado y los nueve predefinidos entran en la versión siguiente.

# 11. Usuario D — Economato / Farmacia

Es el rol que maneja los casetes. Es también el que tiene la llave mecánica: la llave del casete, única por cliente, la tiene farmacia, no el anestesista.

Cada carro tiene una sola pantalla, así que lo atiende un usuario por vez: mientras alguien repone, nadie dispensa en ese carro. La reposición es una operación corta y programada, y se hace fuera de la actividad quirúrgica.

La ADU que se está reponiendo queda además inoperativa hasta que su carga quede verificada, aunque la sesión de reposición ya haya terminado.

## 11.1 Menú principal

| ARGOS │ Menú Economato |
|---|
| Bienvenido/a, [Nombre] — Turno Mañana — 08:00 a 14:00 /  / ¿Qué desea hacer? /  / [ Reponer casete ] / [ Retirar casete ] / [ Calibrar presentación ] / [ Ver stock ] /  / ⚠  La ADU en reposición queda inoperativa mientras dure la operación. |

## 11.2 Reponer un casete

Lista en orden físico. Las ADU que necesitan reposición se muestran destacadas. El operador puede elegir cualquiera, no necesariamente la sugerida.

| ARGOS │ Reponer casete |
|---|
| Seleccione la ADU a reponer: /  / Pos.  Presentación            Stock     Estado / 1-3   Fentanilo 0,05 mg/mL    0 amp     VACÍA        ← destacada / 1-1   Morfina 10 mg           3 amp     Bajo         ← destacada / 2-1   Propofol 20 mL         10 amp     Normal / 2-2   Etomidato               8 amp     Normal /  / [ Cancelar ] |

### Secuencia de reposición

| Paso | Qué pasa |
|---|---|
| 1 | El operador elige la ADU. El sistema muestra la presentación configurada para esa posición y le pide confirmación visual: es la verificación de que el casete que trae es el que corresponde. |
| 2 | El sistema comprueba si el casete que está puesto todavía tiene ampollas, por el peso y por las entregas contadas. Si las tiene, primero se aplica el procedimiento de la sección 11.3. La traba no se libera: un casete solo se extrae vacío, y esa regla la hace cumplir el equipo. |
| 3 | Confirmado el casete vacío, el sistema abre el cajón del todo —liberando el tope de apertura parcial— y recién entonces suelta la traba del casete. El LED del puerto queda en verde con parpadeo lento mientras la posición está habilitada. |
| 4 | El operador retira el casete vacío e inserta el nuevo, con la tapa frontal de traslado todavía puesta. El sistema detecta la presencia y espera una lectura estable de la balanza. |
| 5 | El sistema pide el lote y la cantidad cargada, y contrasta esa cantidad con el peso. Verifica además que no supere la carga máxima configurada para esa ADU. Si algo no cierra, alarma "carga no coincide" y la ADU no se habilita. |
| 6 | Verificada la carga, el sistema indica retirar la tapa frontal y llevarla a farmacia. La confirma por la baja de peso: tiene que caer exactamente lo que pesa la tapa de ese tamaño de ADU, dato que está en el catálogo. El LED pasa a verde fijo y la ADU queda operativa. |

| ARGOS │ Confirme la carga |
|---|
| ADU 1-3 — configurada para: Fentanilo 0,05 mg/mL 2 mL /  / ¿Es ésta la presentación del casete que va a insertar? /  / [ Sí, continuar ] / [ No, elegir otra posición ] |

| ARGOS │ Carga declarada |
|---|
| Casete insertado en la posición 1-3. /  / Presentación:        Fentanilo 0,05 mg/mL 2 mL /  / Lote:                [ ________ ]   ← obligatorio / Vencimiento:         [ __/____ ] / Unidades cargadas:   [ 58 ]         ← máximo 58 /  / Peso medido: 516,4 g    Peso esperado: 517,0 g  ✓ /  / [ Confirmar ] / [ Cancelar ] |

### Lote y vencimiento

El lote es obligatorio y queda asociado al casete. A partir de ahí, cada ampolla dispensada registra el lote del casete del que salió (sección 18.1). Eso es lo que permite responder la pregunta que hace una auditoría o un retiro de plaza: qué pacientes recibieron medicación del lote X.

- Si se repone un casete de la misma presentación pero de otro lote, es una carga nueva con su propio lote. El sistema no mezcla lotes en un mismo casete.

- Un casete que se retira a medio usar y vuelve después se reingresa como carga nueva, declarando lote y cantidad otra vez.

- El vencimiento se carga junto con el lote. Habilita el aviso a farmacia antes de que una presentación venza dentro del equipo, y evita que un casete próximo a vencer se cargue sin que nadie lo note.

| ARGOS │ Retire la tapa frontal |
|---|
| Carga verificada. /  / Retire la tapa frontal de traslado y llévela a farmacia. /  / El LED del puerto pasa a verde fijo cuando la ADU queda operativa. /  / * La tapa solo se coloca con el casete vacío. Mientras la balanza vea /   ampollas, el sistema indica "no colocar la tapa". |

### Reglas de la tapa frontal

- En farmacia, la tapa se pone ANTES de cargar el casete.

- En la ADU, la tapa solo se puede poner con el casete vacío: con ampollas adentro, la de adelante queda en la garganta, en el camino de la tapa.

- Mientras la balanza vea ampollas, el LED del puerto y la pantalla indican "no colocar la tapa". Con el casete vacío, indican "colocar tapa".

## 11.3 Retirar un casete que todavía tiene ampollas

Pasa con cambios de droga, vencimientos o retiros de stock por parte de farmacia. El procedimiento lo guía el software y también va al manual de uso.

| Paso | Qué pasa |
|---|---|
| 1 | El usuario con permiso elige "retirar casete con ampollas". El sistema informa cuántas hay, según las entregas contadas desde la carga, contrastadas con el peso. |
| 2 | El usuario elige cómo vaciar: a mano con la llave (rápido: abre la tapa del casete, saca las ampollas y cierra), o por el tambor (sin llave, de a una, unos 4,3 segundos por ampolla, retirándolas del puerto una por una). |
| 3 | Al terminar el vaciado a mano, el tambor da dos vueltas sin entrega para confirmar. Si quedó una ampolla en la garganta y no se alcanza desde arriba, la entrega el tambor. |
| 4 | El casete se da por vacío cuando la balanza vuelve al peso del casete solo y el tambor da dos vueltas seguidas sin entregar. Recién ahí se habilita la tapa frontal y se suelta la traba. |
| 5 | Se registra la devolución a farmacia en bloque, con usuario, cantidad y hora. No se pierde la trazabilidad. |

La traba no suelta el casete mientras la balanza vea ampollas. El procedimiento se hace cumplir solo, sin depender de que el usuario lo recuerde.

### Ampolla trabada después del vaciado

Se reintenta con más vueltas. Si persiste, la ADU queda fuera de servicio y se vacía a mano con la llave. Si la ampolla trabada está en la garganta, la tapa frontal no entra, así que no se puede cerrar el casete hasta resolverlo.

## 11.4 Ampolla rota dentro del casete

El casete está sellado, así que el líquido de una ampolla rota queda adentro: la balanza no ve un cambio de peso por la rotura.

### Cómo se detecta

- Al vaciar o cerrar el inventario: el tambor da sus vueltas sin entrega, el puerto está libre, y la balanza no vuelve a la tara del casete. Queda un peso de más, menor que una ampolla, y las entregas contadas son menos que la carga declarada.

- Por aviso del usuario: un botón "ampolla rota / derrame" en pantalla, para informarlo en el momento.

### Qué hace el sistema

- Deja la ADU fuera de servicio.

- Muestra "posible ampolla rota: retirar el casete y enviarlo a farmacia para limpieza".

- Registra el evento con ADU, usuario y hora.

- Indica vaciar a mano con la llave, nunca por el tambor, porque el tambor puede entregar vidrio.

Excepción a la regla de la traba: si el peso de más es menor que una ampolla y se cumplen las dos vueltas sin entrega con el puerto libre, el casete se da por "vacío con residuo" y un usuario con permiso puede liberarlo confirmando en pantalla. Sin esta excepción, un casete con líquido adentro nunca volvería a la tara y quedaría trabado para siempre.

## 11.5 Calibrar una presentación

Es el flujo de la sección 6.3. Lo ejecuta farmacia con el casete vacío y tarado, cargando una cantidad contada de ampollas.

| ARGOS │ Calibrar presentación |
|---|
| Presentación: Fentanilo 0,05 mg/mL 2 mL / ADU: 1-3    Casete vacío y tarado  ✓ /  / Cargue una cantidad conocida de ampollas y confirme: /  / Casete vacío, con tapa frontal puesta, tarado  ✓ /  / Vaya dejando las ampollas de a una. / No hace falta confirmar cada una. /  / Contadas hasta ahora:  14 / ●●●●●●●●●●●●●● /  / [ Terminé de cargar ] /  / ─────────── al terminar ─────────── /  / Conté 20 ampollas. ¿Es correcto? /  / [ Sí, son 20 ]    [ No, corregir ] /  / Peso unitario medido:  5,81 g / Dispersión observada:  ± 0,34 g   (sobre 20 pesadas) /  / Enviado al Administrador para aprobar la versión del catálogo. /  / * El operador solo confirma la cantidad. El peso y la tolerancia /   son información; los aprueba el Administrador. |

# 12. Usuario E — Administrador institucional

Designado por la institución cliente. Tiene acceso total al sistema: es el dueño del sistema dentro de la institución.

## 12.1 Menú principal

| ARGOS │ Menú Administrador |
|---|
| Bienvenido/a, [Nombre] — Turno Mañana — 08:00 a 14:00 /  / [ Gestión de usuarios ] / [ Configuración del equipo ] / [ Catálogo de presentaciones ] / [ Informes y auditoría ] / [ Autorizar acceso de soporte técnico ] / [ Gestionar pacientes ] / [ Ver retiros del turno ] / [ Ver stock ] / [ Retirar medicación ] / [ Devolver medicación ] |

## 12.2 Gestión de usuarios

- Agregar usuario: cédula, nombre, apellido, correo, celular, número de Caja Profesional (opcional) y roles. PIN inicial: los primeros 4 dígitos de la cédula.

- Modificar usuario: todos los campos, incluidos los roles.

- Bloquear y desbloquear: queda registrado quién lo hizo, cuándo y sobre quién.

- Resetear PIN: vuelve a los 4 dígitos de la cédula y se notifica al usuario por correo.

## 12.3 Configuración del equipo

- Asignación de presentación a cada ADU: define qué contiene cada posición. Requiere la ADU vacía.

- Umbrales de stock: valores Normal, Bajo y Crítico, definidos por presentación y evaluados sobre cada ADU que la contiene. Preestablecidos por Argos al instalar, ajustables por la institución. Se configura además el umbral crítico de la presentación entera, que es el que avisa que el block se puede quedar sin esa droga.

- Turnos y horarios: modificables si la institución maneja horarios distintos a los estándar.

- Configuración física del equipo — cantidad de cajones, cantidad de ADU por cajón, parámetros del firmware: EXCLUSIVO del soporte técnico de Argos. El Administrador la ve pero no la modifica. Cualquier cambio se solicita al soporte, que lo ejecuta con autorización y queda registrado.

## 12.4 Catálogo de presentaciones

Alta, modificación y baja de presentaciones, según la sección 6. Toda modificación crea una versión nueva y queda registrada como acción crítica.

## 12.5 Informes y auditoría

- Informes predefinidos y personalizados: idénticos a los del Usuario C.

- Registro de auditoría completo: todas las operaciones del sistema con marca de tiempo real, turno lógico, usuario, rol activo, acción y resultado. Solo lectura. Exportable.

- Registro de accesos de soporte técnico.

- Registro de alarmas de integridad (sección 17.2).

- Registro de versiones del catálogo de presentaciones.

- Registro de pacientes de emergencia y de su identificación posterior.

- Verificación de inventario tras un corte de energía (sección 15).

## 12.6 Autorizar acceso de soporte técnico

| ARGOS │ Autorización de soporte técnico |
|---|
| Estado actual: no hay sesiones de soporte activas. /  / [ Autorizar acceso ] /  / Al autorizar: / Motivo:            [campo de texto] / Duración máxima:   [ 1h ] [ 2h ] [ 4h ] [ 8h ] [ Personalizado ] /  / [ Confirmar autorización ] / [ Cancelar ] /  / * Al confirmar se notifica al equipo de soporte. / * Al vencer el plazo el acceso se revoca solo y se notifica al /   Administrador con la duración real de la sesión. |

# 13. Usuario F — Soporte técnico Argos

Accede por el portal web y por el dispensador, solo con autorización activa del Administrador institucional. Sin acceso a datos clínicos de pacientes.

| ARGOS │ Acceso denegado |
|---|
| No tiene autorización activa para acceder a este sistema. / Comuníquese con el Administrador institucional. /  / [ Cerrar ] |

## 13.1 Menú principal

| ARGOS │ Menú Soporte Técnico |
|---|
| Bienvenido/a, [Nombre] — Soporte Técnico Argos / Acceso autorizado por: [Nombre Administrador] / Tiempo restante: [X] horas [Y] minutos /  / [ Configuración del equipo ] / [ Diagnóstico del sistema ] / [ Actualización de software ] / [ Ver registro de esta sesión ] /  / * Toda acción queda registrada y notificada al Administrador en tiempo real. |

## 13.2 Diagnóstico del sistema

| ARGOS │ Diagnóstico |
|---|
| Estado del sistema — [Fecha] [Hora] /  / Componente                        Estado / Cajón 1 — módulo                  OK   fw 1.4.0 /   ADU 1-1  Morfina                OK /   ADU 1-2  Remifentanilo          OK /   ADU 1-3  Fentanilo              ERROR — balanza sin respuesta / Cajón 2 — módulo                  OK   fw 1.4.0 / Lector biométrico                 OK / Cámara                            OK / Inclinación del carro             OK   1,2° / UPS                               En red — batería 100% / Conectividad backend              En línea / Cola de sincronización            0 eventos pendientes /  / [ Exportar reporte de diagnóstico ] |

## 13.3 Actualización de software

| ARGOS │ Actualización de software |
|---|
| Versión actual:          Argos v1.0.0 / Última versión disp.:    Argos v1.1.2 /  / ⚠  Durante la actualización el equipo queda inoperativo. / Asegúrese de que no haya operaciones clínicas en curso. /  / [ Iniciar actualización ] / [ Cancelar ] /  / * Durante la actualización se notifica al Administrador con el tiempo estimado. / * Al finalizar se notifica la versión instalada. |

# 14. Usuario G — Enfermero de anestesia

El Enfermero tiene los mismos permisos que el Anestesista, con una diferencia fundamental: cada retiro debe indicar el anestesista responsable, y ese retiro requiere validación posterior.

## 14.1 Pantalla adicional al seleccionar paciente

Después de seleccionar el paciente y antes de elegir las drogas:

| ARGOS │ Anestesista responsable |
|---|
| Indique el anestesista responsable de este retiro: /  / [lista de usuarios con rol Anestesista] /  / [ Confirmar ] / [ Cancelar ] /  / * El retiro queda registrado a nombre del anestesista seleccionado, /   para validación posterior. |

La lista sale de los propios usuarios del sistema: los usuarios activos de la institución con el rol Anestesista. No hay una lista paralela que mantener ni cargar. Se ordenan poniendo primero a los que ya operaron en la jornada.

## 14.2 Validación por el anestesista

El anestesista ve los retiros pendientes en la pantalla L5 al ingresar (sección 7). Si elige "Validar ahora":

| ARGOS │ Validar retiros de enfermería |
|---|
| Retiros hechos por enfermería a su nombre, pendientes de validación: /  / Enfermero   Paciente   Droga       Retiradas   A validar      Hora / [Nombre]    [Pac.]     Fentanilo   3 amp       [ 3 ] editable 09:42 / [Nombre]    [Pac.]     Propofol    2 amp       [ 2 ] editable 09:42 /  / Puede modificar la cantidad a validar. / La diferencia entre retirado y validado queda como devolución pendiente. /  / [ Confirmar validación ] / [ Cancelar ] |

## 14.3 Validación por Coordinador o Jefe

Si el anestesista no valida antes del cierre del turno, el Coordinador o el Jefe pueden validar en su nombre. El Jefe puede hacerlo desde el portal web. Toda validación por terceros queda registrada indicando quién validó, en qué carácter y cuándo.

## 14.4 Retiro no validado al cierre del turno

Los retiros que quedan sin validar se registran como pendientes y generan un correo automático al Jefe al día siguiente, con el detalle completo: enfermero, anestesista responsable, drogas, cantidades y turno.

El marco legal de la validación diferida y la responsabilidad médica asociada es el pendiente 6 de la sección 20.1.

# 15. Energía y UPS

El carro lleva una UPS APC Back-UPS Pro BR900MI (900 VA, 230 V, 6 salidas, con AVR), que informa su estado al controlador por USB. El software la vigila y acompaña al usuario en cada escalón.

Decisión de producto: Argos sin energía no se abre por ningún medio. No hay cajón de emergencia ni apertura mecánica con llave. Agotada la UPS, el equipo queda cerrado.

La consecuencia es que el acceso alternativo a la medicación en un corte prolongado es responsabilidad de la institución, y así va escrito en el manual y en la oferta. A cambio, el sistema no tiene ninguna puerta lateral: toda ampolla que sale de Argos salió registrada, sin excepciones. Esa es exactamente la propiedad que hace auditable un sistema de estupefacientes.

| Situación | Qué hace el sistema |
|---|---|
| Corte de red | Cartel visible y aviso sonoro corto: "Equipo funcionando con batería — avisar a mantenimiento". Se sigue dispensando con normalidad. |
| Quedan unos 15 minutos | Alarma: "Batería baja: preparar el método alternativo de entrega". El umbral se toma del tiempo restante que informa la UPS, no del voltaje. |
| Quedan unos 5 minutos | Aviso de apagado inminente. El sistema cierra las operaciones en curso, registra el estado y se apaga de forma ordenada. Cajones y trabas quedan cerrados, como define el firmware. |
| Sin energía | El equipo queda cerrado. El software no interviene y no hay vía de apertura. |
| Vuelve la energía | Antes de rehabilitar las ADU, el sistema verifica el inventario contra las balanzas (sección 15.2). |

## 15.1 Qué muestra el equipo antes de apagarse

La última pantalla antes del apagado ordenado es explícita, porque es lo único que el personal va a tener:

| ARGOS │ Apagado inminente |
|---|
| ⚠  Batería agotada. El equipo se apaga en 5 minutos. /  / Mientras no haya energía eléctrica, Argos no entrega medicación / y no puede abrirse por ningún medio. /  / Utilice el procedimiento alternativo de su servicio. /  / [ Entendido ] |

Las operaciones en curso se cierran, el estado se registra, y el equipo se apaga de forma ordenada. Cajones y trabas quedan cerrados sin corriente, como define el firmware.

## 15.2 Verificación de inventario al volver la energía

Tras un corte, el módulo arranca sin recordar nada: el estado anterior se considera desconocido hasta que el controlador lo vuelve a leer. El sistema pesa todas las ADU y compara contra el peso que tenía registrado antes del apagado.

La comparación se hace en gramos, no en unidades. Convertir a unidades antes de comparar mete el error del peso unitario justo donde se está buscando una diferencia chica, y puede esconder la falta de una ampolla o inventar una que no falta.

- Si todo coincide, las ADU se rehabilitan solas y queda un asiento de verificación. El usuario no ve nada.

- Si hay diferencia, esa ADU no se rehabilita y se levanta una alarma de integridad. Sin vía de apertura durante el corte, una diferencia no es un retiro manual legítimo: es una señal de que alguien accedió por fuera del sistema.

| ARGOS │ Verificación tras corte de energía |
|---|
| Corte del [fecha] de [hora inicio] a [hora fin]. /  / ADU      Presentación     Registrado   Medido     Estado / 1-1      Morfina          324,6 g      324,4 g    ✓ verificada / 2-1      Propofol         558,0 g      557,8 g    ✓ verificada / 1-3      Fentanilo        377,4 g      348,3 g    ⚠ −29,1 g /  / La ADU 1-3 queda fuera de servicio hasta que se revise. /  / Observaciones del responsable: [campo] /  / [ Registrar y avisar al Jefe ] |

## 15.3 Disclaimer del manual y de la oferta

Texto que va al manual de uso y que también se dice en la venta:

Argos es un equipo eléctrico y puede fallar. La UPS da una autonomía acotada y, agotada ésta, el equipo no entrega medicación ni puede abrirse por ningún medio. Se recomienda expresamente que el servicio tenga previsto un mecanismo alternativo de acceso a la medicación para esa situación. Definirlo es responsabilidad de la institución.

Conviene que esto se diga en la venta y no solo en el manual: es una limitación conocida, tiene una contrapartida clara —que no existe ninguna puerta sin registro— y un cliente que se entera después lo vive como un defecto oculto.

# 16. Operación sin conexión

El equipo vive en un block quirúrgico y no puede depender de la red del hospital para entregar una ampolla.

Principio de diseño: la operación clínica nunca depende del backend. El dispensador es autónomo; el backend es el lugar donde los registros se consolidan, se auditan y se informan.

## 16.1 Qué funciona sin conexión

- Ingreso al sistema con cualquiera de los tres métodos de autenticación.

- Retiro completo de medicación, con todas sus reglas.

- Devolución.

- Alta y modificación de pacientes.

- Consulta de stock del carro.

- Reposición, retiro y calibración de casetes.

- Validación de retiros de enfermería del propio carro.

Para que el ingreso funcione sin conexión, cada carro mantiene una copia local de los usuarios activos de la institución —con sus PIN hasheados, roles y plantillas biométricas— que se refresca en cada sincronización. Así cualquier usuario habilitado puede operar en cualquier carro aunque sea la primera vez que lo usa y no haya red.

## 16.2 Qué no funciona sin conexión

| Función | Comportamiento |
|---|---|
| Informes | No disponibles. Pantalla: "Informes disponibles al restablecerse la conexión". |
| Alta y modificación de usuarios | No disponible. Es una operación de administración, no clínica. |
| Cambios en el catálogo de presentaciones | No disponible: el catálogo versionado vive en el backend y tiene que ser consistente entre carros. |
| Carga masiva de pacientes por archivo | No disponible: se hace desde el portal web. |
| Alertas por correo | Se encolan y salen al reconectar, con la marca de tiempo original del evento y una nota de envío diferido. |
| Vista consolidada entre carros | Cada carro muestra solo lo propio mientras está sin conexión. |

## 16.3 Registro local y reconciliación

- Cada carro mantiene un registro local de solo agregado, con número de secuencia propio que no se repite.

- Al reconectar, el carro envía los eventos pendientes en orden. El backend los acepta: son registro legal de algo que ya ocurrió físicamente, no una propuesta.

- El dispensador es la autoridad sobre lo que se dispensó. El backend nunca sobrescribe ni corrige un evento de dispensación.

- Cada evento lleva su marca de tiempo local y una marca de si se registró sin conexión. El carro tiene reloj de tiempo real propio; el firmware no tiene reloj y la fecha la pone el controlador.

### Pacientes creados sin conexión

Un paciente dado de alta sin conexión recibe un identificador local. Al sincronizar, si existe otro paciente con la misma cédula creado en otro carro o en el portal durante la misma ventana, el sistema los marca como posible duplicado y pide al Coordinador que confirme la fusión. Los retiros nunca se pierden: quedan asociados al identificador local hasta que se resuelva.

### Avisos al usuario

- Indicador permanente y discreto del estado de conexión en la pantalla.

- Pasado el umbral configurado sin conexión, aviso persistente: "Sin conexión desde hace [X]. Los registros se están guardando en el equipo."

- Las alertas críticas que no pueden salir por correo se muestran en la pantalla del equipo y quedan destacadas hasta que alguien las reconozca.

# 17. Alertas y mensajes

## 17.1 Alertas de seguridad clínica

| Evento | Destinatario | Canal | Momento |
|---|---|---|---|
| ADU en nivel bajo o vacía | Economato y Farmacia | Correo | Al detectarse. Es el aviso de reposición: se repone un casete, no una presentación |
| Stock crítico de una presentación (suma de sus ADU) | Jefe y Coordinador | Correo | Al detectarse. Avisa que el block se puede quedar sin esa droga |
| Retiro no validado al cierre del turno | Jefe | Correo | Día siguiente |
| Discrepancia al cerrar el inventario de un casete | Jefe y Farmacia | Correo | Al cerrar el casete |
| Diferencia de inventario tras un corte de energía | Jefe | Correo | Al volver la energía |
| Paciente de emergencia sin identificar | Jefe | Correo | A las 48 horas de creado |

## 17.2 Alarmas de integridad

Son las que indican que alguien pudo haber accedido a la medicación por fuera del sistema. Todas dejan la ADU fuera de servicio hasta que se revise, y todas registran ADU, usuario de la última apertura del cajón y hora.

| Alarma | Qué la dispara |
|---|---|
| Peso cambió en reposo | La balanza detecta un cambio mayor al umbral sin que haya una entrega en curso. No se levanta si hubo un movimiento del cajón en los 10 segundos previos: abrir y cerrar el cajón mueve la lectura sin que salga nada. El firmware informa en cada aviso cuánto tiempo pasó desde el último movimiento. |
| Tambor movido sin orden | El microswitch del tambor cambia estando la ADU en reposo. Es la alarma que no depende de la balanza y la que detecta una extracción forzada. |
| Cajón pasó el tope sin orden | El sensor del cajón detecta que pasó el tope de apertura parcial sin que hubiera una orden de apertura total: forzaron el tope o se rompió. También salta con el cable del sensor cortado. |
| Casete retirado sin orden | Se pierde la presencia del casete con la traba puesta, sin una liberación en curso. Detecta también una traba rota la primera vez que alguien levanta el casete sin permiso. |
| Carga no coincide | Al insertar un casete, el peso no cierra con la carga declarada. La ADU no se habilita. |
| Discrepancia entre sensores | El microswitch del tambor y el sensor del puerto no coinciden durante una entrega. |
| Cajón abierto sin orden | El microswitch del cajón detecta una apertura sin orden previa del sistema. |
| Posible ampolla rota | Al cerrar el inventario queda un peso de más menor que una ampolla, con entregas contadas por debajo de la carga declarada. |

Estas alarmas son el corazón del valor del producto: son la diferencia entre un armario con llave y un sistema de trazabilidad. Ninguna puede quedar solo en pantalla: todas van al registro inmutable y generan notificación.

## 17.3 Alertas de validación de enfermería

| Evento | Destinatario | Canal | Momento |
|---|---|---|---|
| Retiros pendientes de validar | Anestesista | Correo | Cada 2 horas mientras haya pendientes |
| Retiro sin validar al cierre | Jefe | Correo | Día siguiente |

## 17.4 Alertas operativas

| Evento | Acción del sistema |
|---|---|
| ADU en reposición | Esa ADU queda inoperativa; el resto del equipo sigue funcionando. |
| ADU fuera de servicio por atasco | Pantalla con la droga no disponible; se ofrece otra ADU de la misma presentación si existe. Alerta a Coordinador y Jefe. |
| Inactividad de 10 segundos | Cuenta regresiva visible (5…4…3…) con bordes de alerta. |
| Inactividad de 15 segundos | Cierre forzado de sesión y borrado del proceso en curso. Si hay una entrega a medio hacer, el pedido se cierra como parcial y queda registrado. |
| 5 intentos fallidos de PIN | Bloqueo del usuario y notificación al Coordinador. |
| Carro desnivelado | Aviso en pantalla cuando el carro está inclinado 0,5° o más en contra de la pendiente del casete: esa inclinación afecta el deslizamiento de las ampollas. El acelerómetro va por carro, conectado al controlador. |
| Sin conexión al backend | Indicador permanente; aviso persistente pasado el umbral configurado. |
| Actualización de software iniciada | Notificación al Administrador con tiempo estimado. |
| Acceso de soporte vencido | Revocación automática y notificación al Administrador. |

## 17.5 La inactividad no corre mientras se espera un retiro

Un pedido de diez ampollas lleva más de un minuto sin que nadie toque la pantalla: el usuario está abriendo el cajón y retirando ampollas del puerto. El contador de inactividad de la sección 17.4 no puede cortar la sesión en el medio.

Regla: mientras haya una entrega en curso, la espera de retiro y cada retiro detectado por el sensor del puerto cuentan como actividad. El contador de inactividad empieza a correr recién cuando no hay ninguna entrega pendiente.

## 17.6 Mensajes de operación normal

| Momento | Mensaje |
|---|---|
| Bienvenida tras ingresar | Bienvenido/a, [Nombre] — Turno [Mañana/Tarde/Noche] — [Horario] |
| Durante la entrega | Entregadas: [n] de [N] |
| Confirmación de retiro | Retiro registrado correctamente. [Nombre] │ [Fecha] │ [Hora] │ [Turno] |
| Confirmación de devolución | Devolución registrada correctamente. Comprobante N.º [XXXX] |
| Confirmación de reposición | Casete de [Presentación] en posición [X] registrado correctamente. |
| Fin de reposición | Reposición finalizada. La ADU está operativa. |

# 18. Datos que el sistema registra

Esta sección define qué se guarda en cada evento. Importa por dos motivos: es la base de la auditoría, y es lo único que hace posible la predicción de la sección 19.

Los campos que no se registren desde el primer día no se pueden recuperar después. Dos años de datos sin el peso del paciente o sin la duración del caso son dos años de datos que sirven la mitad.

## 18.1 Por cada evento de dispensación

| Campo | Origen |
|---|---|
| Marca de tiempo real y turno lógico | Sistema |
| Usuario y rol activo | Sesión |
| Paciente y episodio quirúrgico | Selección |
| Si el paciente se creó como emergencia, y si fue identificado después | Alta del paciente |
| Procedimiento, del nomenclador | Alta del paciente |
| Carácter: coordinada o urgencia | Alta del paciente |
| Edad y peso estimado del paciente | Alta del paciente |
| Presentación y versión del catálogo vigente | Catálogo |
| Cantidad pedida y cantidad efectivamente entregada | Equipo |
| Lote del casete del que salió cada ampolla | Carga del casete |
| Carro, cajón y ADU | Equipo |
| Si hubo retiro tardío, con su propia marca de tiempo | Equipo |
| Variación de peso medida | Equipo |
| Anestesista responsable, si el retiro lo hizo enfermería | Pantalla de responsable |
| Si se registró sin conexión | Sistema |

## 18.2 Ventana entre retiros

El sistema no conoce la duración de la cirugía y no la va a conocer. Pedirle al usuario que marque el fin de la cirugía no funciona —nadie va a volver al equipo a marcarlo— y un campo de duración estimada en el momento del retiro produciría un dato inventado. No se pide ninguna de las dos cosas.

Lo que sí se registra, porque el sistema ya lo tiene y no le cuesta nada a nadie, son dos cosas:

- La ventana entre el primer y el último retiro del episodio, calculada al cerrarlo a las 12 horas. No es la duración de la cirugía y no se muestra como tal: es una cota inferior, y solo cuando hubo más de un retiro.

- Si el episodio tuvo un retiro único o varios. Este dato sí es exacto, y dice algo real sobre cómo se dio el caso.

En un episodio con un solo retiro —el caso habitual de quien se lleva toda la medicación al inicio— la ventana queda vacía. Un valor vacío es un valor legítimo y los modelos lo manejan: es preferible a un número inventado.

La duración real, si alguna vez hace falta, sale de integrar con la programación quirúrgica del hospital. Es un elemento de la v3, no algo que se le pide al usuario.

## 18.3 Consumo neto

La variable que alimenta los informes y los modelos es el consumo neto: lo retirado menos lo devuelto, por paciente y por presentación. El retiro bruto está inflado —el anestesista retira tres y usa una— y como dato de consumo no sirve.

## 18.4 Registro inmutable

- El registro es de solo agregado. Una corrección es un asiento nuevo que referencia al anterior; nada se borra ni se edita.

- Cada asiento guarda la versión del catálogo vigente en ese momento, de modo que un cambio de peso posterior no altere la lectura del histórico.

- El registro es exportable íntegro, para auditoría.

El desarrollador define cómo se garantiza la inmutabilidad — encadenamiento de hash, almacenamiento de solo escritura u otro mecanismo. Lo que no es aceptable es una tabla común con una columna de fecha a la que se la llame inmutable.

# 19. Predicción de consumo

Es una funcionalidad de la v3 y se vende como tal: un camino, no una promesa de la v1. Esta sección existe para que el software registre hoy lo que la hace posible mañana, y para que lo que se le diga a un cliente sea cumplible.

## 19.1 Tres niveles, tres dificultades distintas

| Nivel | Qué es | Qué requiere |
|---|---|---|
| Consumo de referencia | Mediana y p90 de cada droga por tipo de procedimiento. "Para una colecistectomía laparoscópica, la mediana es 3 ampollas de fentanilo." | Estadística descriptiva. Una consulta y un percentil. |
| Sugerencia de reposición | Cuándo se va a vaciar cada ADU y cuánto reponer. | Serie de tiempo por presentación. Estadística clásica. |
| Predicción por caso y detección de anomalías | Consumo esperado para un caso concreto; patrones de uso fuera de lo habitual. | Modelos con varias variables. Es el único nivel donde hace falta aprendizaje automático. |

Los dos primeros niveles cubren casi todo el valor que percibe el cliente y no son inteligencia artificial: son análisis de datos. Conviene nombrarlos así, tanto en la venta como en el pliego de contratación.

## 19.2 A partir de cuándo

Con un block de unas 700 cirugías al año —el caso de referencia— la distribución de procedimientos es de cola larga: el más frecuente se lleva el 10 a 13 % del volumen, los cinco primeros cerca de la mitad, y hay decenas de procedimientos con dos o tres casos al año que nunca van a poder modelarse.

Regla práctica: unos 30 casos por celda para una mediana en la que apoyarse, y alrededor de 100 para un p90 confiable.

| Qué se puede ofrecer | Desde cuándo |
|---|---|
| Sugerencia de reposición por presentación | 3 meses; bien a los 6 |
| Consumo de referencia de los 5 a 8 procedimientos más frecuentes | 6 meses |
| Lo mismo para los 10 a 15 más frecuentes, con p90 | 12 a 18 meses |
| Perfil de consumo por anestesista (agregado) | 12 meses |
| Predicción por caso con varias variables | 24 meses |

Cruce por anestesista y por procedimiento a la vez: con 18 anestesistas y 700 cirugías, cada profesional hace unas 39 al año repartidas entre decenas de procedimientos. Esa celda tiene uno o dos casos. El cruce de las dos variables no se alcanza con un solo centro, por muchos años que pasen.

## 19.3 La palanca real son los centros, no el tiempo

Cinco instituciones durante un año dan 3.500 casos y le ganan por lejos a una institución durante cinco años. Y resuelven el problema del arranque en frío: el cliente nuevo estrena el sistema con la referencia del conjunto ya cargada, y de ahí el sistema se va ajustando a sus propios datos.

Formulado para la venta: el sistema llega sabiendo y aprende lo tuyo.

Esto tiene una consecuencia contractual que no se puede saltear: el modelo agregado solo existe si Synexia tiene derecho a usar los datos operativos seudonimizados de cada cliente. Esa cláusula va en el primer contrato de venta. Si no está, la v3 nace bloqueada y renegociarla después es carísimo. Es el pendiente 9 de la sección 20.1.

## 19.4 Qué se le dice a un cliente

Lo cumplible, dicho en presente y en futuro condicionado a los datos:

"Argos registra cada dispensación con el detalle necesario para que, con el histórico de su propio block, el sistema aprenda sus patrones de consumo. A los seis meses devuelve consumos de referencia por procedimiento; al año, perfiles por profesional."

Lo que no se dice: que la v1 predice. Una funcionalidad prometida en un contrato de venta es una funcionalidad exigible. La predicción va en el camino de versiones, no en la oferta.

# 20. Decisiones pendientes

## 20.1 Pendientes legales — Estudio Bergstein

| # | Pendiente |
|---|---|
| 1 | Retención de datos clínicos: cuánto tiempo se guardan los registros de pacientes y operaciones. |
| 2 | Consentimiento de pacientes: si el consentimiento hospitalario existente cubre a Argos o hace falta uno específico. |
| 3 | Registro ante la URCDP del tratamiento de datos personales. |
| 4 | Confidencialidad de datos sensibles: qué datos toca Argos, qué ve cada usuario, marco legal aplicable. |
| 5 | Seudonimización o anonimización en informes estadísticos: si es necesaria y si es suficiente. |
| 6 | Marco legal de la validación diferida de retiros por enfermería y la responsabilidad médica asociada. |
| 7 | Datos biométricos (huella y reconocimiento facial): regulación específica en Uruguay. Condiciona si la biometría entra en la v1 o se difiere. |
| 8 | Registro y almacenamiento de fotografías de sesión: marco legal aplicable. |
| 9  (nuevo) | Derecho de uso de los datos operativos seudonimizados del cliente para construir el modelo agregado. Cláusula del primer contrato de venta. Sin ella, la sección 19 queda bloqueada. |

## 20.2 Pendientes de hardware

| # | Pendiente |
|---|---|
| 1 | Cámara en la celda de devolución: solo aplica si la devolución lleva hardware (ver 20.3). |
| 2 | Etiqueta en el casete con código legible: habilitaría la verificación por código en la reposición, que es lo que pide el ISMP. Hoy la verificación es visual. |

Cerrados en esta versión: el modelo de UPS (APC Back-UPS Pro BR900MI), y la decisión de que el equipo sin energía no se abre por ningún medio, lo que elimina el cajón de emergencia y el requisito de apertura mecánica del tope de apertura parcial.

## 20.3 Pendientes de producto

| # | Pendiente | Quién |
|---|---|---|
| 1 | Devolución: si la v1 va sin hardware, como flujo de software (lo que hoy asume la sección 8.2 y la especificación de firmware v1.5), o si entra el buzón físico. Es la decisión abierta de mayor impacto sobre el alcance. | Gastón |
| 2 | Tolerancia de peso por presentación: cuánta desviación se acepta antes de declarar discrepancia. Se mide pesando varias ampollas del mismo lote. Empezar por el fentanilo. | Gastón |
| 3 | Umbral de tiempo sin conexión antes del aviso persistente, y comportamiento esperado en un corte prolongado. | Gastón + desarrollador |
| 4 | Formato del archivo de carga masiva de pacientes y de la lista de anestesistas del turno. | Desarrollador |
| 5 | Umbrales de stock Normal / Bajo / Crítico por presentación. | Gastón |
| 6 | Nomenclador de procedimientos para el autocompletado. | Gastón |
| 7 | Mix clínico inicial: las 30 a 40 presentaciones más usadas del block, para dimensionar el equipo. | Gastón |
| 8 | RFID como método de autenticación adicional: costo y complejidad. No es MVP. | Gastón |
| 9 | Alcance del piloto: qué entra en la primera instalación y qué se difiere (ver nota de la sección 10.2). | Gastón |

# 21. Camino de versiones

## Argos v1 — MVP (este documento)

- Autenticación por PIN, con reconocimiento facial y huella sujetos al pendiente legal 7

- 7 tipos de usuario, con roles múltiples y selección al ingresar

- Flujos completos de retiro, devolución, reposición y gestión de pacientes

- Alta de paciente de emergencia sin identificar, con vinculación posterior

- Dispensación de a una ampolla, resuelta entre varias ADU de la misma presentación

- Catálogo de presentaciones configurable, con calibración en el equipo y versionado

- Gestión completa del casete: lote, carga declarada, vaciado, retiro y ampolla rota

- Trazabilidad por lote de cada ampolla dispensada

- Tope de apertura parcial gobernado por software, con detección de paso forzado

- Código de colores AS/NZS 4375 / ISO 26825 con LED por ADU

- Registro inmutable con marca de tiempo real y turno lógico

- Operación sin conexión con reconciliación al reconectar

- Backend en la nube y portal web de gestión, informes y administración

- Sistema de alertas por correo y alarmas de integridad

- Registro fotográfico de sesiones, sujeto al pendiente legal 8

La próxima instalación es de validación, con el prototipo. La fecha se fija cuando se cierre la contratación del desarrollo.

## Argos v2 — Trazabilidad avanzada

- Buzón físico de devolución con celda propia y cámara, si la decisión 20.3-1 va por ese camino

- Etiqueta en el casete y verificación por código en la reposición

- Preselección fuera del equipo: acceso al portal web para el anestesista staff y aplicación móvil, para dejar el pedido armado antes de llegar al carro. A definir si un pre-pedido reserva stock y a qué hora caduca

- Notificaciones por SMS

- Vibrador bajo el casete, si las pruebas de banco llegan a justificarlo en algún tamaño de ADU

- Sugerencia automática de qué casete reponer según rotación y vencimiento

## Argos v3 — Inteligencia y escalamiento

- Consumo de referencia y sugerencia de reposición a partir del histórico propio

- Detección de patrones anómalos de uso

- Tablero analítico para la administración hospitalaria

- Umbrales de stock sugeridos automáticamente según histórico

- Modelo agregado entre instituciones, para resolver el arranque en frío

- Integración con sistemas de historia clínica

- Expansión regional

Confidencial  |  Proyecto Argos  |  Especificación funcional de software v2.3  |  10 de diciembre de 2026

No divulgar fuera del equipo sin autorización expresa.
