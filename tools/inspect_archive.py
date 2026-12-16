#!/usr/bin/env python3
from __future__ import annotations
import json
import sys
import zipfile
from pathlib import Path

archive = Path(sys.argv[1] if len(sys.argv) > 1 else "FREEFIRECLONE.zip")
if not archive.is_file():
    raise SystemExit(f"Asset archive not found: {archive}")
if not zipfile.is_zipfile(archive):
    raise SystemExit(f"Invalid ZIP archive: {archive}")

records = []
extensions = {}
with zipfile.ZipFile(archive) as zf:
    for info in sorted(zf.infolist(), key=lambda x: x.filename.lower()):
        if info.is_dir():
            continue
        name = info.filename.replace("\\", "/")
        suffix = Path(name).suffix.lower()
        extensions[suffix or "<no extension>"] = extensions.get(suffix or "<no extension>", 0) + 1
        low = name.lower()
        role = "other"
        if suffix == ".obj":
            if any(k in low for k in ("player", "character", "hero", "soldier", "avatar", "body")):
                role = "player model candidate"
            elif any(k in low for k in ("map", "island", "terrain", "world", "level", "scene")):
                role = "map model candidate"
            else:
                role = "unclassified OBJ model"
        elif suffix == ".mtl":
            role = "material library"
        elif suffix in (".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp"):
            if any(k in low for k in ("ui", "button", "hud", "icon", "crosshair", "logo")):
                role = "UI image"
            elif any(k in low for k in ("map", "terrain", "ground", "grass", "rock", "tree", "wood", "wall", "building")):
                role = "environment texture candidate"
            elif any(k in low for k in ("player", "character", "body", "skin", "cloth")):
                role = "character texture candidate"
            else:
                role = "texture/image"
        records.append({
            "path": name,
            "size": info.file_size,
            "compressed_size": info.compress_size,
            "extension": suffix,
            "suggested_role": role,
        })

print("=== FREEFIRECLONE ZIP INVENTORY ===")
print(f"Archive: {archive} ({archive.stat().st_size:,} bytes)")
print(f"Files: {len(records)}")
print("Extensions:")
for ext, count in sorted(extensions.items()):
    print(f"  {ext}: {count}")
print("Asset files:")
for item in records:
    print(f"  [{item['suggested_role']}] {item['path']} ({item['size']:,} bytes)")
Path("asset_inventory.json").write_text(
    json.dumps(records, indent=2, ensure_ascii=False), encoding="utf-8"
)
