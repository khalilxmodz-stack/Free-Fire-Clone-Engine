# Free Fire Clone Engine — Offline Android Prototype

An original third-person Battle Royale prototype built in C++17 and OpenGL ES 3 for Android 32-bit (ARMv7) and 64-bit (ARM64) devices. Gameplay is offline; the app does not request Internet permission.

This is an evolving prototype, not a finished or exact reproduction of Free Fire. It uses the supplied character, Bermuda map, AK47, Gloo Wall and UI images. The game code and gameplay systems are independently implemented.

## Integrated game assets

The build imports assets from FREEFIRECLONE.zip automatically:

- Bunny character — OBJ with UV coordinates, five material slots and supplied character textures.
- Bermuda map — supplied glTF scene converted to OBJ/MTL while preserving node transforms, positions, normals, UVs and texture references.
- AK47 — OBJ weapon model and its texture, attached to the third-person player.
- Gloo Wall — OBJ deployable model and texture, with a limited placement count.
- UI art — loading background, lobby background and Kix Studio logo.

The importer writes app/src/main/assets/asset_catalog.json and docs/ASSET_CREDITS.md. It also preserves the original ZIP at the repository root. The Bunny, AK47 and Gloo Wall OBJ files referenced MTL files that were absent from the ZIP; the importer creates MTL files and maps the supplied images by the OBJ material-slot order. Confirm third-party redistribution rights before making a public release.

## Current gameplay systems

- Third-person follow camera with drag-to-look.
- On-screen joystick, fire, jump, reload, sprint and crouch controls.
- C++ movement acceleration, friction, gravity, jumping and terrain height sampling.
- Collision checks against imported map object bounds and placed Gloo Walls.
- Six offline bots with pursuit and close/ranged damage behaviours.
- AK47 hitscan firing prototype, recoil, magazine, reload, health and elimination tracking.
- Shrinking safe-zone with damage outside the circle.
- Up to three deployable Gloo Walls.
- OBJ/MTL loading with UVs and PNG/JPEG texture loading.

Physics and AI are still approximate. Animation rig playback, detailed mesh collision, cover/pathfinding, weapon ballistics and full inventory/loot systems remain on the roadmap.

## Build

Install Android Studio / SDK, Java 17, CMake 3.22.1 and Android NDK 27.2.12479018.

The automated GitHub Actions workflow:
1. Imports the supplied ZIP and validates every model/material/texture reference.
2. Saves extracted runtime assets to main.
3. Builds a debug APK containing ARMv7 and ARM64 native libraries.
4. Publishes the APK as a downloadable workflow artifact.

For a local build, run:

    python3 tools/import_assets.py FREEFIRECLONE.zip
    python3 tools/verify_assets.py
    gradle assembleDebug

APK output:

    app/build/outputs/apk/debug/app-debug.apk

## Native rules tests

    cmake -S app/src/main/cpp -B build/host -DCMAKE_BUILD_TYPE=Release
    cmake --build build/host --parallel
    ctest --test-dir build/host --output-on-failure
    python3 tools/verify_project.py

## Open-source references

The architecture draws on public examples and ideas without copying source code or proprietary assets:

- Skylicht Engine — C++ engine architecture and Android/OpenGL ES support.
- bgfx — cross-platform renderer design.
- GamePlay — mobile game engine architecture.
- stb_image — single-header image decoding, public domain or MIT.

See docs/ROADMAP.md for upcoming systems and docs/ASSET_CREDITS.md for asset provenance.
