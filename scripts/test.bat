@echo off
rem Pruebas automaticas: firmware en la PC (pio test -e native) y Raspi (pytest).
setlocal
set "RAIZ=%~dp0.."
set "PIO=%USERPROFILE%\.platformio\penv\Scripts\pio.exe"
if not exist "%PIO%" set "PIO=pio"
rem gcc de MSYS2 para el entorno native
if exist "C:\msys64\ucrt64\bin\g++.exe" set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo === Firmware: pio test -e native ===
"%PIO%" test -d "%RAIZ%\firmware\esp32-dispensador" -e native || exit /b 1

echo === Raspi: pytest ===
set "PY=%RAIZ%\raspi\.venv\Scripts\python.exe"
if not exist "%PY%" set "PY=python"
pushd "%RAIZ%\raspi"
"%PY%" -m pytest -q
set "RESULTADO=%ERRORLEVEL%"
popd
exit /b %RESULTADO%
