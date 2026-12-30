# 🌍 3D render worlds

This guide explains what the 3D renderer draws: render worlds, the mesh instances that place meshes in them, how instances and lights keep their handles, how to find what lies under the pointer, how nodes keep their meshes and lights in the world and how skinned and morphed instances bend. The [materials guide](materials.md) covers how each surface draws and reflects light, the [lighting guide](lighting.md) the lights and shadows of a world, the [decals guide](decals.md) the pictures that a world projects onto its surfaces, the [reflection probes guide](reflection-probes.md) what the surfaces of a room mirror, the [light probes guide](light-probes.md) the light that its walls throw back, and the [performance guide](performance.md) how far instances draw, how surfaces hide others and how to move many instances in one call. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#graphics3drenderworldworld) lists every function and property.

## What a render world is

A render world holds mesh instances, lights, decals, reflection probes, grids of light probes and volumes of fog. An instance places one [mesh](meshes.md) in the world with a world matrix in meters and draws each submesh of the mesh with a material, a light lights the instances of its world, a decal lays a picture over them, a reflection probe gives those inside its box a room to mirror, a grid of light probes gives them the light that the room throws back, and a [volume of fog](fog.md#volumes-of-fog) fills a part of the world with smoke, steam or dust. Each [world of nodes](../lua-api/nodes.md#world), such as the one that a scene owns, holds one render world, which [`graphics3d.renderWorld(world)`](../lua-api/graphics3d.md#graphics3drenderworldworld) returns. A render world knows nothing of nodes or physics, so an app fills it directly, and the 3D tree of its world keeps it through its components. Views draw a world through their [cameras](cameras.md), as the [rendering guide](rendering.md) explains.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local red = graphics3d.newMaterial({baseColor = {r = 1, g = 0.2, b = 0.2, a = 1}})
local marker = world:add({mesh = mesh, materials = {red}, transform = m.compose({0, 0, -5})})
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -2, -1)})
```

## Instances and their handles

The function `world:add` returns a `MeshInstance3D`, whose properties read and write the world. The handle stays valid until the instance is removed. A removed instance reads `valid` as `false`, and its other properties raise an error. A later instance never takes the handle of a removed one, so a handle that an app kept by mistake never moves another object. An instance keeps its world alive, and a world takes only its own instances.

```lua
marker.tint = {r = 1, g = 1, b = 0.5, a = 1}
marker.visible = false
world:remove(marker)
print(marker.valid) -- false
```

The `castsShadows` of an instance, `true` by default, says whether it casts the shadows of the lights that cast them, and its `receivesShadows`, `true` by default too, whether shadows fall on it. The `shadowOnly` of an instance, `false` by default, keeps it out of every view while it still casts them. The `layers` of an instance pick the cameras that see it: a camera draws the instances whose `layers` share a bit with its own, so an app can keep a view model or a minimap marker out of the main view.

A light keeps its handle the same way: `world:removeLight` removes it, a removed light reads `valid` as `false`, and a later light never takes the handle of a removed one.

## Picking

Picking finds the instance under the pointer or along any ray, such as the object a person taps, the spot a tool paints on or the ground under a cursor. The function `world:raycast` returns the hit closest to the start of a `Ray3D`, or `nil`, `world:raycastAll` returns the list of the hits of every instance that the ray meets, from its start, and `camera:ray` makes the ray under a point of the screen. A hit tells the instance, the copy of its batch, the submesh and the triangle it hit, the point and the normal in the world, the smooth normal and the texture coordinate at that point, whether the ray met the front of the triangle or a cap, and its distance. It tests the real triangles of each mesh, so a tap on the gap of a ring or the hole of a doughnut passes through to what lies behind.

Only meshes made with `pickable = true` take part, since a pickable mesh keeps its triangles on the CPU besides the GPU, and only the sprites, the texts, the lines, the points and the volumes whose `pickable` is `true`, and the panels of GUIs that are `interactive`. The ray reaches only the instances whose `layers` share a bit with the `layers` of its options, every layer by default, and only the visible instances unless its option `hidden` is `true`. It tests the sphere around each instance first, the sphere of each copy of a batch next, and then the tree of triangles of its mesh, which the mesh builds at its first pick and a dynamic mesh builds again at the first pick after an update, so a world of many instances answers fast. An instance of a mesh meets a ray as soon as the world holds it. A sprite, a text, a line, a point, a volume and a panel meet it where the last frame drew them, so a ray passes a new one until a view draws the world. The function `mesh:raycast` casts a ray in the space of the mesh, without a world.

A ray meets each thing as the person sees it:

- A [skinned or morphed](#skinned-and-morphed-instances) instance meets it in the pose that it holds, in every copy of its batch. The mesh bends its vertices on the CPU for the first ray that meets a pose and keeps them until another pose comes, so many rays against one pose cost one bend.
- A [sprite or a text](billboards.md#pick-a-billboard) that faces the camera meets it turned the same way. The option `camera` names the camera that the person looks through, which also gives the size of a billboard whose `screenSize` is `true`.
- A [line or a point](lines-and-points.md#pick-a-line-or-a-point) meets it within its width, and within the options `threshold`, in meters, and `screenThreshold`, in points of the screen, past its edge, so a finger finds a thin line.
- What [clip planes](materials.md#cutting-surfaces-with-planes) cut away lets the ray pass, so a tap into an opened engine meets the piston inside it. The ray ends at a [cap](materials.md#caps) that closes the cut where the body is solid behind it, so a tap on the section of a block finds the block and not what stands behind it. The planes of the clip groups and of the materials always count, and those of a camera count for a ray that names it in the option `camera`.
- A [volume](volumes.md#picking) meets it where half of the light of the ray is gone, so the ray goes through thin mist and stops at a bone.
- A vertex animation, a surface shader that moves its vertices, such as the leaves of a tree in the wind, and a cloud of splats move or draw on the GPU alone, so a ray meets the mesh as it was made or nothing at all. The [pick through the GPU](#picking-through-the-gpu) finds what a shader moves.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')

local selected

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') then
            local x, y = input.mousePosition()
            local hit = world:raycast(camera:ray(x, y), {layers = 1})
            if selected then
                selected.outline = nil
            end

            selected = hit and hit.instance
            if selected then
                selected.outline = {color = {r = 1, g = 0.8, b = 0.2, a = 1}, width = 3}
            end
        end
    end,
})
```

