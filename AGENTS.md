# AGENTS.md — ProyecThor

Motor de proyección multimedia en vivo. **C++17 + Slint 1.19** (UI), libmpv (vídeo), PDFium, httplib. CMake + Ninja.
Producción en vivo: nada de I/O bloqueante ni asignaciones pesadas en el hilo de UI/render.

## Ahorro de tokens (obligatorio)
- **Nunca leas archivos enteros grandes.** Usa `grep -n` para localizar y luego lee solo el rango (`offset`/`limit`, ~80–150 líneas).
  - `src/ui_slint/SlintApp.cpp` (~11.5k líneas) — localizar: `grep -n 'SlintApp::NombreFuncion' src/ui_slint/SlintApp.cpp`
  - `src/ui_slint/ui/main_window.slint` (~11k líneas) — localizar: `grep -n 'nombre-propiedad\|callback nombre' ...`
  - `src/ui_slint/ui/settings_view.slint` (~3.5k), `src/core/NetworkStreamServer.cpp` (~1.4k)
  - Los callbacks Slint→C++ se enlazan en `SlintApp::BindCallbacks` (bloque enorme): busca `on_<nombre_callback>` en vez de leerlo.
- **No explores** (son generados, vendorizados o binarios): `build-linux/`, `build-win/`, `build*/`, `dist/`, `node_modules/`, `packaging/`, `icon/`, `assets/bin/`, `src/vendor/` (solo `src/vendor/sdk/*/include` si hace falta una API concreta), `.firebase/`.
- **Compilar:** filtra la salida, nunca la vuelques entera:
  `./scripts/build.sh linux 2>&1 | grep -E 'error|Error|FAILED' | head -40` (si falla, `tail -60`).
  Nota: cada `build.sh` incrementa `build_count.txt`; para solo comprobar que compila usa `cmake --build build-linux 2>&1 | grep -E 'error|FAILED' | head -40`.
- No ejecutes la app (`linux-run`) salvo que el usuario lo pida: es GUI y no da salida útil.
- `docs/ARCHITECTURE.md` está **desactualizado** (describe ImGui/libVLC/GLFW, ya retirados). No lo uses como referencia.
- Respuestas cortas; no repitas código que ya está en el archivo, usa `ruta:línea`.

## Mapa del código
```
src/ui_slint/
  main_slint.cpp          entrada
  SlintApp.{h,cpp}        controlador principal: estado, callbacks, biblioteca, estilos, shaders, pantallas, cola
  SlintVideoPlayer.*      reproducción con libmpv
  SlintWebEngine.*        WebView2 (Win) / web embebida
  SlintMobileServer.*     servidor para app móvil / control remoto
  MonitorInfo.*           detección de monitores (multipantalla)
  ui/*.slint              UI: main_window, settings_view, projector_window, topbar, components, theme, extensions_view
src/core/
  NetworkStreamServer.*   streaming por red (NDI-like/LAN)
  SmartTvCaster.*         envío a Smart TV
  FrameEncodeWorker.*     codificación de frames en hilo aparte
  PluginManager.*         plugins dinámicos (ver docs/PLUGINS.md, plugins/)
  OSCSender.*, ChatMessageStore.*, AppPaths.h, io/BibleXmlIO.*
src/ui/                   restos legacy (PatchNotesData.h, vistas biblia)
scripts/build.sh          linux | windows (mingw cross) | linux-run | windows-run | flatpak | appimage
```

## Convenciones
- Comentarios y textos de UI en español; commits/PRs en **inglés** (CONTRIBUTING.md).
- Rama de trabajo: `beta`; `main` para PRs.
- Plataformas: Linux (principal), Windows x64/ARM64 (MSVC/mingw), macOS. Cuidado con rutas/UTF-8 en Windows (`AppPaths.h`).
- Política IA: `docs/AI_POLICY.md` — cambios acotados, el diseño lo decide el humano; propone antes de refactorizar a lo grande.
