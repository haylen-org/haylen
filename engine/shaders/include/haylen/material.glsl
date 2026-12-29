// The Haylen shader library for 2D draws. A material is a fragment shader that includes this file, declares its program with the `haylen_vs` vertex stage and writes its color with `haylen_output`. Every program of a material compiles for sprites, sprite batches with several textures or sprite data, text, meshes and shapes, and for lit canvases, through the features `batch`, `text`, `mesh`, `shape` and `lit`, so a material `ripple` holds `ripple`, `ripple_batch`, `ripple_text`, `ripple_mesh`, `ripple_shape` and each of them with `_lit`. Glass draws use the shape program of their material.
@include haylen/output.glsl

@feature batch HAYLEN_BATCH
@feature text HAYLEN_TEXT
@feature mesh HAYLEN_MESH
@feature shape HAYLEN_SHAPE
@feature lit HAYLEN_LIT

// The programs of the engine add two features for the draws that most apps fill the screen with, both outside every fade: `direct` for a texture whose filter is not `pixelArt` and `solid` for the white texture, whose shapes are rectangles and circles. Both leave the other steps out, since a modest GPU pays for the branches that no draw takes.
@feature direct HAYLEN_DIRECT HAYLEN_SMALL
@feature solid HAYLEN_SOLID HAYLEN_SMALL
@variants * [batch|text|mesh|shape] [lit]

// How much longer than half a pixel the steps to the right, in `xy`, and down, in `zw`, reach from a point of a glyph to read how its field changes, in texels. The filter of a GPU tells 256 places inside a texel apart, so a glyph drawn so large that half a pixel crosses only a few of them reads the field a quarter of a texel away.
@block haylen_glyph
vec2 haylen_glyph_stretch(vec4 steps) {
    return max(0.25 / max(vec2(length(steps.xy), length(steps.zw)), 0.000001), 1.0);
}
@end

// The vertex stage of every 2D program, which programs with attributes of their own include and call from their `main`.
@block haylen_vertex
layout(binding=0) uniform haylen_vs_params {
    mat4 view_projection;
    // 1 when the blend mode of the draw expects colors premultiplied by their alpha, as `multiply` and `screen` do.
    float haylen_premultiply;
    // The size of the viewport of the pass in pixels, which turns lengths of the canvas into pixels.
    vec2 haylen_viewport;
#ifdef HAYLEN_SHAPE
    // Where the part of the texture that the shapes of the draw show starts, in `xy`, and how large it is, in `zw`, in texture coordinates.
    vec4 haylen_texture_part;
#else
    // Half a texel of the texture of the draw in texture coordinates, or 0 for a program that reads the size of its texture itself.
    vec2 haylen_half_texel;
#endif
    // The tint of the draw, which the small programs of the engine multiply into its colors here.
    vec4 haylen_vertex_tint;
};

#ifdef HAYLEN_MESH
in vec2 position;
in vec2 texcoord;
in vec4 color0;
#elif defined(HAYLEN_SHAPE)
in vec2 corner;
in vec2 shape_center;
in vec2 shape_half_size;
in float shape_rotation;
in vec2 shape_reach;
in vec4 shape_color;
in vec4 shape_border_color;
in vec4 shape_form;
in vec4 shape_radii;
#else
in vec2 corner;
in vec2 instance_position;
in vec2 instance_size;
in vec4 instance_uv;
in vec4 instance_color;
in vec4 instance_flash;
in float instance_rotation;
in vec4 instance_parameters;
in vec2 instance_pivot;
#ifdef HAYLEN_BATCH
// A sprite of a batch with several textures or sprite data reads a second record with its four numbers and the texture it draws from.
in vec4 instance_data;
in float instance_texture;
#endif
#endif

// The values of an instance hold across its quad, so they reach the fragment stage flat, without the work of interpolating them, while the vertices of a mesh each have their own color.
#ifdef HAYLEN_MESH
out vec4 color;
#else
flat out vec4 color;
#endif
// Every GPU links at most 15 locations between the stages, so each kind of draw hands over only the values that differ between its instances, and the fragment stage knows the others. A small program keeps what its fragment stage never reads in the vertex stage.
#if defined(HAYLEN_SOLID) || (defined(HAYLEN_SMALL) && defined(HAYLEN_TEXT))
vec2 uv;
vec4 haylen_flash;
#else
out vec2 uv;
#if !defined(HAYLEN_MESH) && !defined(HAYLEN_SHAPE)
flat out vec4 haylen_flash;
#endif
#endif
#ifdef HAYLEN_SMALL
vec4 haylen_source;
vec2 haylen_transform;
vec3 haylen_text_style;
#else
#if !defined(HAYLEN_MESH) && !defined(HAYLEN_SHAPE)
flat out vec4 haylen_source;
#endif
#ifndef HAYLEN_MESH
flat out vec2 haylen_transform;
#endif
#ifdef HAYLEN_TEXT
flat out vec3 haylen_text_style;
#endif
#endif
#if defined(HAYLEN_DIRECT) && !defined(HAYLEN_MESH) && !defined(HAYLEN_SHAPE) && !defined(HAYLEN_TEXT)
// The texels of the source, half a texel in from its sides, which hold across the quad.
flat out vec4 haylen_inset;
#endif
#ifdef HAYLEN_BATCH
flat out vec4 haylen_data;
flat out float haylen_texture_index;
#endif
#ifdef HAYLEN_SHAPE
out vec4 haylen_shape_frame;
out vec4 haylen_shape_sweep;
flat out vec2 haylen_shape_core;
flat out vec4 haylen_shape_form;
flat out vec4 haylen_shape_radii;
flat out vec4 haylen_shape_border;
#endif
#ifdef HAYLEN_SMALL
float haylen_output_premultiply;
vec2 haylen_output_point;
#else
flat out float haylen_output_premultiply;
out vec2 haylen_output_point;
#endif
#ifdef HAYLEN_TEXT
// The point of the quad of a glyph from 0 to 1 across its whole field, which depends only on where the quad lies, so the fragment stage finds the same spot of the glyph wherever its atlas holds it.
out vec2 haylen_glyph_corner;
// The texels of the glyph in its atlas, which hold across the quad.
flat out vec4 haylen_glyph_rect;
// The size of a texel of the atlas in texture coordinates, in `xy`, and how much longer than half a pixel the steps are, in `zw`.
flat out vec4 haylen_glyph_scale;
// How far the point of the glyph moves over a step to the right, in `xy`, and a step down, in `zw`.
flat out vec4 haylen_glyph_steps;