The selected instance shows by its [outline](rendering.md#outlines), a line of a constant width around its silhouette. The [spatial guide](spatial.md#exact-ray-casts-against-meshes) explains the tree of triangles that a ray walks, and the physics casts rays against bodies, which are shapes of their own and not the meshes that draw.

### Picking nodes

A scene of [3D nodes](nodes.md) asks its tree instead, which answers with the node: `tree:raycast(ray)` casts a ray, `tree:pick(camera, x, y)` finds the node that the person sees at a point of the screen and stays out of what the interface covers, and `tree:pickRect(camera, rect)` finds every node that a rectangle reaches, as [finding nodes by what they show](nodes.md#finding-nodes-by-what-they-show) explains. The render world selects its own instances in a rectangle with `world:queryFrustum` and the frustum that `camera:frustum` makes of it.

### Picking through the GPU

The function `graphics3d.pickAsync` finds the surface that a camera shows at a point of the screen by drawing it. The GPU draws the surfaces around the one pixel under the point with their numbers in place of their colors, and the answer arrives a few frames later without holding up a frame. It finds everything the camera shows, a mesh without `pickable`, a leaf that the wind moves and the hole of a masked texture alike, and the world keeps nothing on the CPU for it.

| | `world:raycast` | `graphics3d.pickAsync` |
| --- | --- | --- |
| Answers | At once | A few frames later, through a promise |
| Finds | Pickable meshes, sprites, texts, lines, points and volumes, and interactive panels | Every surface that the camera shows, besides splats |
| Tells | The instance, copy, submesh, triangle, normals, texture coordinates, point and distance | The instance, copy, submesh, point and distance |
| Serves | A press that acts now, a ray that starts anywhere, a tool that paints | A tap on a scene of large, moving or detailed meshes |

The function takes the point in design units, as `camera:ray` does. A point that the interface covers answers `nil`, since the person sees the button there and not the world behind it. The option `throughUi` looks through the interface.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') then
            local x, y = input.mousePosition()
            async.spawn(function()
                local found = graphics3d.pickAsync(world, camera, x, y, {owner = self}):await()
                if found then
                    print('The point shows copy ' .. found.copy .. ' at ' .. found.distance .. ' meters.')
                end
            end)
        end
    end,
})
```

The picks draw through the variant `outline` of the surfaces, so an app that lists its [features of 3D](rendering.md#features-of-3d) lists `outlines`, and `alphaMask` too where it picks blended surfaces with a texture or with colors of vertices. All the picks of a frame draw in that frame, each into an image of one pixel, and each draws the surfaces that its pixel reaches again, so a pick on every press costs little and a pick in every frame costs a part of a view. A device that samples no depth image refuses picks with a sentence.

### The interface in front

A ray starts anywhere, so the world cannot know what covers the screen in front of it. The function `ui.covering(x, y)` tells whether the interface covers a point of the screen, wherever the mouse and the fingers are, and the function [`ui.usingPointer`](../ui/ui.md#the-pointer) answers for the mouse or for one finger. Ask one of them before a ray acts on a press.

```lua
local input = require('haylen.input')
local ui = require('haylen.ui')

