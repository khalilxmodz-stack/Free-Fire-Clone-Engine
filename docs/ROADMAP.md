# Development roadmap

## Milestone 0.1 — Android playable foundation
- [x] Native Android Activity and OpenGL ES 3 renderer.
- [x] C++ third-person camera and touch controls.
- [x] Six offline AI opponents.
- [x] Basic hitscan weapon, magazine, reload and health.
- [x] Shrinking safe-zone and out-of-zone damage.
- [x] ARMv7 and ARM64 APK build pipeline.
- [x] Native safe-zone tests and CI project checks.

## Milestone 0.2 — Asset integration and movement
- [x] Import supplied Bunny character, Bermuda map, AK47 and Gloo Wall assets.
- [x] Convert the provided glTF map to OBJ while retaining node transforms and UVs.
- [x] Parse OBJ positions, UVs, normals, material libraries and material sections.
- [x] Load PNG/JPEG textures through stb_image and OpenGL ES.
- [x] Render the player, AK47, map and placed Gloo Wall models.
- [x] Add sprint, crouch and Gloo Wall touch actions.
- [x] Add terrain-height sampling and simple static-object collision.
- [ ] Test model scale, texture orientation and terrain collision on physical ARMv7/ARM64 phones.
- [ ] Add smooth skeletal animation for the Bunny character.
- [ ] Replace approximate map bounds with detailed capsule/triangle collision.

## Milestone 0.3 — Combat and bot quality
- [ ] Weapon sway, muzzle flash, tracer and impact effects.
- [ ] Better hit zones, armour, health items and inventory.
- [ ] Bot perception, cover selection and navigation.
- [ ] Loot spawners and weapon pickup/weapon switching.
- [ ] Match countdown, staged safe-zone phases and victory results.

## Milestone 0.4 — Mobile polish
- [ ] Frame-time profiling and LOD for low-end devices.
- [ ] Texture compression and GPU memory budgets.
- [ ] Audio, haptics, settings and local save data.
- [ ] Device tests on Android 32-bit and 64-bit hardware.

## Fidelity and asset policy
The project aims for responsive mobile Battle Royale controls and familiar mechanics, but is not an exact reproduction of proprietary Free Fire internals. The code remains original. Asset credits and known licensing gaps are documented in docs/ASSET_CREDITS.md.
