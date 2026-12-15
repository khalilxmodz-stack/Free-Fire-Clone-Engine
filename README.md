# Free Fire Clone Engine — Android Offline Prototype

An original offline third-person Battle Royale prototype for Android, written in C++17 with an Android Java shell and an OpenGL ES 3 renderer. The project is designed for both **ARMv7 (32-bit)** and **ARM64 (64-bit)** devices.

> This is the first playable-engine foundation, not a finished Free Fire replacement. The current scene uses temporary geometry until the creator's own Blender OBJ character and island are added.

## Current prototype

- Third-person follow camera and landscape touch layout.
- Left virtual joystick, right-side camera swipe, fire, jump and reload controls.
- C++ player movement, gravity and jump.
- Six basic offline AI opponents.
- Hitscan weapon prototype, 30-round magazine, reload, health and elimination count.
- Shrinking safe-zone rule and damage outside the zone.
- OBJ geometry loader for custom player and map meshes.
- No Internet permission and no online services.
- Android APK build for ARMv7 and ARM64.

## Technology

- C++17 native game runtime
- Android NDK 27.2
- OpenGL ES 3.0
- CMake 3.22.1
- Android Gradle Plugin 8.6.1 / Gradle 8.7
- Java Activity + GLSurfaceView touch/HUD layer

## Add your Blender models

Copy your exported files to:

- app/src/main/assets/models/player.obj
- app/src/main/assets/models/map.obj

The first loader reads OBJ vertex positions, vertex normals and polygon faces. The player mesh is automatically normalized to about 1.8 world units high. The map's largest horizontal dimension is normalized to about 90 world units. Read app/src/main/assets/models/README.md before exporting.

OBJ materials and texture images are not rendered yet. The app displays placeholder geometry if either OBJ file is absent.

## Build locally

Install Android Studio / Android SDK, Java 17, CMake 3.22.1 and NDK 27.2.12479018, then run the following command:

    gradle assembleDebug

The APK contains both ABIs. Output:

    app/build/outputs/apk/debug/app-debug.apk

Run host-side game-rule tests:

    cmake -S app/src/main/cpp -B build/host -DCMAKE_BUILD_TYPE=Release
    cmake --build build/host --parallel
    ctest --test-dir build/host --output-on-failure
    python3 tools/verify_project.py

## Open-source research

The architecture is informed by public engine examples, without copying their code or assets:

- [Skylicht Engine](https://github.com/skylicht-lab/skylicht-engine) — C++ engine architecture and Android/OpenGL ES support.
- [Rohan-Rathee Physics-Engine](https://github.com/Rohan-Rathee/Physics-Engine) — example separation of renderer, character, physics, camera and AI systems (MIT-licensed repository).
- [bgfx](https://github.com/bkaradzic/bgfx) — reference for cross-platform rendering backends, including Android and OpenGL ES.
- [GamePlay](https://github.com/gameplay3d/gameplay) — cross-platform C++ mobile game-engine reference (Apache-2.0).

The first build deliberately uses a small custom OpenGL ES renderer instead of importing a large desktop-first engine. This keeps the initial Android package and dependency surface manageable.

## CI

GitHub Actions runs native safe-zone tests and builds the Android debug APK for ARMv7 + ARM64 on every push to main. The APK is published as a workflow artifact.

See docs/ROADMAP.md for upcoming work.