if input.mousePressed('left') and not ui.usingPointer() then
    local hit = world:raycast(camera:ray(input.mousePosition()), {camera = camera})
end
```

## Meshes of nodes

A scene built of 3D nodes shows a mesh at a node with the `mesh3d` component instead of code that copies the transform of every node to its instance each frame. The tree of a [world](../lua-api/nodes.md#world) shows its meshes in the render world of the same world, and `graphics3d.setMesh(component, mesh, materials)` gives a component the mesh and the materials it shows. Before each frame draws, the engine adds the instances that wait and places only the instances of the nodes whose world transform or visibility changed, so a scene of thousands of still meshes costs nothing to keep in place, and a frame of still nodes allocates nothing. The instance shows while its component is `visible` and its node is visible in the hierarchy, and it goes with its node, its component or its world. With the [`body3d` component of 3D physics](physics.md#bodies-made-of-nodes) on the same node, a crate falls and its mesh follows without a line of code each frame:

```lua
local world = scene.world(self)
physics3d.world(world)
local wood = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.4, b = 0.2, a = 1}})
local tree = nodes3d.tree(world)
local crate = tree:add({position = m.vec3(0, 3, 0)})
crate:addComponent('body3d', {size = m.vec3(1, 1, 1)})
graphics3d.setMesh(crate:addComponent('mesh3d'), graphics3d.newMesh(graphics3d.primitives.box()), {wood})
```

In C++, `Graphics3DPlugin::getRenderWorld` gives a `nodes::World` its render world, `Graphics3DPlugin::getMeshType` names the component type and `Graphics3DPlugin::setMesh` gives a component its mesh.

## Things with instances of their own

A sprite, a text or an effect of a plugin needs more than one place in a world: it makes its own meshes and materials and changes them as it plays. In C++ such a thing is a `RenderWorld3D::Part`, which `RenderWorld3D::addPart` adds to one world at a time. Before a view draws the world, the world asks each part to bring its instances up to date in `prepare`, and a part that leaves takes its instances out in `leave`. So its setters only note what changed, and a part that holds still costs one call. A part that depends on the views, such as one that turns to the camera or picks the size of its image, hears each view of the frame in `see`, one that brings detail over several frames, such as the chunks of a terrain, tells in `isLoading` that more is on its way, for which a [capture](rendering.md#captures) waits, as it does for the `holdLoading` of [a plugin of any language](rendering.md#scenes-of-plugins), and one whose surfaces show a view of the world, such as a mirror, draws it in `precede`. A part that changes the whole light of a view, such as the water around a camera that dives, gives the view a [post effect](post-processing.md) in `getEffect`, which runs before those that the camera names. The part gives it with a `revision`, a number that changes with what the part tells the effect, so a view that held still starts to gather its light again. A part whose `takesPointers` answers true hears in `handlePointer` the pointers whose rays meet its instances first, and `RenderWorld3D::point` casts one. A part answers in `owns` which instances are its own, by which `RenderWorld3D::findPart` finds the part of a hit, and one that draws without a pickable mesh, such as a quad that turns to the camera, tells in `raycast` where a ray meets it. The [sprites and texts](billboards.md) and the [panels of GUIs and the captions](world-guis.md) of the engine are such parts, and a plugin writes its own the same way.

```cpp
class Beacon final : public haylen::graphics3d::RenderWorld3D::Part {
  public:
    explicit Beacon(haylen::graphics3d::RenderWorld3D::InstanceOptions value) : options(std::move(value)) {}

