@echo off
rem Compila y graba el firmware en la placa.
rem   scripts\flash.bat COM5
setlocal
if "%~1"=="" (
  echo Uso: scripts\flash.bat COMx
  exit /b 2
)
set "FW=%~dp0..\firmware\esp32-dispensador"
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\pio.exe"
if not exist "%PIO%" set "PIO=pio"

"%PIO%" run -d "%FW%" -e esp32dev -t upload --upload-port %1
