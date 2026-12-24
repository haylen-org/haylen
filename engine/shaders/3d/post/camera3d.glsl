// The effects of a camera over the light of a 3D view. Every program places a pixel in the whole image that the view draws a part of, with `place`, the left and top edges of the light in the image and 1 over the size of the image, and `view`, the size of the light in pixels and, in its fourth number, 1 where its light is compressed as x / (1 + x), as in a view of 8 bits. The program `lens3d` bends the image as a lens does, splits its colors at the edges, sharpens it, darkens its corners and adds the grain of film in one pass. The programs of the depth of field measure the blur of each pixel from its distance or its place into an image of half the size with `dof3d_coc`, gather the light of a disc or of the shape of the blades of an aperture around each pixel of that image with `dof3d_gather`, what lies behind apart from what spreads in front of it, join the points of that gather into even discs with `dof3d_fill`, and lay both over the light of the view with `dof3d_combine`. The programs of the motion blur find the longest move of the pixels of each tile of the view with `motion3d_tiles`, first across the tiles and then down them, with how far every other pixel moves along it, and that of the tiles around each one with `motion3d_spread`, and `motion3d` blurs each pixel along its own motion and spreads what moves past it over it, and `radial3d` blurs each pixel around a center or toward it. Every program also compiles with `stereo`, which draws both eyes of a view of two eyes at once, each in its own layer of the images, and whose depth of field reads the numbers of each eye.
@include haylen/3d/stereo3d.glsl
@include haylen/3d/view3d.glsl
@include haylen/3d/tone3d.glsl

@block haylen_camera3d
// The place of the pixel in the whole image, in pixels from its top-left corner.
vec2 camera3d_image_pixel(vec4 place) {
    return place.xy + gl_FragCoord.xy;
}

vec3 camera3d_read(haylen_layer_texture image, sampler lookup, vec2 pixel, vec4 view) {
    vec3 color = textureLod(haylen_layer_sampler(image, lookup), haylen_layer_point(pixel / view.xy), 0.0).rgb;
    return view.w > 0.5 ? haylen_expand_light(color) : color;
}

vec3 camera3d_store(vec3 color, vec4 view) {
    return view.w > 0.5 ? color / (1.0 + color) : color;
}

// Shortens a move to the most pixels that the view may read away from a pixel, where `reach` is above 0.
vec2 camera3d_bound(vec2 move, float reach) {
    float size = length(move);
    return reach > 0.0 && size > reach ? move * (reach / size) : move;
}
@end

@fs lens3d_fs
@include_block haylen_stereo3d
// The lens: the split of the colors as a share of half the height of the image at its corners, the bend, which bulges the image out below 0 and pinches it in above 0, the scale that keeps every lookup of the bend inside the image, so it fills the view, and the share of sharpening. The vignette: its darkening, the share of the way from the middle of each edge that it fades over and how round it is, from the shape of the image at 0 to a circle at 1. The grain: its strength, its size in pixels, its seed, which changes every frame unless the motion is reduced, and the most pixels the view reads away from a pixel, 0 for no bound.
layout(binding=0) uniform lens3d_params {
    vec4 place;
    vec4 view;
    vec4 lens;
    vec4 vignette;
    vec4 grain;
};
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_camera3d

float lens3d_noise(vec2 cell) {
    vec3 seeded = fract(vec3(cell.xyx) * 0.1031 + grain.z * 0.6180339);
    seeded += dot(seeded, seeded.yzx + 33.33);
    return fract((seeded.x + seeded.y) * seeded.z);
}