@include_block haylen_glyph
#endif

// Decodes a two's complement byte of the instance parameters.
float haylen_signed_byte(float value) {
    float step = floor(value * 255.0 + 0.5);
    return step < 128.0 ? step : step - 256.0;
}

#if !defined(HAYLEN_MESH) && !defined(HAYLEN_SHAPE)
// The source rectangle of a sprite in texture coordinates. A source that reaches past its texture spreads them over `2^range` textures, from 0 or centered on 0, with the range in bits 3 to 6 of the flags of the sprite and the centering in bit 7, so the texture repeats or mirrors by its wrap across the quad.
vec4 haylen_instance_source(float flags) {
    float span = exp2(mod(floor(flags / 8.0), 16.0));
    float shift = floor(flags / 128.0) * span * 0.5;
    return instance_uv * span - shift;
}
#endif

#ifdef HAYLEN_SMALL
// A color of a small program with the tint of the draw, whose alpha scales every channel of a color that holds its alpha already.
vec4 haylen_tinted(vec4 value) {
    vec4 tint = haylen_vertex_tint;
    return value * (haylen_premultiply > 1.5 ? vec4(tint.rgb * tint.a, tint.a) : tint);
}

// The same color multiplied by its alpha, so the fragment stage scales it by a coverage as a whole.
vec4 haylen_premultiplied(vec4 value) {
    vec4 tinted = haylen_tinted(value);
    return haylen_premultiply > 1.5 ? tinted : vec4(tinted.rgb * tinted.a, tinted.a);
}

// The vertex stage of a small program finds the whole color of the draw, so the fragment stage asks nothing about it. A picture multiplies its texels with one color and adds the other, the flash, a color alone takes the flash here, and shapes and text take their colors multiplied by their alpha.
void haylen_small_colors() {
#if defined(HAYLEN_SHAPE)
    color = haylen_premultiplied(color);
    haylen_shape_border = haylen_premultiplied(haylen_shape_border);
#elif defined(HAYLEN_TEXT)
    color = haylen_premultiplied(color);
#elif defined(HAYLEN_MESH)
    color = haylen_tinted(color);
#elif defined(HAYLEN_SOLID)
    vec4 flashed = vec4(mix(color.rgb, haylen_flash.rgb, haylen_flash.a), color.a);
    color = haylen_premultiply > 0.5 ? haylen_premultiplied(flashed) : haylen_tinted(flashed);
#else
    color = haylen_tinted(vec4(color.rgb * (1.0 - haylen_flash.a), color.a));
    haylen_flash = haylen_tinted(vec4(haylen_flash.rgb * haylen_flash.a, 0.0));
#endif
}
#endif

