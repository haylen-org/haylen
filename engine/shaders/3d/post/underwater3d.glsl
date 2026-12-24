// The water between the camera and what a view shows under it, which `Underwater3D` lays over the light of the view: it takes the light away along the part of each ray that lies in the water and scatters the light of the sky and the suns toward the eye. A lens that is half under water sees each side of the line where the waves cross it.
@include haylen/3d/post3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/media3d.glsl
@include haylen/3d/waves3d.glsl

@fs underwater3d_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth
@include_block haylen_expand3d
@include_block haylen_media3d

// The numbers of the waves, as the water surface shader of `water3d.glsl` takes them from `Water3D`.
layout(binding=2) uniform underwater3d_waves {
    vec4 water_count;
    vec4 water_waves[32];
    vec4 water_grid;
    vec4 water_pushers[8];
    vec4 water_detail;
    vec4 water_cascades[3];
    vec4 water_layers;
    vec4 water_wake[2];
};

// The height of the still water, the near distance of the camera, 1 where the waves may cross the lens and 0 where all of it lies under them. The share of each color that a meter of the water takes away. The light of the sky and that of the suns on the water, as the illuminance of a surface that faces up without the exposure of the view. The color of the water over pi, with 1 where the light probes at the lens give their light. The three rows for each eye that take a point of its camera into the world.
layout(binding=3) uniform underwater3d_params {
    vec4 under_place;
    vec4 under_extinction;
    vec4 under_sky;
    vec4 under_suns;
    vec4 under_color;
    vec4 under_eyes[6];
};

layout(binding=5) uniform texture2DArray water_displacement;
layout(binding=5) uniform sampler water_displacement_sampler;
layout(binding=6) uniform texture2D water_wake_heights;
layout(binding=6) uniform sampler water_wake_heights_sampler;

// The light of the grids of light probes at the lens for a surface that faces up, with the share that it leaves to the light of the sky, which `eyelight3d` draws.
layout(binding=7) uniform texture2D under_probes;
layout(binding=7) uniform sampler under_probes_sampler;

@include_block haylen_waves3d

vec3 underwater3d_world(vec2 pixel, float distance) {
    vec4 point = vec4(haylen_view_point(pixel, distance, haylen_post_view_size, haylen_post_view_projection, haylen_post_view_offsets), 1.0);
    int row = haylen_eye * 3;
    return vec3(dot(under_eyes[row], point), dot(under_eyes[row + 1], point), dot(under_eyes[row + 2], point));
}

// How far the water stands over its still height at a place. The waves carry the water along, so the water that is there now rested somewhere else, which a few steps find.
float underwater3d_height(vec2 place) {
    vec2 rest = place;
    vec3 moved = vec3(0.0);
    for (int index = 0; index < 4; ++index) {
        moved = haylen_waves(rest, water_grid.x, false).moved;
        rest = place - moved.xz;
    }
    return moved.y;
}

// The light that deep water gives off to every side.
vec3 underwater3d_depths() {
    vec3 sky = under_sky.rgb;
    if (under_color.w > 0.5) {
        vec4 probes = texelFetch(sampler2D(under_probes, under_probes_sampler), ivec2(0), 0);
        sky = sky * probes.a + probes.rgb;
    }
    return under_color.rgb * (sky + under_suns.rgb);
}

vec4 haylen_post(HaylenPost p) {
    vec2 pixel = p.uv * haylen_post_view_size.xy;
    vec3 lens = underwater3d_world(pixel, under_place.y);
    vec3 ahead = underwater3d_world(pixel, under_place.y + 1.0) - lens;
    float stretch = length(ahead);
    vec3 ray = ahead / stretch;

    float surface = under_place.x;
    float sunk = 1.0;
    if (under_place.z > 0.5) {
        surface += underwater3d_height(lens.xz);
        float deep = surface - lens.y;
        sunk = clamp(deep / max(fwidth(deep), 1e-6) + 0.5, 0.0, 1.0);
    }

    // A ray that climbs leaves the water at its surface, and one that meets nothing runs on until the water hides everything.
    float depth = max(surface - lens.y, 0.0);
    float crossed = haylen_post_surface(p.uv) ? max(haylen_post_distance(p.uv) - under_place.y, 0.0) * stretch : 1e5;
    if (ray.y > 1e-5) {
        crossed = min(crossed, depth / ray.y);
    }

    // The light fades on its way down to each point of the ray and again on its way to the eye, so along a ray that climbs the second loss makes up for a part of the first.
    vec3 extinction = under_extinction.rgb;
    vec3 scattered = vec3(0.0);
    vec3 lost = vec3(1.0);
    haylen_media_step(scattered, lost, underwater3d_depths() * extinction * exp(-extinction * depth), extinction * (1.0 - ray.y), crossed);
    vec3 through = exp(-extinction * crossed);

    bool compressed = haylen_post_view_info.w > 0.5;
    vec3 light = compressed ? haylen_expand_light(p.color.rgb) : p.color.rgb;
    light = light * through + scattered * haylen_post_view_info.y;
    light = compressed ? light / (1.0 + light) : light;
    float covered = 1.0 - dot(through, vec3(1.0 / 3.0));
    return mix(p.color, vec4(light, mix(p.color.a, 1.0, covered)), sunk);
}

@include_block haylen_post3d_main
@end

@program underwater3d haylen_post3d_vs underwater3d_fs