void main() {
    vec2 size = 1.0 / place.zw;
    vec2 half_size = size * 0.5;
    vec2 aspect = vec2(half_size.x / half_size.y, 1.0);
    vec2 from_center = (camera3d_image_pixel(place) - half_size) / half_size.y;
    float corner = dot(aspect, aspect);
    float spread = dot(from_center, from_center) / corner;
    float bend = lens.y < 0.0 ? 1.0 - lens.y * spread : 1.0 / (1.0 + lens.y * spread);
    vec2 bent = from_center * bend * lens.z;

    vec2 move = camera3d_bound((bent - from_center) * half_size.y, grain.w);
    vec2 split = camera3d_bound(bent * lens.x * half_size.y, grain.w);
    vec2 at = gl_FragCoord.xy + move;
    vec3 center = camera3d_read(light_image, light_sampler, at, view);
    vec3 color = vec3(camera3d_read(light_image, light_sampler, at + split, view).r, center.g, camera3d_read(light_image, light_sampler, at - split, view).b);

    if (lens.w > 0.0) {
        vec3 around = camera3d_read(light_image, light_sampler, at + vec2(1.0, 0.0), view) + camera3d_read(light_image, light_sampler, at - vec2(1.0, 0.0), view) + camera3d_read(light_image, light_sampler, at + vec2(0.0, 1.0), view) + camera3d_read(light_image, light_sampler, at - vec2(0.0, 1.0), view);
        color = max(color + (center - around * 0.25) * lens.w, vec3(0.0));
    }

    if (vignette.x > 0.0) {
        float reach = length(from_center / mix(aspect, vec2(1.0), vignette.z));
        color *= 1.0 - vignette.x * smoothstep(1.0 - vignette.y, 1.0, reach);
    }

    if (grain.x > 0.0) {
        float noise = lens3d_noise(floor(camera3d_image_pixel(place) / grain.y)) - 0.5;
        color *= max(1.0 + noise * 2.0 * grain.x, 0.0);
    }

    float alpha = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0).a;
    frag_color = vec4(camera3d_store(color, view), alpha);
}
@end

@block dof3d_focus
// The focus: the mode, 0 for the distance of the settings, 1 for the lens of a physical camera and 2 for a band of the image, the distance in focus in meters and the half width of the sharp band in meters or as a share of the height of the image. The transitions: the meters over which the blur grows in front of the band and behind it, or the share of the height of the image over which it grows away from the band, and the most blur, in pixels of the half image. The lens: its focal length in meters, the width of its aperture in meters and the height of its sensor in meters. The band: its middle as a share of the height of the image from the top. The images: the size of a pixel of the light in the images of half the size, and the pixels of the depth image that the frame moved the surfaces by for the antialiasing. The numbers that place the pixels of the view follow, four rows for each eye in a view of two eyes.
layout(binding=0) uniform haylen_dof3d_coc_params {
    vec4 place;
    vec4 view;
    vec4 focus;
    vec4 transitions;
    vec4 lens;
    vec4 band;
    vec4 images;
#ifdef HAYLEN_STEREO
    vec4 eye_reconstruction[8];
#else
    vec4 view_size;
    vec4 view_projection;
    vec4 view_offsets;
    vec4 view_depth;
#endif
};
#ifdef HAYLEN_STEREO
#define view_size eye_reconstruction[haylen_eye * 4]
#define view_offsets eye_reconstruction[haylen_eye * 4 + 2]
#define view_depth eye_reconstruction[haylen_eye * 4 + 3]
#endif
@end

@block dof3d_measure
// The place of a point of the light in the depth image, which has the size of the view, since an antialiasing may have made the view smaller than its light.
vec2 dof3d_depth_place(vec2 point) {
    return point * view_size.xy / view.xy;
}

// The blur of a texel of the depth image, in pixels of the half image, below 0 in front of the focus, or the blur of a row of the light for a band of the image.
float dof3d_blur(ivec2 texel, float row) {
    if (focus.x > 1.5) {
        float across = abs((place.y + row) * place.w - band.x);
        return clamp((across - focus.z) / transitions.x, 0.0, 1.0) * transitions.z;
    }

    float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(clamp(texel, ivec2(0), ivec2(view_size.xy) - 1)), 0).r;
    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    if (focus.x > 0.5) {
        float circle = lens.y * lens.x * (distance - focus.y) / max(distance * (focus.y - lens.x), 1e-6);

        // The gather spreads the blur as a radius, half of the circle, on an image of half the size.
        float pixels = circle / lens.z / place.w * 0.25;
        return clamp(pixels, -transitions.z, transitions.z);
    }

    float far_blur = clamp((distance - focus.y - focus.z) / transitions.y, 0.0, 1.0);
    float near_blur = clamp((focus.y - focus.z - distance) / transitions.x, 0.0, 1.0);
    return (far_blur - near_blur) * transitions.z;
}
@end