// Places the corner of the quad of an instance, or the vertex of a mesh, and hands the fragment stage what it reads.
void haylen_vertex_main() {
    haylen_output_premultiply = haylen_premultiply;
#ifdef HAYLEN_MESH
    gl_Position = view_projection * vec4(position, 0.0, 1.0);
    haylen_output_point = position;
    uv = texcoord;
    color = color0;
#elif defined(HAYLEN_SHAPE)
    // The quad reaches past the edge by the margin, where the edge fades out, and turns with the shape around its center, while the texture coordinates go across the part of the texture that the shape shows, from 0 to 1 for a whole texture, over the rectangle of the shape. The flags of the form say whether the shape is an ellipse. The fragment stage measures from the center in the frame of the shape, where the border and the radii of the corners take their shares of the shorter half side, and from the same point turned so the sector lies around the x axis. The edge fades over the softness, or over one pixel, the mean of how far the point of the shape moves from one pixel to the next across and down, which the canvas fixes for the whole shape since it maps the canvas to the pixels without bending it.
    vec2 local = (corner * 2.0 - 1.0) * (shape_half_size + shape_reach.y);
    float sine = sin(shape_rotation);
    float cosine = cos(shape_rotation);
    vec2 world = shape_center + vec2(local.x * cosine - local.y * sine, local.x * sine + local.y * cosine);
    gl_Position = view_projection * vec4(world, 0.0, 1.0);
    haylen_output_point = world;
    float flags = floor(shape_form.w * 65535.0 + 0.5);
    uv = haylen_texture_part.xy + (local / shape_half_size * 0.5 + 0.5) * haylen_texture_part.zw;
    color = shape_color;
    haylen_transform = vec2(shape_rotation, 0.0);
    float shorter = min(shape_half_size.x, shape_half_size.y);
    float middle = (shape_form.z + shape_form.y * 0.5) * 6.28318531;
    haylen_shape_frame = vec4(local, shape_half_size);
    vec2 side = shape_form.y >= 1.0 ? vec2(2.0) : vec2(cos(shape_form.y * 3.14159265), sin(shape_form.y * 3.14159265));
    haylen_shape_sweep = vec4(local.x * cos(middle) + local.y * sin(middle), local.y * cos(middle) - local.x * sin(middle), side);
    vec2 across = 0.5 * haylen_viewport.x * vec2(view_projection[0].x, view_projection[1].x);
    vec2 down = 0.5 * haylen_viewport.y * vec2(view_projection[0].y, view_projection[1].y);
    float pixel = 0.5 * (length(across) + length(down)) / max(abs(across.x * down.y - across.y * down.x), 0.000001);
    haylen_shape_form = vec4(shape_form.x * shorter, max(max(pixel, shape_reach.x), 0.000001), shorter, flags);
    haylen_shape_radii = shape_radii * shorter;
    haylen_shape_border = shape_border_color;

    // The box around the center where the fill covers every pixel whole, past the border, the fade of the edge and the corners, or around the center of a circle the square that fits in it, and nothing for a sector or an uneven ellipse.
    float covered = haylen_shape_form.x + 0.5 * haylen_shape_form.y;
    float corners = max(max(haylen_shape_radii.x, haylen_shape_radii.y), max(haylen_shape_radii.z, haylen_shape_radii.w));
    vec2 core = flags > 0.5 ? vec2((shorter - covered) * 0.70710678) : shape_half_size - max(corners, covered);
    bool uneven = flags > 0.5 && shape_half_size.x != shape_half_size.y;
    haylen_shape_core = shape_form.y < 1.0 || uneven ? vec2(-1.0) : core;
#else
    float angle = instance_rotation;
    float sine = sin(angle);
    float cosine = cos(angle);
    vec2 placed = corner;
#ifdef HAYLEN_TEXT
    // The instance carries the source in 16 bits for each side of the atlas, which lands within a small part of a texel of the glyph, so rounding gives back its whole texels.
    vec2 atlas_texel = haylen_half_texel * 2.0;
    haylen_glyph_rect = floor(vec4(min(instance_uv.xy, instance_uv.zw), max(instance_uv.xy, instance_uv.zw)) / atlas_texel.xyxy + 0.5);

    // The canvas places the quad without bending it, so the pixels that its sides cross give the step of every pixel.
    vec2 side = vec2(cosine, sine) * instance_size.x;
    vec2 rise = (vec2(-sine, cosine) - vec2(cosine, sine) * (haylen_signed_byte(instance_parameters.z) / 127.0)) * instance_size.y;
    vec2 side_pixels = 0.5 * haylen_viewport * (view_projection[0].xy * side.x + view_projection[1].xy * side.y);
    vec2 rise_pixels = 0.5 * haylen_viewport * (view_projection[0].xy * rise.x + view_projection[1].xy * rise.y);
    float area = side_pixels.x * rise_pixels.y - side_pixels.y * rise_pixels.x;
    vec2 half_texels = (haylen_glyph_rect.zw - haylen_glyph_rect.xy) * 0.5 / (abs(area) > 0.0000001 ? area : 0.0000001);
    vec4 steps = vec4(rise_pixels.y, -side_pixels.y, -rise_pixels.x, side_pixels.x) * half_texels.xyxy;
    vec2 stretch = haylen_glyph_stretch(steps);
    haylen_glyph_steps = steps * stretch.xxyy;
    haylen_glyph_scale = vec4(atlas_texel, stretch);

#ifdef HAYLEN_TEXT_PLAIN
    // The field reaches past the box of the glyph by its spread, which the first byte of the flash carries, for outlines, glows and shadows. A plain glyph needs only the pixel that its edge fades over, so its quad ends there.
    float spread = instance_flash.x * 255.0;
    vec2 reach = 2.0 * vec2(length(steps.xz), length(steps.yw));
    vec2 inset = min(max(spread - reach, 0.0) / max(haylen_glyph_rect.zw - haylen_glyph_rect.xy, 1.0), 0.5);
    placed = mix(inset, 1.0 - inset, corner);
#endif
#endif

    // The skew leans the quad around its pivot, which glyphs place on their baseline, before the rotation turns it.
    vec2 local = (placed - instance_pivot) * instance_size;
    local.x -= haylen_signed_byte(instance_parameters.z) / 127.0 * local.y;
    vec2 turned = vec2(local.x * cosine - local.y * sine, local.x * sine + local.y * cosine);
#ifndef HAYLEN_TEXT
    // The tilt lays the turned quad on a plane that leans away from the viewer, which shortens its height on the screen.
    turned.y *= 1.0 - instance_parameters.w;
#endif
    vec2 world = instance_position + turned;
    gl_Position = view_projection * vec4(world, 0.0, 1.0);
    haylen_output_point = world;

    // Text reads the outline, the spread of a synthetic bold and the softness from its parameters and takes the rectangle of its glyph as it is, since glyphs never flip or repeat. Sprites read flip flags that follow Tiled: bit 0 flips horizontally, bit 1 vertically and bit 2 swaps the axes. Tiled swaps the image first and flips the result, so the lookup flips first and swaps last.
#ifdef HAYLEN_TEXT
    float flags = 0.0;
    haylen_text_style = vec3(instance_parameters.x * 0.5, instance_parameters.y * 0.25, instance_parameters.w * 0.5);
    vec2 texel = placed;
    vec4 source = instance_uv;
    haylen_glyph_corner = placed;
#else
    float flags = floor(instance_parameters.x * 255.0 + 0.5);
    vec2 texel = placed;
    if (mod(flags, 2.0) >= 1.0) {
        texel.x = 1.0 - texel.x;
    }
    if (mod(floor(flags / 2.0), 2.0) >= 1.0) {
        texel.y = 1.0 - texel.y;
    }
    if (mod(floor(flags / 4.0), 2.0) >= 1.0) {
        texel = texel.yx;
    }
    vec4 source = haylen_instance_source(flags);
#endif
    uv = mix(source.xy, source.zw, texel);
    haylen_source = vec4(min(source.xy, source.zw), max(source.xy, source.zw));
#if defined(HAYLEN_DIRECT) && !defined(HAYLEN_TEXT)
    vec2 margin = haylen_half_texel;
    vec2 center = (haylen_source.xy + haylen_source.zw) * 0.5;
    haylen_inset = vec4(min(haylen_source.xy + margin, center), max(haylen_source.zw - margin, center));
#endif
    color = instance_color;
    haylen_flash = instance_flash;
    haylen_transform = vec2(angle, flags);
#ifdef HAYLEN_BATCH
    haylen_data = instance_data;
    haylen_texture_index = instance_texture;
#endif
#endif
#ifdef HAYLEN_SMALL
    haylen_small_colors();
#endif
}
@end

@vs haylen_vs
@include_block haylen_vertex

void main() {
    haylen_vertex_main();
}
@end

