// The night of a cold planet: stars that turn around the up axis, the disk of its moon and the curtains of an aurora, which sway and move from one color to another and back.
@include haylen/3d/sky3d.glsl

@block sky_fragment
// The colors in linear light, the radians of a second that the stars turn by, and the radians of a second that the color of the aurora moves by between its two ends.
layout(binding=2) uniform aurora_sky {
    vec4 night_color;
    vec4 first_color;
    vec4 second_color;
    float star_speed;
    float color_speed;
};

float cell_hash(vec2 cell) {
    vec3 mixed = fract(vec3(cell.xyx) * 0.1031);
    mixed += dot(mixed, mixed.yzx + 33.33);
    return fract((mixed.x + mixed.y) * mixed.z);
}

float soft_noise(vec2 point) {
    vec2 cell = floor(point);
    vec2 inner = fract(point);
    vec2 blend = inner * inner * (3.0 - 2.0 * inner);
    float low = mix(cell_hash(cell), cell_hash(cell + vec2(1.0, 0.0)), blend.x);
    float high = mix(cell_hash(cell + vec2(0.0, 1.0)), cell_hash(cell + vec2(1.0, 1.0)), blend.x);
    return mix(low, high, blend.y);
}

vec3 turned(vec3 direction, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return vec3(c * direction.x + s * direction.z, direction.y, c * direction.z - s * direction.x);
}

// A star is a round dot in some of the cells of a grid over the face of a cube that the direction meets, so no cell shrinks near the zenith.
float star_light(vec3 direction) {
    vec3 size = abs(direction);
    float longest = max(size.x, max(size.y, size.z));
    vec2 place = size.x == longest ? direction.zy / size.x : (size.y == longest ? direction.xz / size.y : direction.xy / size.z);
    float face = size.x == longest ? 0.0 : (size.y == longest ? 97.0 : 193.0);
    vec2 point = place * 26.0;
    vec2 cell = floor(point) + (dot(direction, vec3(1.0)) > 0.0 ? face : face + 411.0);
    float seed = cell_hash(cell);
    vec2 middle = vec2(0.3) + 0.4 * vec2(cell_hash(cell + 13.0), cell_hash(cell + 29.0));
    float radius = 0.035 + 0.045 * cell_hash(cell + 47.0);
    return step(0.78, seed) * (1.0 - smoothstep(radius * 0.5, radius, length(fract(point) - middle)));
}

// The curtains stand on a wavy line around the horizon, dense at their lower edge and fading upward, over rays that sway, and the folds between them dim without going dark, so a view toward any side holds the aurora.
float curtain_light(vec3 direction, float time) {
    vec2 around = direction.xz / max(length(direction.xz), 0.001);
    float foot = -0.06 + 0.18 * soft_noise(around * 3.0 + vec2(time * 0.05, 4.0));
    float height = direction.y - foot;
    float rays = 0.45 + 0.55 * soft_noise(around * 14.0 + vec2(time * 0.12, time * 0.07));
    float folds = 0.3 + 0.7 * smoothstep(0.25, 0.75, soft_noise(around * 3.0 + vec2(9.0, time * 0.04)));
    return smoothstep(0.0, 0.05, height) * exp(-max(height, 0.0) * 6.0) * rays * folds;
}

vec3 haylen_sky(HaylenSky s) {
    vec3 light = night_color.rgb * (0.35 + 0.65 * exp(-3.0 * max(s.direction.y, 0.0)));
    vec3 color = mix(first_color.rgb, second_color.rgb, 0.5 - 0.5 * cos(s.time * color_speed));
    light += color * curtain_light(s.direction, s.time);

    // The world has the light of the moon already, so its disk shows in the background alone, and the stars are too small for the cube to hold them.
    if (!s.lights) {
        light += vec3(0.9, 0.95, 1.1) * star_light(turned(s.direction, -star_speed * s.time)) * smoothstep(0.0, 0.2, s.direction.y);
        float edge = s.moon_radius * 0.06;
        float disk = smoothstep(cos(s.moon_radius + edge), cos(s.moon_radius), dot(s.direction, s.moon_direction));
        light = mix(light, s.moon_light * 3.0, dot(s.moon_light, vec3(1.0)) > 0.0 ? disk : 0.0);
    }
    return light;
}

// The stars hold the sharpest detail of this sky, so they answer for its motion.
vec3 haylen_sky_before(HaylenSky s, float time) {
    return turned(s.direction, star_speed * (time - s.time));
}
@end

@variants sky3d (motion) [stereo]
