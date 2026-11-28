#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Plugin plantilla oficial para ProyecThor (UI Slint).
Sin dependencias externas: sirve como base lista para copiar y crear tus propios plugins.
"""

import argparse
import json
import os


def main():
    parser = argparse.ArgumentParser(description="Plugin de ejemplo para ProyecThor")
    parser.add_argument("--action", default="info_entorno")
    parser.add_argument("--mensaje", default="¡Bienvenidos!")
    parser.add_argument("--referencia", default="")
    parser.add_argument("--texto", default="")
    args, _ = parser.parse_known_args()

    if args.action == "proyectar_saludo":
        msg = args.mensaje.strip() or "¡Bienvenidos!"
        res = {
            "success": True,
            "message": f"Mensaje enviado a proyección: {msg}",
            "project_text": msg,
            "project_ref": args.referencia.strip(),
        }
    elif args.action == "enviar_alerta":
        txt = args.texto.strip()
        if not txt:
            res = {"success": False, "error": "Escribe un texto de alerta antes de ejecutar."}
        else:
            res = {
                "success": True,
                "message": f"Alerta enviada: {txt}",
                "send_alert": txt,
            }
    else:
        env_info = {
            "PROYECTHOR_VERSION": os.environ.get("PROYECTHOR_VERSION", ""),
            "PROYECTHOR_DATA_DIR": os.environ.get("PROYECTHOR_DATA_DIR", ""),
            "PROYECTHOR_ASSETS_DIR": os.environ.get("PROYECTHOR_ASSETS_DIR", ""),
            "PROYECTHOR_SONGS_DIR": os.environ.get("PROYECTHOR_SONGS_DIR", ""),
            "PROYECTHOR_PLUGINS_DIR": os.environ.get("PROYECTHOR_PLUGINS_DIR", ""),
            "PROYECTHOR_PLUGIN_DIR": os.environ.get("PROYECTHOR_PLUGIN_DIR", ""),
        }
        res = {
            "success": True,
            "message": "Plugin plantilla funcionando correctamente.",
            "output": json.dumps(env_info, ensure_ascii=False, indent=2),
        }

    print(json.dumps(res, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