@block dof3d_aperture
// The share of the radius that the light reaches at an angle through an aperture of straight blades, all of it through a round one, whose blades are 0.
float dof3d_shape(float angle, float blades) {
    if (blades < 2.5) {
        return 1.0;
    }

    float side = 6.28318531 / blades;
    return cos(side * 0.5) / cos(mod(angle, side) - side * 0.5);
}

// The share of the radius of the blur that the last program of the gather spreads its lookups over, which the lookups of the first leave free at the rim.
const float kFill = 0.17;
@end

@fs dof3d_coc_fs
@include_block haylen_stereo3d
@include_block dof3d_focus
@sampler_type light_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture depth_image;
layout(binding=1) uniform sampler depth_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_view3d
@include_block haylen_camera3d
@include_block dof3d_measure

// A pixel of half the size takes the largest blur of the four pixels it covers and the light of those that share it, so the edge of a sharp surface never mixes into the blurred light around it.
void main() {
    vec2 first = floor(gl_FragCoord.xy) * 2.0 + 0.5;
    float blurs[4];
    float chosen = 0.0;
    for (int index = 0; index < 4; ++index) {
        vec2 pixel = first + vec2(float(index & 1), float(index >> 1));
        blurs[index] = dof3d_blur(ivec2(dof3d_depth_place(pixel)), floor(pixel.y));
        chosen = abs(blurs[index]) > abs(chosen) ? blurs[index] : chosen;
    }

    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int index = 0; index < 4; ++index) {
        float weight = abs(chosen) > 1e-4 ? max(blurs[index] / chosen, 0.0) : 1.0;
        sum += camera3d_read(light_image, light_sampler, first + vec2(float(index & 1), float(index >> 1)), view) * weight;
        weights += weight;
    }
    frag_color = vec4(sum / weights, chosen);
}
@end

@fs dof3d_gather_fs
@include_block haylen_stereo3d
// The settings: 1 over the size of the half image, the most blur in its pixels, and the blades of the aperture, 0 for a round one. The program writes what lies behind the front of each pixel, with the pixels that its blur reaches in the alpha, and the light in front of the focus that spreads over the pixel, premultiplied by the share that it covers.
layout(binding=0) uniform dof3d_gather_params {
    vec4 settings;
};
@sampler_type coc_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture coc_image;
layout(binding=0) uniform sampler coc_sampler;

layout(location=0) out vec4 frag_back;
layout(location=1) out vec4 frag_front;

@include_block dof3d_aperture

// The rings of lookups, of which each has 8 more than the one inside it, and the small ring that shares the weight of the middle, which finds what a little blur in front of the focus spreads.
const int kRings = 3;
const float kInner = 0.12;
const float kInnerWeight = 1.0 / 9.0;

// The light in front of the focus with its weight, the largest of its blurs, and the light behind it with its weight.
vec4 front_light;
float front_blur;
vec4 back_light;

float dof3d_reaches(float blur, float radius) {
    return clamp(blur - radius + 1.0, 0.0, 1.0) * clamp(blur, 0.0, 1.0);
}

// Takes the light of a lookup: in front of the focus where its blur reaches the pixel, and behind it where its blur reaches the pixel too, so a sharp surface gives none, or for a pixel in front of the focus wherever the lookup lies behind that front.
void dof3d_take(float blur, float angle, float radius, float weight) {
    float away = radius * (1.0 - kFill) * dof3d_shape(angle, settings.w);
    vec4 other = textureLod(haylen_layer_sampler(coc_image, coc_sampler), haylen_layer_point((gl_FragCoord.xy + vec2(cos(angle), sin(angle)) * away) * settings.xy), 0.0);
    float front = dof3d_reaches(-other.a, radius) * weight;
    front_light += vec4(other.rgb, 1.0) * front;
    front_blur = front > 0.0 ? max(front_blur, -other.a) : front_blur;

    float back = blur < -0.5 ? step(-0.5, other.a) : dof3d_reaches(other.a, radius);
    back_light += vec4(other.rgb, 1.0) * back * weight;
}

