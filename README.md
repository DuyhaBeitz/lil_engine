# Lil Engine - Advanced Rendering Branch
## C++ game engine with an editor
![huh](https://github.com/DuyhaBeitz/lil_engine/blob/advanced_rendering/assets/screenshot_advanced_render.png)
## Features:
- Reflection system (write your class, specify reflected fields and use it in the editor)
- Serialization (load/save your objects or scenes)
- Crossplatform (advanced rendering is Desktop only, for more platforms see master branch)

## Usage:
You still write your regular raylib code + Lil::api

See [src/main.cpp](src/main.cpp) and [src/LilEditor/LilEditor.cpp](src/LilEditor/LilEditor.cpp) for more

## Project assets

Asset handles are paths relative to the project's `assets/` directory. Use forward
slashes and include the extension. For example, `cars/red/body.png` and
`cars/blue/body.png` are distinct texture handles. Existing root-level names
still work. `None` and the `Gen_` prefix are reserved.

The Models, Textures, Sounds and Fonts panels share the current directory.
Use **New folder** to create a directory, **Up** to go back, and **Import folder**
or drag and drop to copy a whole pack into the current directory. The editor
copies everything before loading the supported files. Use a folder for a glTF
with external buffers or textures. Manifests and other sidecars stay on disk.
A JSON file dropped separately still opens as a scene. **Files on disk** lists
only files supported by the current panel and lets you load them in place.

**Project folders** and **Imported in this folder** scroll independently. The
browser moves above the imported list in narrow panels. Expand **Generated
assets** below the imported list to see resources generated across the project.

```cpp
namespace Assets = Lil::Assets;

// Load a project file. The model and animation library share a path.
Assets::ModelAdd("assets/characters/pilot.glb");
Assets::AnimationLibAdd("assets/characters/pilot.glb");
Assets::Model pilot("characters/pilot.glb");

// Copy an external file to a specific key and load the project copy.
Assets::TextureAdd("ui/icons/play.png", "/downloads/play.png");
Assets::FontAdd("ui/title.ttf", "/downloads/title.ttf", Assets::default_font_settings);

// Import once. Code can choose which files to load from the returned keys.
auto files = Assets::ImportFolder("/downloads/vehicles", "packs");
Assets::ModelAdd(Assets::AssetPath("packs/vehicles/car.gltf"));
```

`ImportFile(source, directory)` returns a single key. `ImportFolder(source, directory)`
returns all file keys and keeps the source directory's name. Both create missing
parent directories. Use `CreateDirectory("ui/icons")` to make an empty folder.
Files already inside the project keep their paths. External imports reject conflicting destinations with an exception. Identical files can
be reused. Import packs during development and ship the resulting tree with the
game. Loading a scene only needs the local copies.

### Material identity

For glTF and GLB, scenes store the source material index with each material's
settings. The default material has index `-1`. Generated texture keys include the
model path, source index and map role. This keeps surface assignments stable
across r3d and lil3d, even with duplicate names or an unused material. The Basic
renderer still has fewer shading features. Other model formats use native slots.

Older scenes have positional lists. The loader recognizes raylib's leading
default and maps compact lists to used materials. For ambiguous legacy lists,
check the assignments on the original backend before resaving. Reordering
materials in the source file itself changes their identities.

### 3D textures and particles

Submit textures between `Lil::Render::BeginScene()` and `EndScene()`. They are
unlit, double-sided, alpha blended and depth-tested against the scene. A quad
is centered at its position. X and Y scale give its full width and height in
world units. Set their ratio to match the image if you want to preserve its
aspect ratio.

```cpp
using namespace Lil::Render;
Lil::Assets::Texture icon = "ui/marker.png";
Transform t = TRANSFORM_EMPTY;
t.translation = {0, 2, 0};
t.scale = {2, 1, 1};
DrawTexture3D(icon, t);                 // Local XY plane

t.translation.y = 4;
DrawBillboard3D(icon, t, YELLOW);       // Faces the current camera

InstanceInfo markers[2];
markers[0].position = {-2, 1, 0};
markers[1].position = { 2, 1, 0};
markers[1].color = RED;
DrawBillboard3DInstanced(icon, markers);
markers[0].position.z = markers[1].position.z = -3;
DrawTexture3DInstanced(icon, markers);
```

Billboards keep local Z rotation for spin. Each view computes its own facing
direction. Instances use hardware instancing on GL 3.3+ and ES 3.0, with a
regular raylib vertex batch on GL 2.1 and ES 2.0.

Add **TextureParticleEmitterComponent** in the editor and choose a texture
in the texture key field. It shares emission, motion, lifetime, size and
playback controls with **ParticleEmitterComponent**. Particles are square
billboards. Their color and opacity interpolate from start to end.

### Decals

Add **DecalComponent** and choose a texture in the editor or call
`SetTexture(handle)`. The component's world transform centers and rotates
the decal. Local X and Z scale set its width and height. Both backends
project onto opaque geometry inside the box. Y scale sets projection depth.

### Model colliders

In **ColliderComponent**, add a shape and select **Model (convex hull)**.
Choose a loaded model and set its scale to match the visual model. Use the
shape's local position and rotation to align it. The hull encloses all meshes
in their original pose and fills gaps and concavities. For an archway or
other open structure, use several shapes or separate simplified models.

In **VehicleConfig**, select a body-only model in **chassis_model** and adjust
**chassis_scale**. The wheel mounts still use the vehicle dimensions. Wheels
included in the selected file become part of the hull. Leave the model at
`None` to keep the box chassis.

After physics initialization and model loading, the same shape is available
to game code through the physics system.

```cpp
auto hull = Lil::Physics().GenerateModelCollider("cars/body.glb", {1, 1, 1});
if (hull) {
    // Use hull as the shape in Jolt body creation settings.
}
```

The engine caches one hull per model revision and shares it across scales.
Scenes save the source key and scale. If a solid hull cannot be built, the
API returns null, components skip that shape, and vehicles use the box.

### Asset integration tests

Build the optional `asset_tests` target in each desktop build with
`-DBACKEND=Basic` or `-DBACKEND=Advanced`. With a display available, run
`asset_tests save` in an empty temporary directory, then `asset_tests load`
from each build in that directory. Repeat with the other writer in a fresh
directory. Run `asset_tests legacy` from the repository root to check the
existing scene's assets.

## NOTE:
Right now I use precompiled lib binaries (*.a) for quick builds, they are only for linux and web, for other platforms you might want to use fetch content or compile libs yourself

## TODO:
- networking (Probably desktop only)
