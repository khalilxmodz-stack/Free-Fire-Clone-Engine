#!/usr/bin/env python3
from __future__ import annotations
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "app/src/main/assets"

def fail(message: str) -> None:
    print(f"[asset-check] FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)

required = [
    "models/player.obj", "models/player.mtl",
    "models/ak47.obj", "models/ak47.mtl",
    "models/gloo_wall.obj", "models/gloo_wall.mtl",
    "models/map.obj", "models/map.mtl",
    "models/textures/AK47.png",
    "models/textures/gloowall_texture_skin.png",
    "models/textures/material_0_baseColor.png",
    "models/textures/Material_001_baseColor.png",
    "ui/loading_background.jpeg",
    "ui/lobby_background.png",
    "ui/logo_kixStudio_whenstartgame.png",
    "asset_catalog.json",
]
missing = [name for name in required if not (ASSETS / name).is_file()]
if missing:
    fail("missing imported assets: " + ", ".join(missing))

def check_obj(obj_path: Path, min_faces: int) -> tuple[int, int]:
    lines = obj_path.read_text(encoding="utf-8", errors="replace").splitlines()
    vertices = sum(line.startswith("v ") for line in lines)
    faces = sum(line.startswith("f ") for line in lines)
    uv_faces = 0
    material_libraries = []
    for line in lines:
        if line.startswith("mtllib "):
            material_libraries.append(line[7:].strip())
        if line.startswith("f ") and "/" in line:
            uv_faces += 1
    if vertices < 3 or faces < min_faces:
        fail(f"{obj_path.relative_to(ASSETS)} has too little geometry ({vertices} vertices / {faces} faces)")
    if uv_faces != faces:
        fail(f"{obj_path.relative_to(ASSETS)} has faces without UV indices")
    if not material_libraries:
        fail(f"{obj_path.relative_to(ASSETS)} does not reference an MTL library")
    for library in material_libraries:
        mtl_path = obj_path.parent / library
        if not mtl_path.is_file():
            fail(f"missing material library {mtl_path.relative_to(ASSETS)}")
        for line in mtl_path.read_text(encoding="utf-8", errors="replace").splitlines():
            if line.startswith("map_Kd "):
                texture = (mtl_path.parent / line[7:].strip()).resolve()
                if ASSETS.resolve() not in texture.parents or not texture.is_file():
                    fail(f"missing or unsafe texture referenced by {mtl_path.relative_to(ASSETS)}: {line[7:].strip()}")
    return vertices, faces

catalog = json.loads((ASSETS / "asset_catalog.json").read_text(encoding="utf-8"))
models = {
    "models/player.obj": 100,
    "models/ak47.obj": 50,
    "models/gloo_wall.obj": 50,
    "models/map.obj": 1000,
}
for model, threshold in models.items():
    vertices, faces = check_obj(ASSETS / model, threshold)
    print(f"[asset-check] {model}: {vertices} vertices, {faces} triangles")

map_text = (ASSETS / "models/map.obj").read_text(encoding="utf-8", errors="replace")
for semantic_name in ("Terrain", "Building", "Water", "RockWall", "Stone_Bridge"):
    if semantic_name not in map_text:
        fail(f"converted map lost its semantic object group: {semantic_name}")

if len(catalog.get("assets", {})) < 7:
    fail("asset catalog is incomplete")
print("[asset-check] MTL links, UV indices, texture files, map collision groups and catalog: PASS")