@block haylen_fragment
layout(binding=0) uniform texture2D sprite_texture;
layout(binding=0) uniform sampler sprite_sampler;
#ifdef HAYLEN_BATCH
// The textures of a batch after its first, which share the sampler of the first one. The sprite program of the engine declares no more than its batch draws, two with `HAYLEN_BATCH_2` and four with `HAYLEN_BATCH_4`, because a modest GPU runs every branch that reads one of them.
layout(binding=25) uniform texture2D sprite_texture_1;
#ifndef HAYLEN_BATCH_2
layout(binding=26) uniform texture2D sprite_texture_2;
layout(binding=27) uniform texture2D sprite_texture_3;
#ifndef HAYLEN_BATCH_4
layout(binding=28) uniform texture2D sprite_texture_4;
layout(binding=29) uniform texture2D sprite_texture_5;
layout(binding=30) uniform texture2D sprite_texture_6;
layout(binding=31) uniform texture2D sprite_texture_7;
#endif
#endif
#endif

#ifdef HAYLEN_MESH
in vec4 color;
#else
flat in vec4 color;
#endif
#if defined(HAYLEN_SOLID) || (defined(HAYLEN_SMALL) && defined(HAYLEN_TEXT))
const vec2 uv = vec2(0.0);
#else
in vec2 uv;
#endif
#if defined(HAYLEN_MESH) || defined(HAYLEN_SHAPE) || defined(HAYLEN_SOLID) || (defined(HAYLEN_SMALL) && defined(HAYLEN_TEXT))
const vec4 haylen_flash = vec4(0.0);
#else
flat in vec4 haylen_flash;
#endif
#if defined(HAYLEN_MESH) || defined(HAYLEN_SHAPE) || defined(HAYLEN_SMALL)
const vec4 haylen_source = vec4(0.0, 0.0, 1.0, 1.0);
#else
flat in vec4 haylen_source;
#endif
#if defined(HAYLEN_MESH) || defined(HAYLEN_SMALL)
const vec2 haylen_transform = vec2(0.0);
#else
flat in vec2 haylen_transform;
#endif
#if defined(HAYLEN_TEXT) && !defined(HAYLEN_SMALL)
flat in vec3 haylen_text_style;
#else
const vec3 haylen_text_style = vec3(0.0);
#endif
#if defined(HAYLEN_DIRECT) && !defined(HAYLEN_MESH) && !defined(HAYLEN_SHAPE) && !defined(HAYLEN_TEXT)
flat in vec4 haylen_inset;
#endif
#ifdef HAYLEN_BATCH
flat in vec4 haylen_data;
flat in float haylen_texture_index;
#else
const vec4 haylen_data = vec4(0.0);
#endif
#ifdef HAYLEN_TEXT
in vec2 haylen_glyph_corner;
flat in vec4 haylen_glyph_rect;
flat in vec4 haylen_glyph_scale;
flat in vec4 haylen_glyph_steps;

@include_block haylen_glyph
#endif

#ifdef HAYLEN_SHAPE
in vec4 haylen_shape_frame;
// The point turned so the sector lies around the x axis, and the cosine and the sine of half the sweep, or 2 for a full turn, which hold across the quad.
in vec4 haylen_shape_sweep;
flat in vec2 haylen_shape_core;
flat in vec4 haylen_shape_form;
flat in vec4 haylen_shape_radii;
flat in vec4 haylen_shape_border;

// The signed distance from a point in the frame of the shape to the edge of its ellipse, negative inside, exact at any ratio of its radii. A circle measures from its center. With the longer radius along x and the point in the first quarter, the nearest point of the edge is `(r x / (t + r - 1), y / t)` for the ratio `r` of the squared radii and the root `t` of the equation of the edge, between bounds that always hold it, while a point on the long axis has the nearest point in closed form. Four steps toward the nearest point along the circles of curvature of the edge, whose centers lie on the evolute of the ellipse, find the root closely at any ratio, and one Newton step on `1 / |q| - 1`, which is linear in the root for a circle, takes it to the precision of a float, so the distance holds within a fiftieth of a pixel for ellipses thousands of pixels long at any ratio.
float haylen_shape_ellipse(vec2 point) {
    if (haylen_shape_frame.z == haylen_shape_frame.w) {
        return length(point) - haylen_shape_frame.z;
    }

    bool tall = haylen_shape_frame.w > haylen_shape_frame.z;
    vec2 radii = tall ? haylen_shape_frame.wz : haylen_shape_frame.zw;
    vec2 at = abs(tall ? point.yx : point);
    vec2 scaled = at / radii;
    float level = dot(scaled, scaled) - 1.0;
    if (scaled.y <= 0.0) {
        float spread = radii.x * radii.x - radii.y * radii.y;
        if (radii.x * at.x >= spread) {
            return at.x - radii.x;
        }
        float share = radii.x * at.x / spread;
        return -length(vec2(radii.x * share - at.x, radii.y * sqrt(1.0 - share * share)));
    }

    float ratio = radii.x * radii.x / (radii.y * radii.y);
    float pull = ratio * scaled.x;
    float low = scaled.y;
    float high = level < 0.0 ? 1.0 : length(vec2(pull, scaled.y));
    float spread = radii.x * radii.x - radii.y * radii.y;
    vec2 reach = vec2(spread, -spread) / radii;
    vec2 turn = vec2(0.70710678);
    for (int iteration = 0; iteration < 4; iteration++) {
        vec2 center = reach * turn * turn * turn;
        vec2 toward = at - center;
        float curvature = length(radii * turn - center);
        turn = clamp((toward * (curvature / max(length(toward), 0.000001)) + center) / radii, 0.0, 1.0);
        turn /= max(length(turn), 0.000001);
    }
    float root = clamp(scaled.y / max(turn.y, 0.000001), low, high);
    float shifted = root + ratio - 1.0;
    vec2 part = vec2(pull / shifted, scaled.y / root);
    float size = length(part);
    root = clamp(root - size * size * (1.0 - size) / (part.x * part.x / shifted + part.y * part.y / root), low, high);
    float gap = length(vec2(ratio * at.x / (root + ratio - 1.0), at.y / root) - at);
    return level < 0.0 ? -gap : gap;
}