    void prepare(haylen::graphics3d::RenderWorld3D& holder) override {
        if (!holder.contains(instance)) {
            instance = holder.add(options);
        }
    }

    void leave(haylen::graphics3d::RenderWorld3D& holder) noexcept override {
        if (holder.contains(instance)) {
            holder.remove(instance);
        }
    }

  private:
    haylen::graphics3d::RenderWorld3D::InstanceOptions options;
    haylen::graphics3d::MeshInstance3D instance;
};
```

## Skinned and morphed instances

An instance of a [skinned or morphed mesh](meshes.md#skinned-and-morphed-meshes) takes its own pose, so a hundred instances of one character mesh walk at a hundred different moments. An instance starts in the shape that its mesh was made in, with the identity for each joint and every morph weight at 0, and the GPU bends it in every pass that draws it: the views, the shadows it casts and the motion of temporal antialiasing and motion blur, which follow its last pose to the new one.

- `instance:setPose(skin, pose)` bends it by a pose of a [skin](animation.md#skins-and-palettes), as of the last `pose:computeModelMatrices()`.
- `instance:setPalette(buffer, first)` bends it by the rows of a palette in a `FloatBuffer`, 12 floats for each joint from the position `first`, as `skin:palette` and `batch:readPalettes` write them, so a [crowd](animation.md#crowds) poses every character in one call and hands each its palette.
- `instance:readPalette(buffer, first)` writes its palette into a buffer.
- `instance.dualQuaternions`, `false` by default, bends it by dual quaternions instead of matrices, which the GPU takes from the rotation and the translation of the matrix of each joint. Blended matrices shrink a joint that twists, such as a wrist that turns or a shoulder that rolls, into a thin candy wrapper, and blended dual quaternions keep its volume. A dual quaternion holds no scale, so a joint that the pose scales bends without its scale, and a palette that scales an axis of a joint to zero, such as a joint collapsed to hide a part, raises an error, since it holds no rotation.
- `instance.morphWeights` reads and writes the weights of its morph targets as a list, and `instance:writeMorphWeights(buffer, first)` takes them from a `FloatBuffer`, one for each target, which may lie below 0 or above 1 as glTF allows.

The mesh takes the first matrices of a palette, one for each of its joints, so the palette of a whole skin bends a mesh whose vertices name only some of its joints. The sphere around a posed instance follows the spheres of its joints, and morph weights grow it by the farthest that their targets move a vertex, so culling and shadows keep seeing a character that stretches its arms. [Picking](#picking) meets the instance in its pose. The copies of a [batch](surfaces.md#batches) of a skinned or morphed instance take its palette and its weights, so every copy shows its pose, and a crowd whose members each take a pose of their own draws them as instances, which the renderer still draws together in one call for each mesh and material.

```lua
local animation3d = require('haylen.animation3d')
local scene = require('haylen.scene')

local pose = animation3d.newPose(skeleton)
local knight = world:add({mesh = knightMesh, materials = {armor}})
local time = 0

