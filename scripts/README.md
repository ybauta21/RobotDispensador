# scripts/
Utilidades de desarrollo y mantenimiento:
- `sim.bat` / `sim.sh`: compilan y lanzan el simulador del módulo (un módulo en el 7001, o `cajon` para un cajón de 3 ADU en 7011–7013)
- `flash.bat COMx`: compila y graba el firmware en la placa
- `test.bat`: pruebas automáticas (`pio test -e native` + `pytest`)
- `instalar-esptool.bat`: instala esptool en Windows

Los entornos de PC (`native`, `sim`) necesitan g++. En Windows se usa MSYS2 (`C:\msys64\ucrt64\bin`), que los scripts agregan al PATH si está instalado.
