# Carpeta de Plugins / Extensiones de ProyecThor (UI Slint)

Esta carpeta contiene los plugins incluidos por defecto en **ProyecThor**.  
Los plugins funcionan **sin recompilar ProyecThor**: cualquier usuario puede añadir o crear extensiones en Python, Node.js, Bash o ejecutables nativos y activarlas como botón en la barra superior (Toolbar).

## ¿Dónde instalar plugins propios?

Coloca tus carpetas de plugin (o scripts sueltos) en tu carpeta de usuario para que se conserven al actualizar ProyecThor:

- **Linux:** `~/.local/share/ProyecThor/plugins/`
- **Windows:** `%APPDATA%\ProyecThor\plugins\`
- **macOS:** `~/Library/Application Support/ProyecThor/plugins/`

Luego pulsa **Re-escanear** en **Extensiones** (o **Ajustes → Toolbar y Extensiones → Abrir Carpeta**).

## Guía completa para desarrolladores

Consulta la documentación completa paso a paso (estructura de `plugin.json`, iconos, botones en la toolbar y protocolo JSON para proyectar texto, alertas, streams y letras) en:

👉 **[`docs/PLUGINS.md`](../docs/PLUGINS.md)**

## Plugins incluidos

- `ejemplo_saludo/` — Plantilla oficial sin dependencias (proyecta mensajes, alertas y se muestra en la toolbar).
- `ytdlp/` — Integración con `yt-dlp` para resolver streams de video y extraer subtítulos como canciones.
