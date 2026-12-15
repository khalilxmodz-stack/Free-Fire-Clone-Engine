# Custom Blender models

Place the exported models here before building:

- player.obj — your character mesh.
- map.obj — your island / level mesh.

The first prototype reads OBJ vertex positions, normals and triangulated polygon faces from these paths. Keep the character upright with its feet near Y=0. The loader automatically normalizes the character height to about 1.8 world units and centers its X/Z origin.

For the island, keep the playable ground centered near the origin. The engine scales the largest horizontal dimension to roughly 90 world units. OBJ material and texture files are not wired into the first prototype yet; visual fallback geometry is rendered until a model is supplied.
