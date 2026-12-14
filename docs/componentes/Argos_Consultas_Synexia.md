# Borrador de mensaje para Synexia

Sin enviar. Los códigos entre corchetes son referencias internas a `Argos_Observaciones_v1.1.md`: quitarlos antes de enviar.

---

**Asunto:** Argos: consultas sobre la especificación de firmware v1.1

Hola Gastón:

Gracias por la especificación: está clara y me permite empezar por la comunicación y la lectura de sensores. Al revisarla encontré algunos puntos que conviene cerrar juntos, porque varios afectan la seguridad de la entrega. Los ordené según cuándo los necesito.

**Para conectar el kit**

1. El solenoide que recibí dice 12 V y 300 mA, y el documento indica 24 V y 0,57 A. ¿Cuál es el modelo definitivo? Hasta confirmarlo lo dejo desconectado. [B1]
2. El L298N llegó con los 24 V de la fuente conectados, según el orden habitual de esa placa, al tornillo de 5 V. ¿Me pueden enviar un reemplazo y el conversor a 12 V para el motor? [B5]
3. No veo en el kit el TCRT5000, la tira LED ni la cerradura. ¿Cuándo podrían llegar? [B6]

**Para definir las placas**

4. El MCP23017 mantiene sus salidas aunque el ESP32 se reinicie, así que los pull-down solos no cumplen la regla 9.3. Propongo manejar su RESET desde el ESP32 (el módulo del kit no parece traer ese pin) o cortar la alimentación de los actuadores. ¿Cuál prefieren para el equipo final? [B2]
5. Para llegar a 6 ADU propongo un multiplexor para los sensores y un transistor para los emisores. ¿Les parece bien que les pase el mapa de pines para revisarlo? [B3, B4]
6. ¿Cuál es el peso de la unidad más liviana y el del casete más cargado? Con la célula de 5 kg, puede ser difícil distinguir unidades de pocos gramos. [B7]

**Para programar la entrega**

7. Si el módulo entrega y se reinicia antes de responder, al repetir la orden entregaría otra vez. Propongo guardar las operaciones en memoria permanente y, ante la duda, no mover nada. ¿De acuerdo? [A1]
8. Si el usuario retira la unidad antes de que termine la pesada, la tabla lo toma como discrepancia. Propongo tener en cuenta si el puerto estuvo ocupado en algún momento del giro. ¿De acuerdo? [A3]
9. Tras un reinicio, un aborto o un atasco, el tambor puede quedar a mitad de vuelta. ¿Agregamos una orden para llevarlo al reposo? [A4]
10. En un atasco, la unidad puede haber caído ya al puerto. Propongo verificar puerto y peso antes de la reversa y del reintento. ¿De acuerdo? [A5]
11. La regla 9.9, ¿se verifica solo al iniciar el giro o también durante? ¿Qué riesgo hay si el usuario mete la mano con el tambor girando? [A6]
12. Con luz muy intensa, el sensor puede saturarse e indicar "libre" con una unidad presente. Propongo detectar ese caso y no girar. ¿De acuerdo? [A13]

**Para la apertura del cajón**

13. En modo total, el tope se cortaría apenas se mueve el cajón, antes de pasar por él. ¿Lo mantenemos energizado hasta que venza el tiempo? [A7]
14. Mientras no esté el tope, ¿qué debe hacer una apertura parcial: rechazarse o abrir todo? [A8]

**Protocolo y alcance**

15. Los eventos son la base de la auditoría, pero se pierden si la Raspberry no está escuchando. Propongo una cola con confirmación. ¿Deben conservarse también ante un corte de energía? [C2]
16. ¿Quién desarrolla la aplicación de la Raspberry Pi que habla con el módulo? La especificación la deja fuera de este encargo y quiero confirmar el alcance.

Lo que más me ayudaría ahora son las respuestas 1 a 4, para poder avanzar con el banco. Si te resulta más cómodo, lo vemos en una llamada.

Saludos,
Yunior
