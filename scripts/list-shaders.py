#!/usr/bin/env python3
"""Inventory original Sushi shaders without dumping copyrighted shader bodies.

Reads Sushi.ati (ordinary ZIP) and prints shader file names, shader variants,
pass names/properties, stream maps, texture slots/sources, `UV(...)` sets,
`AppUpdate(...)` bindings, includes, and shader-parameter declarations. Useful
for choosing faithful GLSL120 backports.

Usage:
  python3 scripts/list-shaders.py /path/to/Sushi.ati [--json]
"""
from __future__ import annotations

import argparse
import collections
import json
import re
import sys
import zipfile

SLOT_RE = re.compile(r"^\s*Texture\s+([A-Za-z_][\w:]*(?:::[\w]+)?)\s+(.+)", re.I)
PARAM_RE = re.compile(r"^\s*(Float|Vector|Color|Matrix|Int|Bool)\s+([A-Za-z_]\w*)\s*\(([^)]*)\)\s*(.*)", re.I)
PARAM_BARE_RE = re.compile(r"^\s*(Float|Vector|Color|Matrix|Int|Bool)\s+([A-Za-z_]\w*)\s+(.*)", re.I)
START_SHADER_RE = re.compile(r'StartShader\s+"([^"]+)"|StartShader\s+(\w+)', re.I)
START_PASS_RE = re.compile(r'StartPass(?:\s+"([^"]+)")?|StartPass\s+(\w+)', re.I)
PROPERTY_RE = re.compile(r"^\s*Property\s+(.+)", re.I)
STREAM_MAP_RE = re.compile(r"^\s*(?:StreamMap\s+(\w+)|SetStreamMap\s+(\w+))", re.I)
STREAM_RE = re.compile(r"^\s*StartStream\s+(\w+)(?:\s+(\w+))?", re.I)
INCLUDE_RE = re.compile(r'(?:PsInclude|VsInclude|#include)\s+"?([^"\s]+)"?', re.I)
UV_SOURCE_RE = re.compile(r"\bUV\(([^\)]*)\)")
APP_UPDATE_RE = re.compile(r"\bAppUpdate\(([^\)]*)\)|\bAppUpdate\s+([^\s,\)]+)")


def lines_of(text: str):
    for n, line in enumerate(text.splitlines(), 1):
        # strip simple comments for structural scans; don't print bodies
        s = line.strip()
        if not s or s.startswith("//") or s.startswith("--"):
            continue
        yield n, line


def inspect_shader(name: str, text: str) -> dict:
    shader_names: list[str] = []
    passes: list[dict] = []
    properties: list[str] = []
    stream_maps: list[str] = []
    streams: list[str] = []
    includes: list[str] = []
    uv_sets: list[str] = []
    app_updates: list[str] = []
    params: list[dict] = []
    textures: list[dict] = []
    deftextures: list[str] = []

    current_shader = None
    current_pass = None
    for _, line in lines_of(text):
        if m := START_SHADER_RE.search(line):
            current_shader = m.group(1) or m.group(2)
            shader_names.append(current_shader)
        if m := START_PASS_RE.search(line):
            current_pass = m.group(1) or m.group(2) or "(unnamed)"
            passes.append({"shader": current_shader, "name": current_pass})
        if m := PROPERTY_RE.match(line):
            props = m.group(1).replace(",", " ").split()
            properties.extend(props)
        if m := STREAM_MAP_RE.match(line):
            stream_maps.append(m.group(1) or m.group(2))
        if m := STREAM_RE.match(line):
            streams.append(m.group(1))
        if m := INCLUDE_RE.search(line):
            includes.append(m.group(1))
        for m in UV_SOURCE_RE.finditer(line):
            uv_sets.append(m.group(1))
        for m in APP_UPDATE_RE.finditer(line):
            app_updates.append(m.group(1) or m.group(2))
        if m := PARAM_RE.match(line):
            params.append({"type": m.group(1), "name": m.group(2), "default": m.group(3), "notes": m.group(4).strip()})
        elif m := PARAM_BARE_RE.match(line):
            params.append({"type": m.group(1), "name": m.group(2), "default": None, "notes": m.group(3).strip()})
        if line.lstrip().lower().startswith("deftexture"):
            parts = line.strip().split(None, 2)
            if len(parts) >= 2:
                deftextures.append(parts[1])
        if m := SLOT_RE.match(line):
            source_decl = m.group(2).strip()
            textures.append({"name": m.group(1), "declaration": source_decl})
    return {
        "file": name,
        "shaders": shader_names,
        "passes": passes,
        "properties": sorted(set(properties)),
        "streams": sorted(set(streams)),
        "stream_maps": sorted(set(stream_maps)),
        "includes": sorted(set(includes)),
        "uv_sets": sorted(set(uv_sets)),
        "app_updates": sorted(set(app_updates)),
        "params": params,
        "textures": textures,
        "deftextures": sorted(set(deftextures)),
    }


