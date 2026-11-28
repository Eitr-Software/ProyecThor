# Guía para Crear e Instalar Plugins (Extensiones) en ProyecThor

ProyecThor (UI en **Slint**) incluye un sistema de **extensiones / plugins dinámicos** pensado para que cualquier persona pueda crear herramientas, integraciones o automatizaciones **sin tocar C++ y sin recompilar ProyecThor**.

---

## 1. ¿Dónde van los plugins para que ProyecThor los detecte automáticamente?

ProyecThor escanea las carpetas de plugins en este orden de prioridad (si un plugin con el mismo `id` existe en dos sitios, gana el de tu carpeta de usuario):

| Sistema Operativo | Carpeta principal de usuario (**recomendada**, persiste entre actualizaciones) |
| :--- | :--- |
| **Linux** | `~/.local/share/ProyecThor/plugins/` |
| **Windows** | `%APPDATA%\ProyecThor\plugins\` |
| **macOS** | `~/Library/Application Support/ProyecThor/plugins/` |

> **Consejo rápido:** Dentro de ProyecThor, abre **Extensiones** (ícono de pieza de puzzle en la barra superior) o **Ajustes → Toolbar y Extensiones** y pulsa **«Abrir Carpeta»** para ir directo a tu carpeta de plugins.  
> También se escanean automáticamente los plugins incluidos junto al ejecutable (`<carpeta_app>/plugins/`).

Cuando añadas o edites un plugin, **no hace falta reiniciar ni compilar nada**: pulsa **«Re-escanear»** (o el botón de actualizar bibliotecas en la barra superior) y aparecerá al instante.

---

## 2. Cómo mostrar un plugin (o cualquier botón) en la Toolbar

1. **Botón individual por plugin en la barra superior:**
   - Desde **Extensiones**, selecciona tu plugin y pulsa la píldora **«Mostrar en Toolbar»**.
   - O desde **Ajustes → Toolbar y Extensiones**, activa el interruptor de cualquier plugin instalado.
   - Si en tu `plugin.json` pones `"show_in_toolbar": true`, aparecerá fijado en la toolbar automáticamente al instalarlo (el usuario siempre puede ocultarlo desde Ajustes).
2. **Administrar los demás botones de la Toolbar:**
   - Ve a **Ajustes → Toolbar y Extensiones** para activar o desactivar cualquier botón de Biblioteca, Diseño, Redes, Extensiones, Ayuda, Debug, Ko-fi, Salas, Escalado, Freeze o Stage Display.
   - Los cambios se aplican al instante y se guardan automáticamente en `settings_slint.json`.

---

## 3. Dos formas súper fáciles de crear un plugin

### Opción A — Carpeta con `plugin.json` (Recomendada)

Crea una carpeta dentro de `plugins/`, por ejemplo:

```text
~/.local/share/ProyecThor/plugins/
└── mi_plugin/
    ├── plugin.json
    └── main.py          # (puede ser .py, .js, .sh, .bat, .ps1 o un binario compilado)
```

#### Archivo `plugin.json`

```json
{
  "id": "mi_plugin",
  "name": "Mi Plugin",
  "version": "1.0.0",
  "author": "Tu Nombre",
  "description": "Descripción breve de qué hace el plugin",
  "icon": "star",
  "accent": "#38bdf8",
  "show_in_toolbar": true,
  "entrypoint": "main.py",
  "actions": [
    {
      "id": "saludar",
      "name": "Proyectar Saludo",
      "description": "Envía un saludo a las pantallas activas",
      "args": [
        {
          "name": "mensaje",
          "label": "Mensaje",
          "placeholder": "Ej. ¡Bienvenidos!",
          "default": "¡Bienvenidos!"
        },
        {
          "name": "referencia",
          "label": "Subtítulo (opcional)",
          "placeholder": "Ej. Reunión General",
          "default": ""
        }
      ]
    }
  ]
}
```

#### Campos soportados en `plugin.json`

| Campo | Obligatorio | Descripción |
| :--- | :---: | :--- |
| `id` | Sí | Identificador único en minúsculas sin espacios (ej. `mi_plugin`). |
| `name` | Sí | Nombre visible en la lista y en el tooltip de la toolbar. |
| `entrypoint` | Sí | Script o ejecutable relativo a la carpeta del plugin (`.py`, `.js`, `.mjs`, `.sh`, `.bat`, `.ps1` o binario). |
| `version` | No | Versión semántica (`"1.0.0"`). |
| `author` | No | Nombre del autor o comunidad. |
| `description` | No | Resumen que aparece en Extensiones y Ajustes. |
| `icon` | No | Icono en la toolbar y lista (ver tabla abajo; por defecto `"puzzle"`). |
| `accent` | No | Color hexadecimal `#RRGGBB` para el botón en la toolbar (ej. `"#38bdf8"`). |
| `show_in_toolbar` | No | `true` para sugerir que aparezca como botón propio en la toolbar por defecto. |
| `runtime` | No | Intérprete personalizado opcional (ej. `"python3"`, `"bun"`, `"deno"`, `"ruby"`). Si se omite se detecta por extensión. |
| `actions` | No | Lista de acciones. Cada acción acepta hasta **3 argumentos** (`args`), en formato objeto `{name, label, placeholder, default}` o texto simple `["url"]`. Opcionalmente `"cli_action"` para enviar otro nombre a `--action`. |

