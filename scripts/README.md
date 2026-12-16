# scripts/
Utilidades de desarrollo y mantenimiento:
- `sim.bat` / `sim.sh`: compilan y lanzan el simulador del módulo (un módulo en el 7001, o `cajon` para un cajón de 3 ADU en 7011–7013)
- `sim_cajon.py`: lanza un cajón simulado, un proceso `argos_sim` por ADU (lo usa `sim.bat cajon`)
- `flash.bat [COMx] [pruebas]`: compila y graba el firmware en la placa (COM3 por defecto; se puede abrir con doble clic). Con `pruebas` graba el entorno `esp32dev_pruebas` (botón BOOT y `servicio.evento_prueba`), que no es la versión de entrega
- Canal de control del simulador: cada `argos_sim` escucha órdenes de texto en su puerto + 1000 (7001 → 8001). Desde la consola: `sim falla.desconexion seg=10`, `sim prueba n=5`, `sim prueba.auto ms=500|off`
- `test.bat`: pruebas automáticas (`pio test -e native` + `pytest`)
- `instalar-esptool.bat`: instala esptool en Windows

Los entornos de PC (`native`, `sim`) necesitan g++. En Windows se usa MSYS2 (`C:\msys64\ucrt64\bin`), que los scripts agregan al PATH si está instalado.
