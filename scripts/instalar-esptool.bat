@echo off
echo === Instalando esptool ===
where python >nul 2>nul
if errorlevel 1 (
  echo.
  echo No se encontro Python. Instalalo desde https://www.python.org/downloads/
  echo y marca la opcion "Add python.exe to PATH". Despues volve a ejecutar este archivo.
  pause
  exit /b 1
)
python -m pip install --upgrade esptool
echo.
echo === Verificando ===
python -m esptool version
echo.
echo Listo. Para probar con el ESP32 conectado: python -m esptool --port COM3 chip_id
pause
