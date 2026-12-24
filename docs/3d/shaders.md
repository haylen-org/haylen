# 🧩 3D shaders

This guide helps to pick the kind of shader for a look of 3D that the options of a material do not give, and shows the smallest one of each kind. Every shader of an app is a file of the Haylen shader language that the build compiles for every graphics API, as the [shaders guide](../graphics/shaders.md) of the engine explains, and a material, a camera or a node takes it. A shader is text, and a [material graph](material-graphs.md) builds the same looks out of nodes, without code.

## Which shader fits

| Look | Kind | What the engine keeps doing |
| --- | --- | --- |
| Options of a material are enough: textures, layers, relief, glass or toon shading. | None. The [materials guide](materials.md) lists them. | Everything. |
| A surface with a color, a relief or a movement of its own, such as lava, a dissolve, a flag or a hologram. | A [surface shader](surfaces.md) | Lights, shadows, reflections, fades, the G-buffer and every pass of the view. |
| A surface, a particle, a sky, a fog or an image that a person builds in an editor, out of nodes and links. | A [material graph](material-graphs.md) | The same as for the shader of its output. |
| A surface that shades in its own way, such as cells of ink or velvet. | A surface shader with a [light hook](surfaces.md#coverage-and-light-hooks). | The choice of lights with their shadows, and every pass. |
| A vertex and a fragment stage written whole, such as a port of a shader that exists. | A [raw shader](raw-shaders.md) | The place of the draw in the passes, with the depth and the shadow of the mesh. |
| The image of a view, such as scanlines, a vignette or an outline over everything. | A [post material](post-processing.md#post-materials) | The passes before and after it, with the depth and the normals of the surfaces. |
| The edges of a view, smoothed in a way of its own. | An [antialiasing material](rendering.md#an-antialiasing-of-an-app) | The jitter, the motion and the history of the view. |
| The light of the screen on the surfaces, such as an occlusion, reflections or indirect light. | An [effect material](post-processing.md#effects-of-an-app) | The depth, the normals and the motion of the view, and the light of the frame before. |
| Numbers that no surface shows, such as the positions of a hundred thousand sparks. | A [compute program](../graphics/shaders.md) | The order of the work of the GPU. |

Start with the first row that gives the look. A surface shader costs little code and takes every light, shadow and effect that the engine gains, while a raw shader takes only what it writes by itself.

## A surface shader

A surface shader changes what a surface is and leaves the light to the engine. This one lets a surface glow in stripes that climb through it. The [first page of its guide](surfaces.md#writing-a-surface-shader) goes through each line.

```glsl
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform stripes_material {
    vec4 stripes_color;
    vec4 stripes_motion;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float stripe = fract(f.world_position.y * stripes_motion.x - f.time * stripes_motion.y);
    s.base_color = vec3(0.04);
    s.roughness = 0.4;
    s.emission = stripes_color.rgb * stripes_color.a * step(0.7, stripe);
}
@end
```

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local stripes = graphics3d.newMaterial({shader = assets.shader('shaders/stripes.shader')})
stripes:set('stripes_color', {r = 0.2, g = 0.8, b = 1, a = 6})
stripes:set('stripes_motion', {8, 0.4, 0, 0})
```

## A post material

A post material works on the whole image of a view, one pixel at a time. This one darkens the corners of the picture. It knows nothing of the scene, so its cost depends on the pixels of the view alone.

```glsl
@include haylen/3d/post3d.glsl

@fs corners_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform corners_params {
    vec4 corners_strength;
};

vec4 haylen_post(HaylenPost p) {
    vec2 out_of_middle = p.uv * 2.0 - 1.0;
    float shade = 1.0 - corners_strength.x * dot(out_of_middle, out_of_middle) * 0.5;
    return vec4(p.color.rgb * shade, p.color.a);
}
@include_block haylen_post3d_main
@end

@program corners haylen_post3d_vs corners_fs
```

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local corners = graphics3d.newPostMaterial(assets.shader('shaders/corners.shader'))
corners:set('corners_strength', {0.5, 0, 0, 0})
graphics3d.addPostEffect('corners', corners, {owner = self})
self.camera.post = {effects = {'corners'}}
```

A material that several kinds could draw belongs in the cheapest one. A tint of the whole screen is a post material and not a change of every surface, while a glow that only one object wears is a surface shader and not a pass over every pixel.

## What every kind shares

- Uniforms and textures take their values by their names through `set` of the material, and the values that many materials share, such as the wind of a world, live in [parameters that materials share](surfaces.md#parameters-that-materials-share).
- A source declares its [variants](surfaces.md#variants) with `@feature`, and the app carries only those that its [features of 3D](rendering.md#features-of-3d) keep.
- The development server compiles a source again as soon as it is saved, so a running app shows the change without a restart.
- A shader whose code does not compile stops the build with the file, the line and what is wrong there.
