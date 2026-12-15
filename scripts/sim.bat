@echo off
rem Compila y lanza el simulador del modulo (plan 01).
rem   scripts\sim.bat                  un modulo en el puerto 7001 (cajon 1, ADU 1, rol de cajon)
rem   scripts\sim.bat cajon [args]     un cajon completo: un modulo por ADU (scripts\sim_cajon.py, puertos 7011+)
setlocal
set "FW=%~dp0..\firmware\esp32-dispensador"
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\pio.exe"
if not exist "%PIO%" set "PIO=pio"
rem gcc de MSYS2 para los entornos de PC
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"

"%PIO%" run -d "%FW%" -e sim || exit /b 1

if /i "%~1"=="cajon" (
  rem %%2 en adelante: dentro de un bloque ( ) shift no cambia %%1..%%9 (se expanden antes)
  python "%~dp0sim_cajon.py" %2 %3 %4 %5 %6 %7 %8 %9
) else (
  "%FW%\.pio\build\sim\argos_sim.exe" --tcp 7001 --cajon 1 --adu 1 --rol-cajon --estado "%FW%\.pio\sim_estado.json"
)
