<p align="center">
  <a href="../README.md">English</a> |
  <a href="README.zh-CN.md">简体中文</a> |
  <a href="README.zh-TW.md">繁體中文</a> |
  <a href="README.ar.md">العربية</a> |
  <a href="README.fr.md">Français</a> |
  <a href="README.ru.md">Русский</a> |
  <strong>Español</strong>
</p>

# Default Browser Switcher

![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square)
![Framework](https://img.shields.io/badge/UI-Qt%206%20(C%2B%2B17)-41CD52?style=flat-square)
![Languages](https://img.shields.io/badge/Languages-7%20(incl.%20RTL)-2563EB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-0F172A?style=flat-square)

Aplicación de escritorio nativa para Windows desarrollada en C++17 y Qt 6 que permite cambiar el navegador HTTP/HTTPS predeterminado mediante accesos directos gestionados (`.lnk`) — incluidos múltiples perfiles de Chromium (`--user-data-dir` / `--profile-directory`), Firefox (`-P` / `-profile`) y cualquier navegador de escritorio — **sin permisos de administrador** y **sin modificar los hashes `UserChoice` de Windows**.

<p align="center">
  <img src="images/preview-en.png" alt="Vista previa de Default Browser Switcher" width="880">
</p>

---

## Características principales

- **Biblioteca integrada de accesos directos**: Gestiona los archivos `.lnk` importados o creados en un directorio interno (`shortcuts/`), independiente del Escritorio.
- **Grupos y notas**: Organiza los accesos directos por categorías con notas opcionales por grupo y por elemento; las notas vacías se ocultan automáticamente.
- **Nombres personalizados y renombrado en línea**: Desvincula el nombre visible del archivo `.lnk` y haz doble clic sobre el título para renombrar directamente en el sitio.
- **Creador integrado de accesos directos**: Detecta navegadores instalados automáticamente, sincroniza `--user-data-dir` / `-profile` en ambos sentidos, permite elegir iconos y muestra en vivo el comando HKCU.
- **Redirección HKCU sin administrador (compatible con Windows 11 24H2)**: Modifica solo `HKCU\Software\Classes\<ProgId>\shell\open\command`, respalda el estado anterior y permite restaurar con un clic.
- **Comprobaciones de seguridad**: Detecta controladores Store AppX, bloqueos `DelegateExecute`, anulaciones externas no gestionadas y alteraciones del estado.
- **Cambio rápido desde la bandeja del sistema**: Opción de minimizar a la bandeja con menú agrupado.
- **7 idiomas integrados (con soporte RTL)**: Inglés, chino simplificado, chino tradicional, árabe (interfaz completa de derecha a izquierda), francés, ruso y español; sigue el idioma del sistema, recurre automáticamente al inglés si no es compatible y cambia al instante sin reiniciar.

---

## Inicio rápido (versión portátil)

1. Descarga `DefaultBrowserSwitcher-v1.1.0-win64-portable.zip` desde [GitHub Releases](https://github.com/Alice-255A/DefaultBrowserSwitcher/releases).
2. Verifica opcionalmente la suma SHA-256 con `SHA256SUMS.txt` y descomprime el archivo.
3. Ejecuta `DefaultBrowserSwitcher.exe`.
4. Haz clic en **+ Nuevo acceso directo** o **Importar acceso directo** (o arrastra archivos `.lnk` a la ventana) y luego pulsa **Establecer como predeterminado**.
5. Pulsa **Restaurar predeterminado** en cualquier momento para revertir limpiamente la anulación HKCU.

---

## Cómo funciona

1. Lee los `ProgId` predeterminados activos para `http` y `https` (por ejemplo, `ChromeHTML`, `MSEdgeHTM`, `FirefoxURL-...`).
2. Comprueba que el controlador sea un navegador de escritorio clásico (no un protocolo AppX ni bloqueado por `DelegateExecute`).
3. Guarda una copia de seguridad de `HKCU\Software\Classes\<ProgId>\shell\open\command` en `chrome-default.state.json`.
4. Escribe el comando según el motor del navegador:
   - **Chromium**: `"<exe>" <args> --single-argument %1`
   - **Firefox / Gecko**: `"<exe>" <args> -url "%1"`
   - **Navegadores genéricos**: `"<exe>" <args> "%1"`
5. Llama a `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` para aplicar el cambio de inmediato.

---

## Compilación desde el código fuente

### Requisitos

- Windows 10/11 (x64)
- **Qt 6.8+** con la cadena de herramientas **MinGW 64-bit** (`qmake`, `lrelease`, `windeployqt`, `mingw32-make`)

### Compilar y empaquetar

```powershell
$env:QT6_MINGW_ROOT = "C:\Qt\6.8.3\mingw_64"
$env:MINGW_BIN      = "C:\Qt\Tools\mingw1310_64\bin"

.\scripts\deploy.ps1 -Version 1.1.0 -CreateZip
```

### Ejecutar pruebas unitarias

```powershell
$env:PATH = "$env:MINGW_BIN;$env:QT6_MINGW_ROOT\bin;" + $env:PATH
.\build-release\tests\release\tst_core.exe
```

---

## Opciones de línea de comandos

| Opción | Descripción |
| --- | --- |
| `--data-dir <directory>` | Define el directorio de configuración, estado y biblioteca `.lnk`. |
| `--lang <code>` | Sobrescribe temporalmente el idioma (`auto`, `en`, `zh_CN`, `zh_TW`, `ar`, `fr`, `ru`, `es`). |
| `--smoke` | Modo de verificación rápida: inicializa la interfaz y sale automáticamente. |
| `--screenshot <file>` | Guarda una captura PNG de la ventana principal y sale. |

---

## Licencia

Este proyecto está bajo la [Licencia MIT](../LICENSE).
