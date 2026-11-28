# Carpeta de Plugins / Extensiones de ProyecThor (UI Slint)

Esta carpeta contiene los plugins incluidos por defecto en **ProyecThor**.  
Los plugins funcionan **sin recompilar ProyecThor**: cualquier usuario puede añadir o crear extensiones en Python, Node.js, Bash o ejecutables nativos y activarlas como botón en la barra superior (Toolbar).

## ¿Dónde instalar plugins propios?

Coloca tus carpetas de plugin (o scripts sueltos) en tu carpeta de usuario para que se conserven al actualizar ProyecThor:

- **Linux:** `~/.local/share/ProyecThor/plugins/`
- **Windows:** `%APPDATA%\ProyecThor\plugins\`
- **macOS:** `~/Library/Application Support/ProyecThor/plugins/`

Luego pulsa **Re-escanear** en **Extensiones** (o **Ajustes → Toolbar y Extensiones → Abrir Carpeta**).

## SDK y guía oficial para crear plugins

Todo el SDK, plantillas (Python, Node.js, Bash), validador, instalador y documentación del protocolo JSON viven en el repositorio dedicado:

👉 **[https://github.com/Eitr-Software/ProyecThor-Plugins](https://github.com/Eitr-Software/ProyecThor-Plugins)**  
También tienes una copia rápida en [`docs/PLUGINS.md`](../docs/PLUGINS.md).

## Plugins incluidos

- `ejemplo_saludo/` — Plantilla oficial sin dependencias (proyecta mensajes, alertas y se muestra en la toolbar).
- `ytdlp/` — Integración con `yt-dlp` para resolver streams de video y extraer subtítulos como canciones.