#### Iconos disponibles (`icon`)

`puzzle`, `globe`, `zap`, `terminal`, `music`, `film`, `book`, `bell`, `clock`, `star`, `sliders`, `layers`, `wifi`, `camera`, `folder`, `file_text`, `play`, `tv`, `monitor`, `chat`, `palette`, `headphones`, `radio`

---

#### Script `main.py` de ejemplo

ProyecThor ejecuta tu script pasando `--action <id>` y `--<arg> <valor>` (y además entrega los argumentos en JSON en la variable de entorno `PROYECTHOR_ARGS_JSON`):

```python
#!/usr/bin/env python3
import argparse
import json

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--action", default="saludar")
    parser.add_argument("--mensaje", default="¡Hola!")
    parser.add_argument("--referencia", default="")
    args, _ = parser.parse_known_args()

    print(json.dumps({
        "success": True,
        "message": "Texto enviado a proyección",
        "project_text": args.mensaje,
        "project_ref": args.referencia
    }, ensure_ascii=False))

if __name__ == "__main__":
    main()
```

---

### Opción B — Script suelto (cero configuración)

Si solo necesitas una utilidad rápida, coloca un archivo `.py`, `.js`, `.sh`, `.bat` o `.ps1` directamente dentro de `plugins/` (sin subcarpeta ni `plugin.json`). ProyecThor lo detecta automáticamente y crea un botón **«Ejecutar Script»** con un campo opcional de argumentos.

---

## 4. Protocolo de respuesta JSON (Cómo controlar ProyecThor desde un plugin)

Tu plugin puede imprimir texto plano (se verá en la consola del plugin) **o** un objeto **JSON por `stdout`** para interactuar directamente con ProyecThor en vivo:

| Clave JSON | Tipo | Qué hace ProyecThor automáticamente |
| :--- | :--- | :--- |
| `success` | `bool` | Marca la ejecución como exitosa (`OK` verde) o fallida (`Error` rojo). |
| `message` / `output` | `string` | Mensaje resumen mostrado en la consola del plugin. |
| `error` | `string` | Mensaje de error si `success` es `false`. |
| `project_text` | `string` | **Proyecta el texto inmediatamente en vivo** en las pantallas seleccionadas. |
| `project_ref` | `string` | Subtítulo o referencia que acompaña a `project_text`. |
| `send_alert` | `string` | **Lanza una alerta en vivo** sobre la pantalla de Público. |
| `play_url` (o `url`) | `string` | Muestra un botón rápido **«Reproducir Stream»** en la consola para abrir el video en `libmpv`. |
| `save_song` | `{title, lyrics}` | **Guarda la canción** como `.txt` en `assets/songs/` y recarga la Biblioteca automáticamente. (También compatible con `lyrics` + `title` al nivel raíz como en `ytdlp`). |
| `clear_all` | `bool` | Si es `true`, limpia todas las capas en vivo. |

---

## 5. Variables de entorno entregadas al plugin

Cada vez que ProyecThor ejecuta una acción, inyecta estas variables de entorno:

- `PROYECTHOR_VERSION`: versión instalada de ProyecThor.
- `PROYECTHOR_DATA_DIR`: raíz de datos del usuario (donde vive `settings_slint.json`).
- `PROYECTHOR_ASSETS_DIR`: carpeta `assets/` activa.
- `PROYECTHOR_SONGS_DIR`: carpeta `assets/songs/`.
- `PROYECTHOR_PLUGINS_DIR`: carpeta principal `plugins/` del usuario.
- `PROYECTHOR_PLUGIN_DIR`: carpeta donde vive este plugin.
- `PROYECTHOR_ACTION`: nombre de la acción ejecutada.
- `PROYECTHOR_ARGS_JSON`: objeto JSON con los argumentos ingresados por el usuario.

---

## 6. Plugins incluidos como referencia

En la carpeta [`plugins/`](../plugins/) tienes dos ejemplos reales listos para estudiar y copiar:

1. **`plugins/ejemplo_saludo/`** — Plantilla mínima en Python sin dependencias externas que proyecta mensajes, manda alertas y aparece en la toolbar por defecto.
2. **`plugins/ytdlp/`** — Integración con `yt-dlp` para resolver streams de video y descargar subtítulos como letras de canciones directo a tu biblioteca.
