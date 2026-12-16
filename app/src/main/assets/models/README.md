# Runtime models and textures

The CI importer extracts FREEFIRECLONE.zip before packaging the Android app. Do not rename generated runtime files manually; update tools/import_assets.py and run tools/verify_assets.py instead.

## Imported runtime models

- models/player.obj + models/player.mtl — Bunny character, five separated mesh objects, five supplied material images in models/player_textures/.
- models/map.obj + models/map.mtl — Bermuda scene converted from glTF, with original node transforms, UVs, material sections and two base-colour textures.
- models/ak47.obj + models/ak47.mtl — AK47 weapon model and supplied texture.
- models/gloo_wall.obj + models/gloo_wall.mtl — deployable Gloo Wall model and supplied texture.

## Texture loading

The native OBJ loader reads position, UV and normal indices and resolves MTL map_Kd paths relative to each OBJ. OpenGL ES uploads PNG/JPEG textures through stb_image. If a model or material is not found, the game displays a fallback.

## World scale and movement

- The converted Bermuda map's largest horizontal dimension is normalized to approximately 320 world units.
- The playable world bounds are approximately -148 to +148 on X/Z.
- The character is normalized to approximately 1.48 world units tall and centered horizontally with feet at Y=0.
- The camera follows farther back to keep the island and the smaller character in proportion.
- Terrain height is sampled from the imported Terrain and Road triangles over a 224 × 224 grid.
- Static groups named Building, RockWall and Stone_Bridge are used for approximate blocking bounds.
- The character's separated OBJ parts receive procedural walk/run swing and body bob. This is not skeletal animation; the supplied OBJ has no armature.

asset_catalog.json records all imported source paths and in-game roles.