def scan(ati_path: str) -> list[dict]:
    out = []
    with zipfile.ZipFile(ati_path) as z:
        for name in sorted(z.namelist(), key=str.lower):
            low = name.lower()
            if not low.endswith((".ssh", ".shl")):
                continue
            text = z.read(name).decode("latin1", errors="replace")
            out.append(inspect_shader(name, text))
    return out


def scan_extra(ati_path: str) -> dict:
    exts = collections.Counter()
    shaders_in_meshes = collections.Counter()
    with zipfile.ZipFile(ati_path) as z:
        for name in z.namelist():
            exts[name.rsplit(".", 1)[-1].lower() if "." in name else ""] += 1
            if name.lower().endswith((".so2", ".sa2")):
                # Sushi binary scan for references to .ssh shader names.
                data = z.read(name)
                for m in re.finditer(rb"[\w/\\.-]+\.ssh", data, re.I):
                    shaders_in_meshes[m.group(0).decode("latin1").replace("\\", "/")] += 1
    return {"extensions": exts, "shader_refs_in_binary_meshes": shaders_in_meshes}


def print_markdown(items: list[dict], extra: dict | None = None) -> None:
    print("# Sushi shader inventory\n")
    print(f"Shader files: **{len(items)}**\n")
    for it in items:
        print(f"## `{it['file']}`\n")
        if it["shaders"]:
            print("- Shader variants: " + ", ".join(f"`{x}`" for x in it["shaders"]))
        if it["properties"]:
            print("- Properties: " + ", ".join(f"`{x}`" for x in it["properties"]))
        if it["passes"]:
            rendered = []
            for p in it["passes"]:
                owner = p["shader"] or "?"
                rendered.append(f"`{owner}:{p['name']}`")
            print("- Passes: " + ", ".join(rendered))
        if it["streams"]:
            print("- Streams: " + ", ".join(f"`{x}`" for x in it["streams"]))
        if it["stream_maps"]:
            print("- Stream maps: " + ", ".join(f"`{x}`" for x in it["stream_maps"]))
        if it["includes"]:
            print("- Includes: " + ", ".join(f"`{x}`" for x in it["includes"]))
        if it["uv_sets"]:
            print("- UV sets: " + ", ".join(f"`{x}`" for x in it["uv_sets"]))
        if it["app_updates"]:
            print("- `AppUpdate`: " + ", ".join(f"`{x}`" for x in it["app_updates"]))
        if it["textures"]:
            rendered = [f"`{t['name']}`" + (f" `{t['declaration']}`" if t["declaration"] else "") for t in it["textures"]]
            print("- Textures: " + ", ".join(rendered))
        if it["deftextures"]:
            print("- DefTexture: " + ", ".join(f"`{x}`" for x in it["deftextures"]))
        if it["params"]:
            rendered = []
            for p in it["params"]:
                d = f"`{p['name']}` ({p['type']})"
                if p.get("default") not in (None, ""):
                    d += f" default `{p['default']}`"
                rendered.append(d)
            print("- Params: " + ", ".join(rendered))
        print()
    if extra:
        print("## Archive summary\n")
        print("- Extensions: " + ", ".join(f"`{k}`={v}" for k, v in sorted(extra["extensions"].items()) if k))
        refs = extra["shader_refs_in_binary_meshes"]
        print(f"- `.ssh` references found in binary meshes: **{sum(refs.values())}** across **{len(refs)}** names")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("sushi_ati", help="path to Sushi.ati ZIP")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()
    items = scan(args.sushi_ati)
    if args.json:
        print(json.dumps(items, indent=2))
    else:
        print_markdown(items, scan_extra(args.sushi_ati))
    return 0


if __name__ == "__main__":
    sys.exit(main())