void dof3d_take_rings(float blur, float radius) {
    for (int ring = 1; ring <= kRings; ++ring) {
        int count = ring * 8;
        for (int index = 0; index < count; ++index) {
            dof3d_take(blur, 6.28318531 * float(index) / float(count), radius * float(ring) / float(kRings), 1.0);
        }
    }
}

// The share of the weight of all lookups that a blur reaches.
float dof3d_expected(float blur, float radius) {
    float sum = kInnerWeight + 8.0 * kInnerWeight * clamp(blur - kInner * radius + 1.0, 0.0, 1.0);
    for (int ring = 1; ring <= kRings; ++ring) {
        sum += float(ring * 8) * clamp(blur - radius * float(ring) / float(kRings) + 1.0, 0.0, 1.0);
    }
    return sum;
}

void main() {
    vec4 center = textureLod(haylen_layer_sampler(coc_image, coc_sampler), haylen_layer_point(gl_FragCoord.xy * settings.xy), 0.0);
    float most = settings.z;
    float own = abs(center.a);

    // The lookups over the most blur find everything in front of the focus that spreads over the pixel. The light of the pixel itself counts behind the front only where nothing else does.
    front_light = vec4(0.0);
    front_blur = max(-center.a, 0.0);
    back_light = vec4(center.rgb, 1.0) * 1e-4;
    dof3d_take(center.a, 0.0, 0.0, kInnerWeight);
    for (int index = 0; index < 8; ++index) {
        dof3d_take(center.a, 0.78539816 * float(index), most * kInner, kInnerWeight);
    }
    dof3d_take_rings(center.a, most);
    float covered = clamp(front_light.a / dof3d_expected(front_blur, most), 0.0, 1.0);
    vec4 front = vec4(front_light.rgb / max(front_light.a, 1e-4), 1.0) * covered;
    float reach = max(own, front_blur);

    // A pixel of a smaller blur gathers over its own disc, which the lookups over the most blur would find only a few points of.
    if (own > 0.5 && own < most * 0.95) {
        float share = center.a < 0.0 ? clamp((own / front_blur - 0.6) / 0.3, 0.0, 1.0) : 0.0;
        front_light = vec4(0.0);
        back_light = vec4(center.rgb, 1.0) * 1e-4;
        dof3d_take(center.a, 0.0, 0.0, 1.0);
        dof3d_take_rings(center.a, own);
        front = mix(front, front_light / float(1 + 4 * kRings * (kRings + 1)), share);
    }
    frag_back = vec4(back_light.rgb / back_light.a, reach);
    frag_front = front;
}
@end

@fs dof3d_fill_fs
@include_block haylen_stereo3d
// The settings of the gather. A small disc of 8 lookups around each pixel, a share of the blur that reaches it, joins the points that the gather leaves of a bright light into an even disc, with a ring of 8 more inside it where that disc is wider than 2 pixels, whose points lie farther apart.
layout(binding=0) uniform dof3d_fill_params {
    vec4 settings;
};
layout(binding=0) uniform haylen_layer_texture back_image;
layout(binding=0) uniform sampler back_sampler;
layout(binding=1) uniform haylen_layer_texture front_image;
layout(binding=1) uniform sampler front_sampler;

layout(location=0) out vec4 frag_back;
layout(location=1) out vec4 frag_front;

@include_block dof3d_aperture

void main() {
    vec4 back = textureLod(haylen_layer_sampler(back_image, back_sampler), haylen_layer_point(gl_FragCoord.xy * settings.xy), 0.0);
    vec4 front = textureLod(haylen_layer_sampler(front_image, front_sampler), haylen_layer_point(gl_FragCoord.xy * settings.xy), 0.0);
    float reach = back.a * kFill;
    int count = reach > 2.0 ? 16 : 8;
    for (int index = 0; index < count; ++index) {
        bool inside = index >= 8;
        float angle = 0.78539816 * (float(index) + (inside ? 0.0 : 0.5));
        float away = reach * (inside ? 0.55 : 1.0) * dof3d_shape(angle, settings.w);
        vec2 place = (gl_FragCoord.xy + vec2(cos(angle), sin(angle)) * away) * settings.xy;
        back += textureLod(haylen_layer_sampler(back_image, back_sampler), haylen_layer_point(place), 0.0);
        front += textureLod(haylen_layer_sampler(front_image, front_sampler), haylen_layer_point(place), 0.0);
    }
    frag_back = back / float(count + 1);
    frag_front = front / float(count + 1);
}
@end