// The signed distance from a point in the frame of the shape to the edge of its rounded rectangle, negative inside, with the radius of the corner of the quarter the point lies in, or to the edge of its ellipse.
float haylen_shape_box(vec2 point) {
    if (haylen_shape_form.w > 0.5) {
#ifdef HAYLEN_SOLID
        return length(point) - haylen_shape_frame.z;
#else
        return haylen_shape_ellipse(point);
#endif
    }
    vec4 radii = haylen_shape_radii;
    float radius = point.x < 0.0 ? (point.y < 0.0 ? radii.x : radii.w) : (point.y < 0.0 ? radii.y : radii.z);
    vec2 corner = abs(point) - haylen_shape_frame.zw + radius;
    return min(max(corner.x, corner.y), 0.0) + length(max(corner, 0.0)) - radius;
}

// The signed distance to the sides of the sector the sweep keeps, from the point turned so the sector lies around the x axis, where the distance to the nearer side follows from its angle, while a full turn keeps every point.
float haylen_shape_sector() {
    if (haylen_shape_sweep.z > 1.5) {
        return -haylen_shape_form.z;
    }
    return abs(haylen_shape_sweep.y) * haylen_shape_sweep.z - haylen_shape_sweep.x * haylen_shape_sweep.w;
}

// The signed distance from the center of the pixel to the edge of the shape, which its coverage and a material such as glass both read, so each pixel measures it once.
float haylen_shape_edge = 0.0;
bool haylen_shape_measured = false;

float haylen_shape_distance() {
    if (!haylen_shape_measured) {
        haylen_shape_edge = haylen_shape_box(haylen_shape_frame.xy);
        haylen_shape_measured = true;
    }
    return haylen_shape_edge;
}

// The coverage of the pixel, which the paint of a shape and its output both read, so each pixel measures it once.
mediump vec2 haylen_shape_coverage = vec2(0.0);
bool haylen_shape_covered = false;

// How much of the pixel the shape covers, and how much of it its fill covers inside the border. Each edge fades over the ramp of the form, one pixel of the screen or the softness, so the coverage of a pixel follows how far its center lies inside the edge. The coverage past the far side of a thin shape is taken away again, so shapes thinner than a pixel cover only what they cross.
mediump vec2 haylen_shape_cover() {
    if (haylen_shape_covered) {
        return haylen_shape_coverage;
    }

    // Most pixels of a large panel lie in its core, where the fill covers them whole, so they skip the distance.
    if (abs(haylen_shape_frame.x) < haylen_shape_core.x && abs(haylen_shape_frame.y) < haylen_shape_core.y) {
        haylen_shape_coverage = vec2(1.0);
        haylen_shape_covered = true;
        return haylen_shape_coverage;
    }

    float ramp = haylen_shape_form.y;
    float box = haylen_shape_distance();
    float sector = haylen_shape_sector();
    float beyond = clamp(0.5 - (box + 2.0 * haylen_shape_form.z) / ramp, 0.0, 1.0);
    float outer = clamp(0.5 - max(box, sector) / ramp, 0.0, 1.0) - beyond;
    float inner = clamp(0.5 - max(box + haylen_shape_form.x, sector) / ramp, 0.0, 1.0) - beyond;
    haylen_shape_coverage = vec2(max(outer, 0.0), max(inner, 0.0));
    haylen_shape_covered = true;
    return haylen_shape_coverage;
}
#endif

@include_block haylen_output

#ifdef HAYLEN_SHAPE
// Paints the fill inside the border and the border color in the band along the edge, as one color for the whole shape in the form that the blend of the draw takes, which `haylen_output` fades by the coverage of the shape. Premultiplied colors keep the light of a texel without alpha, such as a glow that a render target holds.
mediump vec4 haylen_shape_paint(vec4 fill) {
    mediump vec2 cover = haylen_shape_cover();
    mediump vec4 border = haylen_shape_border;
    if (haylen_output_premultiply > 1.5) {
        return (fill * cover.y + border * (cover.x - cover.y)) / max(cover.x, 0.0001);
    }

    mediump vec4 painted = vec4(fill.rgb * fill.a, fill.a) * cover.y + vec4(border.rgb * border.a, border.a) * (cover.x - cover.y);
    return vec4(painted.rgb / max(painted.a, 0.0001), painted.a / max(cover.x, 0.0001));
}
#endif

#if defined(HAYLEN_SHAPE) || defined(HAYLEN_MESH)
// What lies behind a glass draw at the pixel of the fragment moved by a shift in units of the canvas, which turns into pixels through how the point of the canvas changes from one pixel to the next. The texture of a glass draw is the image behind it with the size of its destination, so the pixel of the fragment reads it on every graphics API whichever way its rows run.
vec4 haylen_backdrop(vec2 shift) {
    vec2 across = dFdx(haylen_output_point);
    vec2 down = dFdy(haylen_output_point);
    float determinant = across.x * down.y - down.x * across.y;
    vec2 pixels = vec2(shift.x * down.y - down.x * shift.y, across.x * shift.y - shift.x * across.y) / (abs(determinant) > 0.0000001 ? determinant : 0.0000001);
    vec2 size = vec2(textureSize(sampler2D(sprite_texture, sprite_sampler), 0));
    return textureLod(sampler2D(sprite_texture, sprite_sampler), (gl_FragCoord.xy + pixels) / size, 0.0);
}
#endif

