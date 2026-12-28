// The sky around the islands: a gradient, a sun with a wide ring, stars at night, banks of heaped clouds on the horizon and a sea of clouds far below.
@include haylen/3d/sky3d.glsl
@include library/noise.glsl

@block sky_fragment
@include_block isles_noise

// The colors in linear light. The direction points toward the sun, and its alpha says how many stars show.
layout(binding=2) uniform isles_sky {
    vec4 sky_zenith;
    vec4 sky_horizon;
    vec4 sky_clouds;
    vec4 sky_shade;
    vec4 sky_sun;
    vec4 sky_direction;
};

float sky_stars(vec3 direction, float time) {
    vec2 point = direction.xz / (1.0 + direction.y) * 26.0;
    vec2 cell = floor(point);
    float seed = noise_hash(cell + 19.0);
    vec2 offset = fract(point) - vec2(0.3) - 0.4 * vec2(noise_hash(cell + 3.0), noise_hash(cell + 11.0));
    float size = 0.05 + 0.06 * fract(seed * 17.0);
    float edge = max(fwidth(point.y), 0.01);
    return step(0.70, seed) * (1.0 - smoothstep(size, size + edge, length(offset))) * (0.75 + 0.25 * sin(time * 1.3 + seed * 40.0));
}

// How high a bank of clouds stands in a direction around the horizon, from round heaps of two sizes. It reads the direction on a circle, so the bank closes without a seam.
float sky_heaps(vec2 around, float seed) {
    float wide = isles_noise(around * 2.2 + seed) * 0.55 + 0.45;
    float big = 1.0 - abs(isles_noise(around * 5.5 + seed * 1.7));
    float small = 1.0 - abs(isles_noise(around * 14.0 + seed * 2.3));
    return wide * (0.55 + 0.45 * big * big) + 0.16 * small * small * wide;
}

vec3 sky_bank(vec3 color, vec3 direction, vec2 around, float base, float tall, float seed, float far) {
    float top = base + tall * sky_heaps(around, seed);
    float edge = fwidth(direction.y - top) + 0.0015;
    float inside = smoothstep(edge, -edge, direction.y - top);
    float depth = (top - direction.y) / tall;
    float folds = isles_noise(vec2(around.x * 9.0 + around.y * 9.0, direction.y * 26.0) + seed) * 0.16;
    vec3 cloud = mix(sky_clouds.rgb, sky_shade.rgb, smoothstep(0.02, 0.85, depth + folds));
    return mix(color, mix(cloud, sky_horizon.rgb, far), inside);
}

vec3 haylen_sky(HaylenSky s) {
    vec3 direction = s.direction;
    float height = max(direction.y, 0.0);
    vec3 color = mix(sky_horizon.rgb, sky_zenith.rgb, pow(height, 0.55));
    color += vec3(1.3, 1.35, 1.5) * sky_stars(direction, s.time) * smoothstep(0.12, 0.35, direction.y) * sky_direction.a;

    float toward = dot(direction, sky_direction.xyz);
    color += sky_sun.rgb * (pow(max(toward, 0.0), 220.0) * 0.55 + pow(max(toward, 0.0), 14.0) * 0.20);
    if (!s.lights) {
        color = mix(color, sky_sun.rgb * 2.4, 1.0 - smoothstep(0.050, 0.054, acos(clamp(toward, -1.0, 1.0))));
    }

    vec2 around = normalize(direction.xz + vec2(1e-6));
    color = sky_bank(color, direction, around, -0.03, 0.13, 3.0, 0.45);
    color = sky_bank(color, direction, around, -0.12, 0.15, 11.0, 0.12);

    // The sea of clouds begins under the last bank: lit rolls over a soft shade, which flatten into the light of the horizon far away.
    float below = max(-direction.y, 0.0);
    vec2 layer = direction.xz / max(below, 0.05) * 1.6;
    float rolls = (1.0 - abs(isles_noise(layer * 0.7 + s.time * 0.006))) * 0.65 + (1.0 - abs(isles_noise(layer * 1.7 + 7.0))) * 0.35;
    vec3 sea = mix(sky_shade.rgb, sky_clouds.rgb, 0.35 + 0.65 * smoothstep(0.45, 0.95, rolls));
    sea = mix(mix(sky_horizon.rgb, sky_clouds.rgb, 0.5), sea, smoothstep(0.08, 0.45, below));
    return mix(color, sea, smoothstep(0.05, 0.16, below));
}
@end
