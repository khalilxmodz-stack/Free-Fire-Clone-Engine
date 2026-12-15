# Development roadmap

## Milestone 0.1 — Android playable foundation
- [x] Native Android Activity and OpenGL ES 3 surface.
- [x] C++ runtime with a follow camera and touch input.
- [x] Temporary training environment and player placeholder.
- [x] Six simple AI opponents for offline combat testing.
- [x] Basic hitscan firing, magazine, reload and health.
- [x] Shrinking safe-zone rule and outside-zone damage.
- [x] OBJ geometry loader for player and map assets.
- [x] ARMv7 and ARM64 APK build pipeline.
- [x] Host-side safe-zone unit test.
- [ ] Integrate the creator's actual player and island OBJ files.
- [ ] Verify rendering and touch feel on physical 32-bit and 64-bit devices.

## Milestone 0.2 — Character and world fidelity
- Skeletal animation and animation state machine.
- OBJ material/MTL and texture support, then glTF/GLB import.
- Real capsule movement, stair handling, slopes and collision mesh.
- Weapon model sockets, muzzle flash, projectile/tracer effects and recoil.
- Better bot perception, cover seeking, pathfinding and weapon use.
- Loot pickups, inventory, armor, healing and weapon switching.

## Milestone 0.3 — Battle Royale match loop
- Drop/spawn flow, match timer and staged safe-zone phases.
- Multiple buildings and indoor navigation.
- Match results, pause/settings and local save data.
- Performance profiling on low-end ARMv7 and ARM64 devices.

## Fidelity policy
The project aims to reproduce broad Battle Royale play patterns and responsive mobile controls. It does not copy Free Fire source code, proprietary assets, maps, sounds, branding or exact protected UI artwork. The game will use the creator's own Blender assets and original implementation.