@fs dof3d_combine_fs
@include_block haylen_stereo3d
@include_block dof3d_focus
@sampler_type light_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture depth_image;
layout(binding=1) uniform sampler depth_sampler;
layout(binding=2) uniform haylen_layer_texture back_image;
layout(binding=2) uniform sampler back_sampler;
layout(binding=3) uniform haylen_layer_texture front_image;
layout(binding=3) uniform sampler front_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_view3d
@include_block haylen_camera3d
@include_block dof3d_measure

// The share of the blurred light in a pixel, from the texels of the depth image around the place where the frame drew the pixel. The antialiasing moves that place in every frame, so the texels weigh by how near they lie, which keeps the edge of a sharp surface still, and a pixel that such an edge crosses keeps its sharp light.
float dof3d_share() {
    vec2 around = dof3d_depth_place(gl_FragCoord.xy) + images.zw - 0.5;
    ivec2 texel = ivec2(floor(around));
    vec2 way = around - floor(around);
    float row = floor(gl_FragCoord.y);
    float sum = 0.0;
    for (int index = 0; index < 4; ++index) {
        ivec2 corner = ivec2(index & 1, index >> 1);
        vec2 near = mix(1.0 - way, way, vec2(corner));
        sum += clamp(abs(dof3d_blur(texel + corner, row)), 0.0, 1.0) * near.x * near.y;
    }
    return clamp(sum * 2.0 - 1.0, 0.0, 1.0);
}

// Each pixel of the view takes the light behind the front by its own blur, measured at the size of the view, so what lies in focus keeps its exact edge, and then the light in front of the focus that spreads over it.
void main() {
    vec4 light = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0);
    vec3 color = view.w > 0.5 ? haylen_expand_light(light.rgb) : light.rgb;
    vec3 back = textureLod(haylen_layer_sampler(back_image, back_sampler), haylen_layer_point(gl_FragCoord.xy * images.xy), 0.0).rgb;
    vec4 front = textureLod(haylen_layer_sampler(front_image, front_sampler), haylen_layer_point(gl_FragCoord.xy * images.xy), 0.0);
    vec3 blurred = mix(color, back, dof3d_share()) * (1.0 - front.a) + front.rgb;
    frag_color = vec4(camera3d_store(blurred, view), light.a);
}
@end

@block haylen_motion_tiles3d
// Joins the longest move of a place, whose third number is how far the least of its moves goes along it, with that of another place.
vec3 motion3d_join(vec3 one, vec3 other) {
    bool longer = dot(other.xy, other.xy) > dot(one.xy, one.xy);
    vec3 first = longer ? other : one;
    vec3 second = longer ? one : other;
    float lengths = length(first.xy) * length(second.xy);
    float alike = lengths > 0.0 ? max(dot(first.xy, second.xy) / lengths, 0.0) : 0.0;
    return vec3(first.xy, min(first.z, second.z * alike));
}
@end

@fs motion3d_tiles_fs
@include_block haylen_stereo3d
// The settings: the share of the motion of a frame that the shutter keeps, the most pixels a pixel blurs over, the texels on each side of a tile, and 0 where the pass takes the motion image across its tiles or 1 where it takes the result down them. The motion: the pixels of the light in one of the motion image across and down, and the last texel of the image that the pass reads.
layout(binding=0) uniform motion3d_tiles_params {
    vec4 settings;
    vec4 motion;
};
@sampler_type source_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture source_image;
layout(binding=0) uniform sampler source_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_camera3d
@include_block haylen_motion_tiles3d