// The size in texels of the texture of the draw.
vec2 haylen_texture_size() {
#ifdef HAYLEN_BATCH
    int index = int(haylen_texture_index + 0.5);
    if (index == 1) {
        return vec2(textureSize(sampler2D(sprite_texture_1, sprite_sampler), 0));
    }
#ifndef HAYLEN_BATCH_2
    if (index == 2) {
        return vec2(textureSize(sampler2D(sprite_texture_2, sprite_sampler), 0));
    }
    if (index == 3) {
        return vec2(textureSize(sampler2D(sprite_texture_3, sprite_sampler), 0));
    }
#ifndef HAYLEN_BATCH_4
    if (index == 4) {
        return vec2(textureSize(sampler2D(sprite_texture_4, sprite_sampler), 0));
    }
    if (index == 5) {
        return vec2(textureSize(sampler2D(sprite_texture_5, sprite_sampler), 0));
    }
    if (index == 6) {
        return vec2(textureSize(sampler2D(sprite_texture_6, sprite_sampler), 0));
    }
    if (index == 7) {
        return vec2(textureSize(sampler2D(sprite_texture_7, sprite_sampler), 0));
    }
#endif
#endif
#endif
    return vec2(textureSize(sampler2D(sprite_texture, sprite_sampler), 0));
}

// Moves a point of a texture of a size in texels with the filter `pixelArt` to the middle of its texel, where the linear sampler reads one color, and keeps it between two texels only within half a pixel of the screen from their border, where the colors blend. The slopes of the point tell how many texels a pixel covers along each side of the texture, at any turn and scale of the draw. A pixel that covers a whole texel or more keeps the point, so a texture drawn small reads its mip levels like one with the filter `linear`.
vec2 haylen_texel_point(vec2 point, vec2 slopeX, vec2 slopeY, vec2 size) {
    vec2 texels = point * size;
    vec2 border = floor(texels + 0.5);
    vec2 covered = vec2(length(vec2(slopeX.x, slopeY.x)), length(vec2(slopeX.y, slopeY.y))) * size;
    return (border + clamp((texels - border) / clamp(covered, 0.000001, 1.0), -0.5, 0.5)) / size;
}

// The texture of the draw at a point, with the slopes of the point across one pixel to the right and one pixel down, which pick its mip level. A loop that samples takes the slopes once before it starts and passes them to every step, so compilers keep the loop instead of unrolling it to take the slopes at each step. A sprite of a batch with several textures picks its own texture by its index.
vec4 haylen_texture_grad(vec2 place, vec2 slopeX, vec2 slopeY) {
    vec2 point = haylen_texture_form < 0.5 ? haylen_texel_point(place, slopeX, slopeY, haylen_texture_size()) : place;
#ifdef HAYLEN_BATCH
    int index = int(haylen_texture_index + 0.5);
    if (index == 1) {
        return textureGrad(sampler2D(sprite_texture_1, sprite_sampler), point, slopeX, slopeY);
    }
#ifndef HAYLEN_BATCH_2
    if (index == 2) {
        return textureGrad(sampler2D(sprite_texture_2, sprite_sampler), point, slopeX, slopeY);
    }
    if (index == 3) {
        return textureGrad(sampler2D(sprite_texture_3, sprite_sampler), point, slopeX, slopeY);
    }
#ifndef HAYLEN_BATCH_4
    if (index == 4) {
        return textureGrad(sampler2D(sprite_texture_4, sprite_sampler), point, slopeX, slopeY);
    }
    if (index == 5) {
        return textureGrad(sampler2D(sprite_texture_5, sprite_sampler), point, slopeX, slopeY);
    }
    if (index == 6) {
        return textureGrad(sampler2D(sprite_texture_6, sprite_sampler), point, slopeX, slopeY);
    }
    if (index == 7) {
        return textureGrad(sampler2D(sprite_texture_7, sprite_sampler), point, slopeX, slopeY);
    }
#endif
#endif
    return textureGrad(sampler2D(sprite_texture, sprite_sampler), point, slopeX, slopeY);
#else
    if (haylen_texture_form > 1.5) {
        return textureLod(sampler2D(sprite_texture, sprite_sampler), point, 0.0);
    }
    return textureGrad(sampler2D(sprite_texture, sprite_sampler), point, slopeX, slopeY);
#endif
}

// The texture of the draw at a place that a point moved to, such as one kept inside the source, at the mip level of the point before it moved. A place that stops at a side of the source has no slopes there, or half of them, which would tell the filter `pixelArt` that the pixel covers less of the texture than it does.
vec4 haylen_texture_from(vec2 place, vec2 point) {
#ifndef HAYLEN_BATCH
    if (haylen_texture_form > 1.5) {
        return textureLod(sampler2D(sprite_texture, sprite_sampler), place, 0.0);
    }
#endif
    vec2 pointX = dFdx(point);
    vec2 pointY = dFdy(point);
    vec2 drawX = dFdx(uv);
    vec2 drawY = dFdy(uv);
    bool steady = dot(pointX, pointX) + dot(pointY, pointY) <= dot(drawX, drawX) + dot(drawY, drawY);
    return haylen_texture_grad(place, steady ? pointX : drawX, steady ? pointY : drawY);
}

// The texture of the draw at a point, read at the mip level of the footprint of a pixel. A point that jumps between neighboring pixels, such as one snapped to a cell or turned by a different angle in each pixel, has slopes far larger than the pixel covers, which would pick a tiny mip level and smear the texture. So the lookup takes the smaller of the slopes of the point and those of the texture coordinate of the draw, which hold the footprint of the pixel for a point shifted from it. A texture of a single level, such as the atlas of text, has no level to pick, so its lookups take no slopes. The index of the texture of a sprite of a batch is the same across the quad of the sprite, but compilers cannot tell, so the lookup takes the slopes before it picks the texture.
vec4 haylen_texture(vec2 point) {
    return haylen_texture_from(point, point);
}

// The texels of the source rectangle of the draw in a texture of a size, half a texel in from its sides, as the smallest corner in `xy` and the largest in `zw`.
vec4 haylen_source_texels(vec2 size) {
    vec2 margin = 0.5 / size;
    vec2 middle = (haylen_source.xy + haylen_source.zw) * 0.5;
    return vec4(min(haylen_source.xy + margin, middle), max(haylen_source.zw - margin, middle));
}