scene.push({
    update = function(self, dt)
        time = time + dt
        pose:sample(walk, time % walk.duration)
        pose:computeModelMatrices()
        knight:setPose(skin, pose)
        knight.morphWeights = {0.5 + 0.5 * math.sin(time * 2)}
    end,
})
```

A frame where no palette and no weight changed sends nothing of them to the GPU, and a frame that poses many instances sends their palettes and weights in one upload. Each instance keeps its palette and weights in memory of its own while the world draws it, so a steady frame allocates nothing.

A device that runs compute programs and reads storage buffers in its vertex stages, on the [modern tier](post-processing.md#tiers), bends each skinned or morphed instance that casts shadows once in a frame where its pose changed, in the compute program of the shader package `preskin3d`, which writes the positions of its vertices into a storage buffer of the world before the first shadow map draws. So the cascades of the sun and the six faces of a point light read those positions instead of bending the vertices again in each map, and a character that seven maps see bends once. The views, whose surfaces also need the normals, the tangents and the last pose, bend their vertices themselves, and so do the casters of the [transmittance map](lighting.md#shadows-of-transparent-surfaces) and the casters of a [surface shader](surfaces.md) whose variants leave out `preskinned`. A device without compute or without storage buffers in its vertex stages, such as WebGL2 and OpenGL ES 3.0, bends the vertices in every shadow map. A world keeps bent positions for up to 16777216 vertices of its skinned and morphed instances, or fewer where the storage buffers of the device hold less, and a mesh bends in one dispatch of 64 vertices to a workgroup, so a world or a mesh past what the device bends raises an error that says what to do.

## From C++

`graphics3d::RenderWorld3D` holds the same instances with `graphics3d::MeshInstance3D` handles, the same lights with `graphics3d::LightInstance3D` handles, the same decals with `graphics3d::DecalInstance3D` handles, the same reflection probes with `graphics3d::ReflectionProbeInstance3D` handles, the same grids of light probes with `graphics3d::LightProbeGridInstance3D` handles, the same volumes of fog with `graphics3d::FogVolumeInstance3D` handles, and `graphics3d::Material3D` the same materials. The function `RenderWorld3D::setTransforms` takes a span of `math::Mat4` or a span of floats, `RenderWorld3D::writeTransforms` takes a span of 7 floats for each instance in the layout of `RenderWorld3D::kTransformFloats` and a `RenderWorld3D::TransformOptions` with its `scale`, `RenderWorld3D::setLight` replaces the `lighting3d::Light3D` of a light, `RenderWorld3D::setDecal` replaces the `RenderWorld3D::DecalOptions` of a decal, `RenderWorld3D::setReflectionProbe` replaces the `lighting3d::ReflectionProbe3D` of a probe, `RenderWorld3D::setLightProbeGrid` replaces the `lighting3d::LightProbeGrid3D` of a grid, `RenderWorld3D::setFogVolume` replaces the `lighting3d::FogVolume3D` of a volume, and `RenderWorld3D::getInstances`, `RenderWorld3D::getLights`, `RenderWorld3D::getDecals` and `RenderWorld3D::getReflectionProbes` give the arrays that a renderer of a plugin reads. The function `RenderWorld3D::raycast` takes a `math::Ray3D` and a `RenderWorld3D::RaycastOptions` and returns an optional `RenderWorld3D::Hit`, `Renderer3D::pick` finds the surface at a point through the GPU and `Ui::isCovering` tells whether the interface covers the point, `RenderWorld3D::queryFrustum` fills a list of `RenderWorld3D::Reached` with what a `math::Frustum3D` of `Camera3D::getFrustum` reaches, `Graphics3DPlugin::raycast`, `Graphics3DPlugin::pick` and `Graphics3DPlugin::pickRect` find the nodes of a tree, `RenderWorld3D::findPart` returns the sprite, the text or the part of a plugin that holds the instance of a hit, `RenderWorld3D::setDrawDistance` and `RenderWorld3D::setLodBias` set what the options of `add` set, and `RenderWorld3D::getLodLevel` reads the level that an instance drew with last. The functions `RenderWorld3D::setPalette`, which takes a span of `math::Mat4` or of rows of floats, `RenderWorld3D::setPose` and `RenderWorld3D::setMorphWeights` pose an instance, `RenderWorld3D::setDualQuaternions` and `RenderWorld3D::hasDualQuaternions` set and read how its skin bends, and `RenderWorld3D::getPalette` and `RenderWorld3D::getMorphWeights` read its pose.

<!-- example
void example(const haylen::graphics3d::Mesh3D& mesh)
-->
```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"

haylen::graphics3d::RenderWorld3D world;
const haylen::graphics3d::MeshInstance3D crate = world.add({.mesh = mesh, .materials = {haylen::graphics3d::Material3D::create()}});
world.setTint(crate, haylen::math::Color{.r = 0.8F, .g = 0.6F, .b = 0.4F, .a = 1.0F});
const haylen::graphics3d::LightInstance3D lamp = world.addLight({.type = haylen::lighting3d::Light3D::Type::Point, .intensity = 20.0F, .position = {0.0F, 2.0F, 0.0F}, .range = 6.0F});
const haylen::graphics3d::DecalInstance3D stain = world.addDecal({.position = {0.0F, 0.0F, 1.0F}, .rotation = haylen::math::Quat::fromAxisAngle(haylen::math::Vec3::right(), -haylen::math::Math::kHalfPi), .color = {.r = 0.3F, .g = 0.1F, .b = 0.1F, .a = 0.8F}});
```
