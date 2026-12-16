# Development roadmap

## Milestone 0.1 — Android playable foundation
- [x] Native Android Activity and OpenGL ES 3 renderer.
- [x] C++ third-person camera and multi-touch controls.
- [x] Six offline AI opponents.
- [x] Hitscan weapon, magazine, reload and health.
- [x] Shrinking safe-zone and outside-zone damage.
- [x] ARMv7 and ARM64 APK build pipeline.
- [x] Native tests and CI project checks.

## Milestone 0.2 — Imported assets and mobile gameplay
- [x] Import supplied Bunny character, Bermuda map, AK47 and Gloo Wall assets.
- [x] Convert supplied glTF map to OBJ while retaining node transforms and UVs.
- [x] Preserve semantic Terrain, Building, Water, RockWall and Bridge map groups.
- [x] Parse OBJ positions, UVs, normals, material libraries and material sections.
- [x] Load PNG/JPEG textures through stb_image and OpenGL ES.
- [x] Render textured character, map, AK47 and placed Gloo Wall models.
- [x] Scale the island to a 320-unit world and adjust player/camera proportions.
- [x] Add procedural walk/run swing to the separated character mesh parts.
- [x] Add sprint, crouch, revised jump arc, terrain following and controlled landing.
- [x] Add map-object and Gloo Wall collision.
- [x] Add floating damage numbers and hit-marker feedback.
- [ ] Validate proportions, animation pivots and terrain contact on physical ARMv7/ARM64 phones.
- [ ] Replace procedural mesh-part animation with a true skeletal rig when a rigged model is available.
- [ ] Replace approximate bounds with detailed capsule/triangle collision and stair handling.

## Milestone 0.3 — Combat and bot quality
- [ ] Weapon sway, muzzle flash, tracer and impact effects.
- [ ] Hit zones, armour, health items and inventory.
- [ ] Bot perception, cover selection, obstacle avoidance and pathfinding.
- [ ] Loot spawners and weapon pickup/weapon switching.
- [ ] Match countdown, staged safe-zone phases and victory results.

## Milestone 0.4 — Mobile polish
- [ ] Frame-time profiling and LOD for low-end devices.
- [ ] Texture compression and GPU memory budgets.
- [ ] Audio, haptics, settings and local save data.
- [ ] Device tests on Android 32-bit and 64-bit hardware.

## Fidelity and asset policy
The project aims for responsive mobile Battle Royale controls and familiar mechanics, but does not claim to reproduce proprietary Free Fire internals exactly. The code remains original. Asset credits and known licensing gaps are documented in docs/ASSET_CREDITS.md.