// Moves a point inside the texels of the source rectangle of the draw in a texture of a size, so filtering never reads the texels around it, such as the neighbours of a region of an atlas or the borders of a stretched nine-slice center. Meshes keep their texture coordinates, and shapes keep theirs inside the texture, so the fade past their edge never wraps around a repeating texture.
vec2 haylen_inside_of(vec2 point, vec2 size) {
#if defined(HAYLEN_MESH)
    return point;
#elif defined(HAYLEN_SHAPE)
    return clamp(point, 0.0, 1.0);
#else
    vec4 texels = haylen_source_texels(size);
    return clamp(point, texels.xy, texels.zw);
#endif
}

vec2 haylen_inside(vec2 point) {
    return haylen_inside_of(point, haylen_texture_size());
}

// The point that a draw reads a texture of a size at, its own or a map with the layout of its own, such as a normal map with more texels: its texture coordinate inside the source, which the filter `pixelArt` moves within the texel of that texture.
vec2 haylen_draw_point(vec2 size) {
    vec2 point = haylen_inside_of(uv, size);
    if (haylen_texture_form < 0.5) {
        point = haylen_texel_point(point, dFdx(uv), dFdy(uv), size);
    }
    return point;
}

// A texel of the draw multiplied by the draw color and mixed toward the flash color by its alpha, which a shape paints with its border, since shapes never flash.
mediump vec4 haylen_tint(vec4 texel) {
    mediump vec4 tone = color;
#if defined(HAYLEN_SMALL) && defined(HAYLEN_SHAPE)
    mediump vec2 cover = haylen_shape_cover();
    mediump vec4 border = haylen_shape_border;
#ifdef HAYLEN_DIRECT
    tone *= vec4(texel.rgb * texel.a, texel.a);
#endif
    return tone * cover.y + border * (cover.x - cover.y);
#elif defined(HAYLEN_SMALL) && defined(HAYLEN_SOLID)
    return tone;
#elif defined(HAYLEN_SMALL) && defined(HAYLEN_MESH)
    return texel * tone;
#elif defined(HAYLEN_SMALL)
    mediump vec4 flash = haylen_flash;
    return texel * tone + flash;
#elif defined(HAYLEN_SHAPE)
    return haylen_shape_paint(texel * tone);
#else
    mediump vec4 flash = haylen_flash;
    mediump vec4 shaded = texel * tone;
    shaded.rgb = mix(shaded.rgb, flash.rgb, flash.a);
    return shaded;
#endif
}

// The texture color inside the source of the draw at a point, tinted by the draw. A draw of the white texture, whose texels are all 1, skips the lookup.
vec4 haylen_sprite(vec2 point) {
    vec4 texel = vec4(1.0);
    if (haylen_texture_form < 2.5) {
        texel = haylen_texture_from(haylen_inside(point), point);
    }
    return haylen_tint(texel);
}

// The sprite at the texture coordinate of the draw, which is how sprites, meshes and shapes draw. The coordinate moves linearly across the draw and the move inside the source only stops it, so the texture takes the mip level from the coordinate itself, the level that `haylen_texture` picks for it, without the lookup by gradients. A draw of the white texture skips the lookup, and the lookup of a batch, which picks one of its textures, takes the slopes of the coordinate.
mediump vec4 haylen_draw_sprite() {
    mediump vec4 texel = vec4(1.0);
#if defined(HAYLEN_DIRECT) && !defined(HAYLEN_TEXT)
#if defined(HAYLEN_MESH)
    texel = texture(sampler2D(sprite_texture, sprite_sampler), uv);
#elif defined(HAYLEN_SHAPE)
    texel = texture(sampler2D(sprite_texture, sprite_sampler), clamp(uv, 0.0, 1.0));
#else
    texel = texture(sampler2D(sprite_texture, sprite_sampler), clamp(uv, haylen_inset.xy, haylen_inset.zw));
#endif
#elif !defined(HAYLEN_SOLID)
    if (haylen_texture_form < 2.5) {
#ifdef HAYLEN_BATCH
        texel = haylen_texture_grad(haylen_inside(uv), dFdx(uv), dFdy(uv));
#else
        texel = texture(sampler2D(sprite_texture, sprite_sampler), haylen_draw_point(haylen_texture_size()));
#endif
    }
#endif
    return haylen_tint(texel);
}

#ifdef HAYLEN_TEXT
// The texels of the glyph of the draw in its atlas, its smallest corner in `xy` and its largest in `zw`. The vertex stage finds them once for the quad.
vec4 haylen_glyph_texels() {
    return haylen_glyph_rect;
}

// A point of the draw in texels from the corner of its glyph. The point of the draw itself comes from the corner of the quad and the whole size of the glyph alone, so it lands on the same spot of the glyph wherever the atlas holds it, and a point that a material moves away from it keeps the move in texels.
vec2 haylen_glyph_point(vec2 point, vec4 texels) {
    return haylen_glyph_corner * (texels.zw - texels.xy) + (point - uv) * haylen_texture_size();
}
#endif

// The distance field of the glyph at a point. A text program takes the point in texels from the corner of the glyph, kept half a texel inside the glyph, and the GPU blends the four texels around it. A GPU blends by the place of the point among 256 inside a texel, so the point moves to the nearest one first. The atlas is a power of two wide and tall, which keeps the point exact in texture coordinates, so one text draws the same pixels wherever its glyphs sit in the atlas. The other programs read their texture like any lookup at the point, and pass the source of the draw as the texels of the glyph.
float haylen_text_field(vec2 point, vec4 texels) {
#ifdef HAYLEN_TEXT
    vec2 place = floor(clamp(point, vec2(0.5), texels.zw - texels.xy - 0.5) * 256.0 + 0.5) / 256.0;
    return textureLod(sampler2D(sprite_texture, sprite_sampler), (texels.xy + place) * haylen_glyph_scale.xy, 0.0).r;
#else
    return haylen_texture_from(haylen_inside(point), point).r;
#endif
}

