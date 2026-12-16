#!/usr/bin/env python3
from __future__ import annotations
import json
import sys
import zipfile
from pathlib import Path

archive = Path(sys.argv[1] if len(sys.argv) > 1 else "FREEFIRECLONE.zip")
if not archive.is_file() or not zipfile.is_zipfile(archive):
    raise SystemExit(f"Missing or invalid ZIP archive: {archive}")

records = []
with zipfile.ZipFile(archive) as zf:
    for info in sorted(zf.infolist(), key=lambda x: x.filename.lower()):
        if info.is_dir():
            continue
        name = info.filename.replace("\\", "/")
        suffix = Path(name).suffix.lower()
        records.append({"path": name, "size": info.file_size, "extension": suffix})

    print("=== ASSET INVENTORY ===")
    print(f"Archive: {archive} ({archive.stat().st_size:,} bytes)")
    print(f"Files: {len(records)}")
    for item in records:
        print(f"  {item['extension'] or '<none>':8} {item['size']:>10,}  {item['path']}")

    print("=== OBJ SEMANTIC SUMMARY ===")
    for item in records:
        if item["extension"] != ".obj":
            continue
        raw = zf.read(item["path"]).decode("utf-8", errors="replace")
        lines = [line.strip() for line in raw.splitlines() if line.strip() and not line.lstrip().startswith("#")]
        counts = {tag: sum(line.startswith(tag + " ") for line in lines)
                  for tag in ("v", "vt", "vn", "f")}
        mtllib = [line[7:].strip() for line in lines if line.startswith("mtllib ")]
        materials = sorted({line[7:].strip() for line in lines if line.startswith("usemtl ")})
        groups = sorted({line[2:].strip() for line in lines if line.startswith("g ")})
        objects = sorted({line[2:].strip() for line in lines if line.startswith("o ")})
        face_sample = next((line for line in lines if line.startswith("f ")), "")
        print(f"--- {item['path']} ---")
        print("counts:", counts)
        print("mtllib:", mtllib)
        print("usemtl:", materials)
        print("groups:", groups[:30])
        print("objects:", objects[:20])
        print("first face:", face_sample[:240])

    print("=== GLTF SCENE STRUCTURE ===")
    for item in records:
        if item["extension"] == ".gltf":
            gltf = json.loads(zf.read(item["path"]).decode("utf-8"))
            print(f"--- {item['path']} ---")
            print("asset:", gltf.get("asset"))
            print("scene:", gltf.get("scene"), "scenes:", gltf.get("scenes"))
            for i, mesh in enumerate(gltf.get("meshes", [])):
                for pi, primitive in enumerate(mesh.get("primitives", [])):
                    print("mesh", i, mesh.get("name"), "primitive", pi,
                          "attributes", primitive.get("attributes"),
                          "indices", primitive.get("indices"),
                          "material", primitive.get("material"),
                          "mode", primitive.get("mode", 4))
            for i, node in enumerate(gltf.get("nodes", [])):
                print("node", i, node.get("name"), "mesh", node.get("mesh"),
                      "children", node.get("children"),
                      "translation", node.get("translation"),
                      "rotation", node.get("rotation"),
                      "scale", node.get("scale"),
                      "matrix", node.get("matrix"))
            for i, material in enumerate(gltf.get("materials", [])):
                print("material", i, material.get("name"),
                      "pbr", material.get("pbrMetallicRoughness"))
            print("images:", gltf.get("images"))
            print("buffers:", gltf.get("buffers"))
            print("bufferViews:", len(gltf.get("bufferViews", [])),
                  "accessors:", len(gltf.get("accessors", [])))

Path("asset_inventory.json").write_text(
    json.dumps(records, indent=2, ensure_ascii=False), encoding="utf-8"
)
