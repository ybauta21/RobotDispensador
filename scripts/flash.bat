@echo off
rem Compila y graba el firmware en la placa.
rem   scripts\flash.bat          usa COM3 (el puerto de la placa de desarrollo)
rem   scripts\flash.bat COM5     otro puerto
rem Se puede abrir con doble clic: al terminar espera una tecla para que se lea el resultado.
setlocal
set "PUERTO=%~1"
if "%PUERTO%"=="" set "PUERTO=COM3"
set "FW=%~dp0..\firmware\esp32-dispensador"
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\pio.exe"
if not exist "%PIO%" set "PIO=pio"

echo Grabando el firmware en %PUERTO%...
echo Si se queda en "Connecting....", mantener apretado el boton BOOT de la placa.
echo.
"%PIO%" run -d "%FW%" -e esp32dev -t upload --upload-port %PUERTO%
set "RESULTADO=%ERRORLEVEL%"

echo.
if "%RESULTADO%"=="0" (
  echo LISTO: firmware grabado en %PUERTO%.
) else (
  echo ERROR: no se pudo grabar. Revisar el cable, el puerto y que el monitor serie este cerrado.
)
rem Con doble clic la ventana se cerraria sola: esperar una tecla.
echo %CMDCMDLINE% | find /i "/c" >nul && pause
exit /b %RESULTADO%