// How much the distance of the field changes across one pixel of the screen, as `fwidth` measures it, taken from the field a step to each side of the point, to the right and down, where a step is half a pixel times the stretch. So the smoothing is the same on GPUs that take derivatives once for each block of four pixels and on those that take them for each pixel, while the derivatives of the distance itself would differ between them.
float haylen_text_smoothing(vec2 point, vec4 texels, vec4 steps, vec2 stretch) {
    float horizontal = haylen_text_field(point + steps.xy, texels) - haylen_text_field(point - steps.xy, texels);
    float vertical = haylen_text_field(point + steps.zw, texels) - haylen_text_field(point - steps.zw, texels);
    return dot(abs(vec2(horizontal, vertical)), 1.0 / stretch);
}

// A color where a glyph covers a share of the pixel, whose every channel shrinks with the share when it holds its alpha already.
vec4 haylen_covered(vec4 value, float share) {
    return haylen_output_premultiply > 1.5 ? value * share : vec4(value.rgb, value.a * share);
}

// A glyph of a text atlas, which stores a signed distance field whose edge is 0.5, filled with the draw color and outlined with the flash color. The text program of the engine compiles once more with `HAYLEN_TEXT_PLAIN` for the glyphs without an outline, a synthetic bold or softness, which most text is, since a modest GPU does the work of the outline and the softness for every glyph that a branch would skip. A synthetic bold spreads the glyph along its baseline by a share of its quad to each side, the union of the glyph moved left and moved right, so its strokes widen while the gaps above and below them, such as the one between the dot of an i and its stem, stay as open as the font draws them. The softness widens the edge into a blur for soft shadows and glows. With the smoothing of the edge on screen the outline and the softness shrink together to stop a sixteenth of the field short of 0, which the border of the quad of the glyph reaches, so a glyph never shows its quad at any size. The fill covers the outline in premultiplied colors, so each coverage counts once, and the result returns to straight colors.
vec4 haylen_text_at(vec2 at, vec4 texels, vec4 steps, vec2 stretch) {
    float distance = haylen_text_field(at, texels);
#ifdef HAYLEN_TEXT_PLAIN
    float smoothing = max(haylen_text_smoothing(at, texels, steps, stretch) * 0.7, 0.0001);
    mediump float share = smoothstep(0.5 - smoothing, 0.5 + smoothing, distance);
#ifdef HAYLEN_SMALL
    return color * share;
#else
    return haylen_covered(color, share);
#endif
#else
    if (haylen_text_style.y > 0.0) {
        vec2 spread = vec2(haylen_text_style.y * (texels.z - texels.x), 0.0);
        distance = max(haylen_text_field(at - spread, texels), haylen_text_field(at + spread, texels));
    }
    float smoothing = max(haylen_text_smoothing(at, texels, steps, stretch) * 0.7, 0.0001);

    // A glyph without a visible outline and without softness is its fill alone.
    if (haylen_flash.a <= 0.0 && haylen_text_style.z <= 0.0) {
        return haylen_covered(color, smoothstep(0.5 - smoothing, 0.5 + smoothing, distance));
    }

    float reach = haylen_text_style.x + haylen_text_style.z;
    float room = max(0.4375 - smoothing, 0.0);
    float fit = reach > room ? room / reach : 1.0;
    float outline = haylen_text_style.x * fit;
    float blur = smoothing + haylen_text_style.z * fit;
    float fill = smoothstep(0.5 - blur, 0.5 + blur, distance);
    float border = smoothstep(0.5 - outline - blur, 0.5 - outline + blur, distance);
    if (haylen_output_premultiply > 1.5) {
        vec4 inside = color * fill;
        return inside + haylen_flash * border * (1.0 - inside.a);
    }

    vec4 inner = vec4(color.rgb * color.a, color.a) * fill;
    vec4 outer = vec4(haylen_flash.rgb * haylen_flash.a, haylen_flash.a) * border;
    vec4 glyph = inner + outer * (1.0 - inner.a);
    return vec4(glyph.rgb / max(glyph.a, 0.0001), glyph.a);
#endif
}

// The glyph at a point of the draw, which a material may move away from its texture coordinate.
vec4 haylen_text(vec2 point) {
#ifdef HAYLEN_TEXT
    vec4 texels = haylen_glyph_texels();
    vec2 at = haylen_glyph_point(point, texels);
    vec4 steps = 0.5 * vec4(dFdx(at), dFdy(at));
    vec2 stretch = haylen_glyph_stretch(steps);
    return haylen_text_at(at, texels, steps * stretch.xxyy, stretch);
#else
    return haylen_text_at(point, haylen_source, 0.5 * vec4(dFdx(point), dFdy(point)), vec2(1.0));
#endif
}

#ifdef HAYLEN_TEXT
// The glyph at the texture coordinate of the draw, which is how text draws without a material.
vec4 haylen_draw_text() {
    vec4 texels = haylen_glyph_texels();
    return haylen_text_at(haylen_glyph_corner * (texels.zw - texels.xy), texels, haylen_glyph_steps, haylen_glyph_scale.zw);
}
#endif

// The color the draw has without a material: the sprite, or the glyph when the material draws text.
vec4 haylen_base(vec2 point) {
#ifdef HAYLEN_TEXT
    return haylen_text(point);
#else
    return haylen_sprite(point);
#endif
}

// Turns a tangent-space normal with y pointing up the image, such as a normal map texel mapped to -1 to 1, into the world, through the flips and the rotation of the sprite.
vec2 haylen_world_normal(vec3 tangent) {
    float flags = haylen_transform.y;
    vec2 normal = vec2(tangent.x, -tangent.y);
    if (mod(floor(flags / 4.0), 2.0) >= 1.0) {
        normal = normal.yx;
    }
    if (mod(flags, 2.0) >= 1.0) {
        normal.x = -normal.x;
    }
    if (mod(floor(flags / 2.0), 2.0) >= 1.0) {
        normal.y = -normal.y;
    }
    float sine = sin(haylen_transform.x);
    float cosine = cos(haylen_transform.x);
    return vec2(normal.x * cosine - normal.y * sine, normal.x * sine + normal.y * cosine);
}
@end
