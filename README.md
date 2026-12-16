# Free Fire Clone Engine — Offline Android Prototype

An original third-person Battle Royale prototype built in C++17 and OpenGL ES 3 for Android 32-bit (ARMv7) and 64-bit (ARM64) devices. Gameplay is offline; the app does not request Internet permission.

This is an evolving prototype, not a finished or exact reproduction of Free Fire. It uses the supplied character, Bermuda map, AK47, Gloo Wall and UI images. The game code and gameplay systems are independently implemented.

## Integrated game assets

The build imports assets from FREEFIRECLONE.zip automatically:

- Bunny character — OBJ with five separated mesh objects, UVs, five material slots and supplied character textures.
- Bermuda map — supplied glTF scene converted to OBJ/MTL, retaining node transforms, positions, normals, UVs and material texture references.
- AK47 — OBJ weapon model and its texture, attached to the third-person player.
- Gloo Wall — OBJ deployable model and texture, with a limited placement count.
- UI art — loading background, lobby background and Kix Studio logo.

The importer writes app/src/main/assets/asset_catalog.json and docs/ASSET_CREDITS.md. It also preserves the original ZIP at the repository root. The Bunny, AK47 and Gloo Wall OBJ files referenced MTL files that were absent from the ZIP; the importer creates MTL files and maps the supplied images by the OBJ material-slot order. Confirm third-party redistribution rights before making a public release.

## Current gameplay systems

- Bermuda world scaled to approximately 320 world units; player character normalized to approximately 1.48 world units tall.
- Third-person follow camera with drag-to-look and wider map framing.
- On-screen joystick, fire, jump, reload, sprint, crouch and Gloo Wall controls.
- Procedural walk/run swing for separated character mesh parts, body bob and matching bot movement animation.
- C++ acceleration, friction, gravity, approximately 1.2 m jump impulse, terrain-following movement and controlled landing.
- Terrain height sampling from the imported terrain/road triangles, plus static building/rock/bridge bounds and Gloo Wall collision.
- Six offline bots with pursuit, facing, movement animation and close/ranged attack behaviour.
- AK47 hitscan firing prototype, recoil, magazine, reload, health and elimination tracking.
- Floating damage numbers above hit enemies, a hit-marker response and elimination label.
- Shrinking safe-zone scaled for the larger island.
- Up to three deployable Gloo Walls.
- OBJ/MTL loading with positions, normals, UVs and PNG/JPEG textures through stb_image.

The current movement and bot behaviour are gameplay approximations, not a claim of identical Free Fire physics. The Bunny model does not include a skeletal animation rig in the supplied OBJ, so the current movement animation is procedural mesh-part animation; a full armature/skin animation system is still a future improvement. Detailed triangle/capsule collision, cover navigation, projectile ballistics, loot and inventory remain on the roadmap.

## Build

Install Android Studio / SDK, Java 17, CMake 3.22.1 and Android NDK 27.2.12479018.

The automated GitHub Actions workflow:
1. Imports the supplied ZIP and validates model, UV, material, texture and map-object references.
2. Saves extracted runtime assets to main.
3. Runs native tests and builds a debug APK containing ARMv7 and ARM64 native libraries.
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

See docs/ROADMAP.md for upcoming systems and docs/ASSET_CREDITS.md for asset provenance.
