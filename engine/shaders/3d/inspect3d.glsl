// The debug views of a camera of 3D, which cover the image of the view with one triangle and show what its G-buffer, the clusters of its lights, the cascades of its sun or a pass of the values of its surfaces hold, in place of the light of the surfaces. Data that a surface keeps as a number, such as its roughness, writes the light that the curve of sRGB shows as that number, so a pixel of the screen reads as the value.
@feature stereo HAYLEN_STEREO
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/draw3d.glsl
@include haylen/3d/view3d.glsl
@include haylen/3d/lighting3d.glsl
@include haylen/3d/palette3d.glsl

@fs inspect3d_fs
// The settings: the view, a value of `DebugView3D`, the depth where nothing drew, the alpha of a pixel without a surface and the number at the top of the scale of the view. The range: the near and the far distance of the view in meters, 1 for an orthographic view and the count of the cascades of its sun. The far distances of the cascades. Then the numbers that take a depth to its distance, which `haylen/3d/view3d.glsl` describes.
layout(binding=0) uniform inspect3d_params {
    vec4 settings;
    vec4 range;
    vec4 splits;
    vec4 view_size;
    vec4 view_offsets;
    vec4 view_depth;
};

@include_block haylen_gamut3d
@include_block haylen_view_lights3d
@include_block haylen_clusters3d
@include_block haylen_view3d
@include_block haylen_srgb
@include_block haylen_palette3d

@sample_type depth_image depth
@sampler_type nearest nonfiltering
layout(binding=0) uniform texture2D depth_image;
@sample_type surface_image unfilterable_float
layout(binding=1) uniform texture2D surface_image;
@sample_type source_image unfilterable_float
layout(binding=2) uniform texture2D source_image;
layout(binding=0) uniform sampler nearest;

out vec4 frag_color;

const int kWireframe = 1;
const int kNormals = 2;
const int kOverdraw = 4;
const int kLightComplexity = 5;
const int kCascades = 6;
const int kLods = 8;
const int kRoughness = 10;
const int kVelocity = 13;
const int kDepth = 14;

// The stripes of a surface that has no such value.
vec3 stripes(vec2 pixel) {
    return vec3(mod(pixel.x + pixel.y, 16.0) < 8.0 ? 0.03 : 0.08);
}

int count_lights(float distance) {
    int cluster = haylen_find_cluster(distance);
    int count = int(haylen_light_counts.x);
    if (cluster < 0) {
        return count;
    }

    // The decals of the cluster follow its lights in the list, past the places of the lights of the view.
    int lights = int(haylen_light_counts.x + haylen_light_counts.y);
    int first = int(haylen_cluster_word(cluster * 2));
    int entries = int(haylen_cluster_word(cluster * 2 + 1));
    for (int index = 0; index < entries; ++index) {
        if (haylen_cluster_entry(first + index) >= lights) {
            break;
        }
        ++count;
    }
    return count;
}

vec3 show_depth(float distance) {
    float share = range.z > 0.5 ? (distance - range.x) / (range.y - range.x) : log(max(distance, range.x) / range.x) / log(range.y / range.x);
    return haylen_decode_srgb(vec3(1.0 - clamp(share, 0.0, 1.0)));
}

// The hue tells the direction of the motion on the screen, red to the right and a quarter of the wheel further for each quarter turn clockwise, and the brightness its length in pixels.
vec3 show_velocity(vec2 moved) {
    float pixels = length(moved);
    if (pixels < 0.01) {
        return vec3(0.0);
    }

    // A motion along a row may hold a negative 0, from which some GPUs turn the angle half around.
    float down = moved.y == 0.0 ? 0.0 : moved.y;
    return haylen_palette_hue(atan(down, moved.x) / 6.2831853) * clamp(pixels / settings.w, 0.05, 1.0);
}

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(sampler2D(depth_image, nearest), at, 0).r;
    vec4 surface = texelFetch(sampler2D(surface_image, nearest), at, 0);
    vec4 source = texelFetch(sampler2D(source_image, nearest), at, 0);
    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    bool covered = depth != settings.y;
    int shown = int(settings.x);
    vec3 unknown = stripes(gl_FragCoord.xy);
    vec3 color = vec3(0.0);
    if (shown == kWireframe) {
        // The lines behind a surface stay in sight and darker.
        color = source.r > 0.5 ? (source.g > 0.5 ? vec3(1.0) : vec3(0.1)) : vec3(0.0);
        covered = covered || source.r > 0.5;
    } else if (shown == kOverdraw) {
        float layers = floor(source.b * 255.0 + 0.5);
        color = layers > 0.5 ? haylen_palette_ramp((layers - 1.0) / (settings.w - 1.0)) : vec3(0.0);
        covered = layers > 0.5;
    } else if (shown == kLods) {
        int level = int(source.b * 255.0 + 0.5) - 1;
        color = level < 0 ? unknown : haylen_palette_step(level);
        covered = covered || level >= 0;
    } else if (shown == kNormals) {
        color = haylen_decode_srgb(haylen_unfold_normal(surface.xy) * 0.5 + 0.5);
    } else if (shown == kRoughness) {
        color = haylen_decode_srgb(vec3(surface.z));
    } else if (shown == kDepth) {
        color = show_depth(distance);
    } else if (shown == kVelocity) {
        color = show_velocity(source.xy);
    } else if (shown == kLightComplexity) {
        color = haylen_palette_ramp(covered ? float(count_lights(distance)) / settings.w : 0.0);
    } else if (shown == kCascades) {
        int cascades = int(range.w + 0.5);
        color = unknown;
        for (int index = 3; index >= 0; --index) {
            color = index < cascades && distance < splits[index] ? haylen_palette_step(index) : color;
        }
    } else {
        // The values of the surfaces lie over their stripes, premultiplied, as the image of the view keeps its light.
        vec4 behind = covered ? vec4(haylen_view_light(unknown), 1.0) : vec4(0.0, 0.0, 0.0, settings.z);
        frag_color = vec4(source.rgb + behind.rgb * (1.0 - source.a), source.a + behind.a * (1.0 - source.a));
        return;
    }
    frag_color = covered ? vec4(haylen_view_light(color), 1.0) : vec4(0.0, 0.0, 0.0, settings.z);
}
@end

@program inspect3d screen_vs inspect3d_fs
