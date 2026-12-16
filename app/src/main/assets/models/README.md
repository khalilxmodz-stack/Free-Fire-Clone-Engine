# Runtime models and textures

The CI importer extracts FREEFIRECLONE.zip before packaging the Android app. Do not rename generated runtime files manually; update tools/import_assets.py and run tools/verify_assets.py instead.

## Imported runtime models

- models/player.obj + models/player.mtl — Bunny character, five supplied material images in models/player_textures/.
- models/map.obj + models/map.mtl — Bermuda scene converted from the supplied glTF, with original UVs, node transforms, material slots and two base-colour images.
- models/ak47.obj + models/ak47.mtl — AK47 weapon and its supplied texture.
- models/gloo_wall.obj + models/gloo_wall.mtl — deployable Gloo Wall and its supplied texture.

## Texture loading

The native OBJ loader reads position, UV and normal indices and resolves MTL map_Kd paths relative to each OBJ. OpenGL ES uploads PNG/JPEG textures through stb_image. If a model or material is not found, the game falls back to a simple placeholder.

## Coordinate conventions

- Keep the character feet close to local Y=0. At runtime the character height is normalized to 1.8 world units.
- The map is centered horizontally and its largest X/Z dimension is normalized to about 90 world units.
- Static map object names are retained by the map converter. The current physics prototype uses object bounds for building/rock/bridge blocking and a sampled height grid from terrain/road triangles.
- asset_catalog.json records all imported source paths and in-game roles.
