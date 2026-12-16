#!/usr/bin/env python3
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
REQUIRED = [
    "settings.gradle", "build.gradle", "app/build.gradle",
    "app/src/main/AndroidManifest.xml", "app/src/main/cpp/CMakeLists.txt",
    "app/src/main/cpp/native-lib.cpp",
    "app/src/main/java/com/khalilxmodz/battleroyale/MainActivity.java",
    "app/src/main/java/com/khalilxmodz/battleroyale/GameSurfaceView.java",
    "app/src/main/java/com/khalilxmodz/battleroyale/HudOverlay.java",
    "engine/include/GameRules.hpp", "engine/src/GameRules.cpp",
    "engine/src/GameEngine.cpp", "engine/src/ObjLoader.cpp",
    "engine/src/stb_image_impl.cpp", "engine/tests/GameRulesTests.cpp",
    "third_party/stb_image.h", "tools/import_assets.py", "tools/verify_assets.py",
    "app/src/main/assets/asset_catalog.json",
    "app/src/main/assets/models/player.obj", "app/src/main/assets/models/map.obj",
    "app/src/main/assets/models/ak47.obj", "app/src/main/assets/models/gloo_wall.obj",
]

def fail(message: str) -> None:
    print(f"[project-check] FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)

missing = [name for name in REQUIRED if not (ROOT / name).is_file()]
if missing:
    fail("missing required files: " + ", ".join(missing))

gradle = (ROOT / "app/build.gradle").read_text(encoding="utf-8")
for abi in ("armeabi-v7a", "arm64-v8a"):
    if abi not in gradle:
        fail(f"Android ABI not configured: {abi}")
if "versionName '0.2.0'" not in gradle:
    fail("Android version was not advanced to 0.2.0")

manifest = (ROOT / "app/src/main/AndroidManifest.xml").read_text(encoding="utf-8")
if "android.permission.INTERNET" in manifest:
    fail("offline prototype must not request Internet permission")

cmake = (ROOT / "app/src/main/cpp/CMakeLists.txt").read_text(encoding="utf-8")
for source in ("GameEngine.cpp", "ObjLoader.cpp", "GameRules.cpp", "stb_image_impl.cpp"):
    if source not in cmake:
        fail(f"native source is not part of CMake target: {source}")

engine = (ROOT / "engine/src/GameEngine.cpp").read_text(encoding="utf-8")
for feature in ("kMapWorldSize=320.0f", "DrawAnimatedCharacter",
                "DamagePopup", "velocity.y=6.2f", "HIT,%d"):
    if feature not in engine:
        fail(f"gameplay improvement missing: {feature}")

hud = (ROOT / "app/src/main/java/com/khalilxmodz/battleroyale/HudOverlay.java").read_text(encoding="utf-8")
if "ELIMINATION" not in hud or "hitMarker" not in hud:
    fail("floating hit-damage HUD is not wired")

print("[project-check] Android 32/64 ABI, world scale, movement animation, jump and hit HUD: PASS")