// Each tile keeps the longest move of its pixels, in pixels of the light, and how far the least of its moves goes along it.
void main() {
    bool down = settings.w > 0.5;
    int side = int(settings.z);
    ivec2 way = down ? ivec2(0, 1) : ivec2(1, 0);
    ivec2 first = ivec2(gl_FragCoord.xy) * (down ? ivec2(1, side) : ivec2(side, 1));
    ivec2 last = ivec2(motion.zw);
    vec3 joined = vec3(0.0);
    for (int index = 0; index < side; ++index) {
        ivec2 texel = min(first + way * index, last);
        vec4 source = texelFetch(haylen_layer_sampler(source_image, source_sampler), haylen_layer_texel(texel), 0);
        vec2 move = camera3d_bound(source.xy * motion.xy * settings.x, settings.y);
        vec3 found = down ? source.xyz : vec3(move, length(move));
        joined = index == 0 ? found : motion3d_join(joined, found);
    }
    frag_color = vec4(joined, 0.0);
}
@end

@fs motion3d_spread_fs
@include_block haylen_stereo3d
// The settings: the last tile across and down.
layout(binding=0) uniform motion3d_spread_params {
    vec4 settings;
};
@sampler_type tiles_sampler nonfiltering
layout(binding=0) uniform haylen_layer_texture tiles_image;
layout(binding=0) uniform sampler tiles_sampler;

out vec4 frag_color;

@include_block haylen_motion_tiles3d

// Each tile joins the moves of the tiles around it, since what moves there may reach its pixels.
void main() {
    vec3 joined = vec3(0.0);
    for (int index = 0; index < 9; ++index) {
        ivec2 tile = clamp(ivec2(gl_FragCoord.xy) + ivec2(index % 3, index / 3) - 1, ivec2(0), ivec2(settings.xy));
        vec4 around = texelFetch(haylen_layer_sampler(tiles_image, tiles_sampler), haylen_layer_texel(tile), 0);
        joined = index == 0 ? around.xyz : motion3d_join(joined, around.xyz);
    }
    frag_color = vec4(joined, 0.0);
}
@end

@fs motion3d_fs
@include_block haylen_stereo3d
// The settings: the share of the motion of a frame that the shutter keeps, the most pixels a pixel blurs over, the lookups along the motion, and the depth that the depth image holds where no surface drew. The motion: the pixels of the motion image in a pixel of the light, across and down, which an antialiasing may have made larger, and the pixels of the light in one of the motion image. The tiles: the texels of the motion image on each side of a tile. The numbers that place the pixels of the view follow, four rows for each eye in a view of two eyes.
layout(binding=0) uniform haylen_motion3d_blur_params {
    vec4 place;
    vec4 view;
    vec4 settings;
    vec4 motion_scale;
    vec4 tiles;
#ifdef HAYLEN_STEREO
    vec4 eye_reconstruction[8];
#else
    vec4 view_size;
    vec4 view_projection;
    vec4 view_offsets;
    vec4 view_depth;
#endif
};
#ifdef HAYLEN_STEREO
#define view_size eye_reconstruction[haylen_eye * 4]
#define view_offsets eye_reconstruction[haylen_eye * 4 + 2]
#define view_depth eye_reconstruction[haylen_eye * 4 + 3]
#endif
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;
@sampler_type motion_sampler nonfiltering
layout(binding=1) uniform haylen_layer_texture motion_image;
layout(binding=1) uniform sampler motion_sampler;
@sampler_type tiles_sampler nonfiltering
layout(binding=2) uniform haylen_layer_texture tiles_image;
layout(binding=2) uniform sampler tiles_sampler;
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=3) uniform haylen_layer_texture depth_image;
layout(binding=3) uniform sampler depth_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_view3d
@include_block haylen_camera3d

ivec2 motion3d_texel(vec2 pixel) {
    return min(ivec2(pixel * motion_scale.xy), ivec2(view_size.xy) - 1);
}

vec2 motion3d_move(ivec2 texel) {
    vec2 moved = texelFetch(haylen_layer_sampler(motion_image, motion_sampler), haylen_layer_texel(texel), 0).rg * motion_scale.zw;
    return camera3d_bound(moved * settings.x, settings.y);
}

