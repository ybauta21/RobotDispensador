# Preparación de la Raspberry Pi

Pasos para dejar la Raspi lista con la API del dispensador corriendo como servicio.

- **Hostname:** `dispensador` (en la red: `dispensador.local`)
- **Usuario:** `pi`, acceso SSH con usuario y contraseña
- **App:** `/opt/dispensador`, con entorno Python propio en `.venv`
- **Servicio:** `dispensador.service`, puerto `8000`

Cada paso indica dónde se ejecuta: **PC** (Windows, PowerShell o cmd) o **Raspi** (sesión SSH con `ssh pi@dispensador`).

---

## 1. Grabar la SD (PC)

Con **Raspberry Pi Imager**, ejecutado como administrador. En *Editar ajustes*:

- Hostname: `dispensador`
- Usuario: `pi` y contraseña
- WiFi (red y país `UY`), o conectar la Raspi por cable
- Pestaña *Servicios*: habilitar SSH con **autenticación por contraseña**

Usar una SD de marca (Samsung/SanDisk, clase A1 o A2). Una SD de mala calidad puede corromper el sistema de archivos (ver [Problemas conocidos](#problemas-conocidos)).

El primer arranque tarda de 2 a 5 minutos: expande el sistema de archivos, aplica la configuración y reinicia solo.

## 2. Primera conexión (PC)

Si la Raspi ya se había usado con otro SO, la PC tiene guardada la identidad anterior y SSH falla con `REMOTE HOST IDENTIFICATION HAS CHANGED`. Borrarla, de a un comando:

```powershell
ssh-keygen -R dispensador
```
```powershell
ssh-keygen -R dispensador.local
```

Conectarse, responder `yes` al fingerprint e ingresar la contraseña:

```powershell
ssh pi@dispensador
```

## 3. Chequear la SD (Raspi)

Tiene que devolver `0`. Si devuelve más, la SD tiene errores y conviene cambiarla antes de seguir.

```
journalctl -k | grep -c "EXT4-fs error"
```

## 4. Subir código y servicio (PC)

```powershell
scp -r C:\workspaces\Proyectos\RobotDispensador\raspi pi@dispensador:~/raspi
```
```powershell
scp C:\workspaces\Proyectos\RobotDispensador\deploy\systemd\dispensador.service pi@dispensador:~/
```

## 5. Instalar la app (Raspi)

```
sudo mkdir -p /opt/dispensador && sudo chown pi:pi /opt/dispensador
```
```
cp -r ~/raspi/. /opt/dispensador/
```
```
cd /opt/dispensador && python3 -m venv .venv && .venv/bin/pip install -e .
```

Debe terminar con `Successfully installed ... dispensador-0.1.0 ...`.

## 6. Activar el servicio (Raspi)

```
sudo cp ~/dispensador.service /etc/systemd/system/ && sudo systemctl daemon-reload && sudo systemctl enable --now dispensador
```

El servicio arranca solo al encender la Raspi y se reinicia si se cae.

## 7. Verificar

En la Raspi:

```
systemctl is-active dispensador && curl -s localhost:8000/health
```

Desde la PC:

```powershell
Invoke-RestMethod http://dispensador.local:8000/health
```

Respuesta esperada: `{"status":"ok","version":"0.1.0","uptime_s":...}`.
La documentación de la API está en `http://dispensador.local:8000/docs`.

---

## Actualizar la app (deploys siguientes)

1. **PC:** repetir el paso 4.
2. **Raspi:**
   ```
   cp -r ~/raspi/. /opt/dispensador/ && sudo systemctl restart dispensador
   ```
3. Solo si cambiaron las dependencias en `pyproject.toml`:
   ```
   cd /opt/dispensador && .venv/bin/pip install -e . && sudo systemctl restart dispensador
   ```
4. Verificar como en el paso 7.

Logs del servicio:

```
journalctl -u dispensador -n 50 --no-pager
```

## Apagado seguro

```
sudo poweroff
```

Esperar a que el LED **verde** quede apagado fijo (Raspi 4) o el LED de estado quede **rojo** (Raspi 5) antes de cortar la corriente. Cortar la corriente con el sistema encendido puede corromper la SD. Tampoco hay que apagar mientras corre `apt`.

---

## Problemas conocidos

### Errores `Structure needs cleaning` o `EXT4-fs error`

El sistema de archivos de la SD está corrupto. Forzar un chequeo en el próximo arranque:

```
sudo sed -i 's/$/ fsck.mode=force/' /boot/firmware/cmdline.txt && sudo reboot
```

Al volver, quitar el forzado (si queda, chequea en cada arranque):

```
sudo sed -i 's/ fsck.mode=force//' /boot/firmware/cmdline.txt
```

`cmdline.txt` es una sola línea; si se rompe, la Raspi no arranca. Si los errores vuelven, cambiar la SD.

### Imager da "acceso denegado" al grabar la SD (PC)

1. Revisar que la traba del adaptador SD esté desbloqueada.
2. Cerrar las ventanas del Explorador que muestren la SD y ejecutar Imager como administrador.
3. Limpiar la SD con `diskpart` (PowerShell como administrador):

   > **Atención:** `clean` borra todo el disco seleccionado sin vuelta atrás. Confirmar con `detail disk` que el disco elegido es la SD (tamaño de la SD, tipo USB) y **no** el disco de la PC.

   ```
   diskpart
   list disk
   select disk N
   detail disk
   clean
   exit
   ```
4. Si `clean` o la grabación siguen fallando, la SD está dañada: reemplazarla.

---

## Pendiente antes de producción

- Cambiar la contraseña de `pi` por una fuerte (`passwd`). En desarrollo se usa una débil.