// The distance of the surface that a texel shows, or one behind every surface where none drew.
float motion3d_distance(ivec2 texel) {
    float depth = texelFetch(haylen_layer_sampler(depth_image, depth_sampler), haylen_layer_texel(texel), 0).r;
    return depth == settings.w ? 1e7 : haylen_view_distance(depth, view_size, view_offsets, view_depth);
}

// The motion and the distance of the surface that the pixel shows at a move away from this one, inside the view.
vec3 motion3d_surface(vec2 move) {
    ivec2 texel = motion3d_texel(clamp(gl_FragCoord.xy + move, vec2(0.5), view.xy - 0.5));
    return vec3(motion3d_move(texel), motion3d_distance(texel));
}

// How much of a surface that moves so passes a place away from it along a way: as much as its motion goes along that way, as far as half of it reaches.
float motion3d_pass(vec2 move, vec2 way, float away) {
    float reach = length(move);
    return clamp(reach * 0.5 - away + 1.0, 0.0, 1.0) * abs(dot(move, way)) / max(reach, 0.0001);
}

// How much another surface lies behind one, from 0 in front of it over a half beside it to 1, over a fiftieth of the distance.
float motion3d_behind(float distance, float other) {
    return clamp(0.5 + (other - distance) / (0.02 * min(distance, other)), 0.0, 1.0);
}

// Blurs the pixel along its own motion, for a place whose pixels all move alike.
vec3 motion3d_together(vec2 move, int count) {
    vec3 sum = vec3(0.0);
    for (int index = 0; index < count; ++index) {
        float along = (float(index) + 0.5) / float(count) - 0.5;
        sum += camera3d_read(light_image, light_sampler, gl_FragCoord.xy + move * along, view);
    }
    return sum / float(count);
}

// Blurs the pixel along its own motion where something else moves near it, by the lookups of `motion3d_together` in pairs on both sides of the pixel. A surface behind that of the pixel gives its light as far as the motion of the pixel uncovers it, and one in front of it as far as its own motion passes the pixel. Where one side of a pair shows a surface that covers what the pixel uncovers, the other side stands in for it, and what no lookup gives stays the light of the pixel.
vec3 motion3d_under(vec3 center, vec3 surface, int count) {
    vec2 way = normalize(surface.xy);
    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int index = 0; index < count / 2; ++index) {
        vec2 move = surface.xy * ((float(index) + 0.5) / float(count));
        float away = length(move);
        float uncovered = motion3d_pass(surface.xy, way, away);
        vec3 ahead = motion3d_surface(move);
        vec3 back = motion3d_surface(-move);
        float ahead_weight = mix(motion3d_pass(ahead.xy, way, away), uncovered, motion3d_behind(surface.z, ahead.z));
        float back_weight = mix(motion3d_pass(back.xy, way, away), uncovered, motion3d_behind(surface.z, back.z));

        bool ahead_hidden = ahead.z > back.z;
        bool back_faster = abs(dot(back.xy, way)) > abs(dot(ahead.xy, way));
        float first = ahead_hidden && back_faster ? back_weight : ahead_weight;
        float second = ahead_hidden || back_faster ? back_weight : ahead_weight;
        sum += camera3d_read(light_image, light_sampler, gl_FragCoord.xy + move, view) * first;
        sum += camera3d_read(light_image, light_sampler, gl_FragCoord.xy - move, view) * second;
        weights += first + second;
    }
    float lookups = float(count / 2 * 2);
    return (sum + center * (lookups - weights)) / lookups;
}

// The light of what passes over the pixel along the longest move around it, and in the fourth number the share of the time that it covers the pixel. What moves as the pixel does never passes over it.
vec4 motion3d_over(vec3 surface, vec2 longest, int count) {
    float most = length(longest);
    vec2 way = longest / most;
    vec4 sum = vec4(0.0);
    for (int index = 0; index < count; ++index) {
        vec2 move = longest * ((float(index) + 0.5) / float(count) - 0.5);
        vec3 other = motion3d_surface(move);
        float apart = clamp(2.0 * length(other.xy - surface.xy) / most, 0.0, 1.0);
        float weight = motion3d_pass(other.xy, way, length(move)) * (1.0 - motion3d_behind(surface.z, other.z)) * apart;
        sum += vec4(camera3d_read(light_image, light_sampler, gl_FragCoord.xy + move, view), 1.0) * weight;
    }
    return sum / float(count);
}

// The light under what passes over the pixel, which a surface that moves by less than half a pixel keeps as it is.
vec3 motion3d_apart(vec3 center, vec3 surface, vec2 longest, int count) {
    vec4 over = motion3d_over(surface, longest, count);
    vec3 under = length(surface.xy) < 0.5 ? center : motion3d_under(center, surface, count);
    return over.rgb + under * (1.0 - over.a);
}

// The tile of the pixel tells what moves around it. Where nothing moves by half a pixel, the light stays as it is.
void main() {
    vec4 light = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0);
    ivec2 texel = motion3d_texel(gl_FragCoord.xy);
    vec4 around = texelFetch(haylen_layer_sampler(tiles_image, tiles_sampler), haylen_layer_texel(texel / int(tiles.x)), 0);
    float longest = length(around.xy);
    if (longest < 0.5) {
        frag_color = light;
        return;
    }

    int count = int(settings.z);
    vec3 center = view.w > 0.5 ? haylen_expand_light(light.rgb) : light.rgb;
    vec3 blurred = around.z > longest * 0.9 ? motion3d_together(motion3d_move(texel), count) : motion3d_apart(center, vec3(motion3d_move(texel), motion3d_distance(texel)), around.xy, count);
    frag_color = vec4(camera3d_store(blurred, view), light.a);
}
@end

@fs radial3d_fs
@include_block haylen_stereo3d
// The settings: the mode, 0 to spin around the center and 1 to zoom toward it, the strength, as the angle of the spin in radians or the share of the way to the center, the lookups, and the most pixels a pixel blurs over. The center: its place as a share of the size of the image from its top-left corner.
layout(binding=0) uniform radial3d_params {
    vec4 place;
    vec4 view;
    vec4 settings;
    vec4 center;
};
layout(binding=0) uniform haylen_layer_texture light_image;
layout(binding=0) uniform sampler light_sampler;

out vec4 frag_color;

@include_block haylen_expand3d
@include_block haylen_camera3d

void main() {
    vec2 pixel = camera3d_image_pixel(place);
    vec2 away = pixel - center.xy / place.zw;
    float alpha = texelFetch(haylen_layer_sampler(light_image, light_sampler), haylen_layer_texel(ivec2(gl_FragCoord.xy)), 0).a;
    int count = int(settings.z);
    vec3 sum = vec3(0.0);
    for (int index = 0; index < count; ++index) {
        float along = (float(index) + 0.5) / float(count) - 0.5;
        vec2 target = away;
        if (settings.x < 0.5) {
            float angle = along * settings.y;
            target = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * away;
        } else {
            target = away * (1.0 - (along + 0.5) * settings.y);
        }
        vec2 move = camera3d_bound(target - away, settings.w);
        sum += camera3d_read(light_image, light_sampler, gl_FragCoord.xy + move, view);
    }
    frag_color = vec4(camera3d_store(sum / float(count), view), alpha);
}
@end

@program lens3d stereo3d_vs lens3d_fs
@program dof3d_coc stereo3d_vs dof3d_coc_fs
@program dof3d_gather stereo3d_vs dof3d_gather_fs
@program dof3d_fill stereo3d_vs dof3d_fill_fs
@program dof3d_combine stereo3d_vs dof3d_combine_fs
@program motion3d_tiles stereo3d_vs motion3d_tiles_fs
@program motion3d_spread stereo3d_vs motion3d_spread_fs
@program motion3d stereo3d_vs motion3d_fs
@program radial3d stereo3d_vs radial3d_fs
@variants lens3d [stereo]
@variants dof3d_coc [stereo]
@variants dof3d_gather [stereo]
@variants dof3d_fill [stereo]
@variants dof3d_combine [stereo]
@variants motion3d_tiles [stereo]
@variants motion3d_spread [stereo]
@variants motion3d [stereo]
@variants radial3d [stereo]
