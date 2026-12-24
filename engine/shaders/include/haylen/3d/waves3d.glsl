// How the waves of the water of 3D move its surface, which the water surface shader draws and the shader of a view under water follows, so the line where the water meets the lens lies on the waves that show.

// The motion of the water at a place at rest. A program declares the numbers and the images that `Water3D` keeps under the names of `water3d.glsl` first, `water_count`, `water_waves`, `water_pushers`, `water_detail`, `water_cascades`, `water_layers`, `water_wake`, `water_displacement` and `water_wake_heights`, and then pastes this block into any of its stages.
@block haylen_waves3d
// How far the water moved from its place at rest in meters, the slope of the long waves and of what pushes the water along `x` and `z`, how much the crests lift the normal, how sharp the crests are for the foam, and how much a pusher stirs the water into foam.
struct HaylenWaves {
    vec3 moved;
    vec2 slope;
    float lift;
    float crest;
    float stirred;
};

// The short waves at a place at rest on cells of the size, whose mip level leaves out the waves that the cells are too large to follow, as the long ones fade.
vec3 haylen_waves_displacement(vec2 rest, float cell, bool previous) {
    float layer = previous ? water_layers.y : water_layers.x;
    vec3 moved = vec3(0.0);
    for (int index = 0; index < 3; ++index) {
        vec4 cascade = water_cascades[index];
        vec3 place = vec3(rest * cascade.x + cascade.yz, layer + float(index));
        float level = log2(max(cell * 2.0 * cascade.w, 1.0));
        moved += textureLod(sampler2DArray(water_displacement, water_displacement_sampler), place, level).xyz;
    }
    return moved;
}

// The waves at a place at rest, on cells of the size in meters, now or in the frame before.
HaylenWaves haylen_waves(vec2 rest, float cell, bool previous) {
    vec3 moved = vec3(0.0);
    vec2 slope = vec2(0.0);
    float lift = 0.0;
    float crest = 0.0;
    int count = clamp(int(water_count.x + 0.5), 0, 16);
    float time = previous ? water_count.z : water_count.y;
    for (int index = 0; index < count; ++index) {
        vec4 wave = water_waves[index * 2];
        vec4 shape = water_waves[index * 2 + 1];
        float angle = wave.z * dot(wave.xy, rest) - wave.w * time + shape.z;
        float sine = sin(angle);
        float cosine = cos(angle);

        // A grid follows a wave only with more than two cells along its length, so a wave fades out where the cells grow past a quarter of its length and is gone where they reach half of it, and a sea on cells that grow with the distance draws no false lines where its waves are finer than its cells.
        float shown = 1.0 - smoothstep(0.25, 0.5, cell * wave.z / 6.2831853);
        moved += shown * vec3(wave.x * shape.y * cosine, shape.x * sine, wave.y * shape.y * cosine);
        slope += shown * wave.xy * wave.z * shape.x * cosine;
        lift += shown * shape.w * sine;

        // A crest leans the way its wave runs, so its sharpness falls at once in front of it and slowly behind it, where its foam trails.
        crest += shown * shape.w * sin(angle + 0.45 * (1.0 - sine));
    }

    // What pushes the water, such as a boat or a person who wades through it, sinks it under its middle and lifts it in a ring around it, where it foams.
    float stirred = 0.0;
    for (int index = 0; index < 8; ++index) {
        vec4 pusher = water_pushers[index];
        if (pusher.z > 0.0) {
            vec2 away = (rest - pusher.xy) / pusher.z;
            float reach = length(away);
            float sunk = exp(-2.0 * reach * reach);
            float past = (reach - 1.4) * 3.0;
            float ring = exp(-past * past);
            moved.y += pusher.w * (0.5 * ring - sunk);
            slope += away / max(reach, 1e-4) * pusher.w * (4.0 * reach * sunk - 3.0 * past * ring) / pusher.z;
            stirred = max(stirred, ring * clamp(pusher.w * 10.0, 0.0, 1.0));
        }
    }

    if (water_detail.x > 0.0) {
        moved += haylen_waves_displacement(rest, cell, previous);
    }

    // The wake runs on from its last step by its speed, so it moves in every frame, and it fades as the waves do where the cells grow past the waves that a square of its size holds.
    if (water_wake[1].w > 0.0) {
        vec2 at = rest * water_wake[0].x + water_wake[0].yz;
        vec2 inside = step(vec2(0.0), at) * step(at, vec2(1.0));
        vec2 wake = textureLod(sampler2D(water_wake_heights, water_wake_heights_sampler), at, 0.0).xy * inside.x * inside.y;
        float since = previous ? water_wake[1].y : water_wake[1].x;
        moved.y += (wake.x + wake.y * since) * (1.0 - smoothstep(0.0125, 0.025, cell * water_wake[0].x));
    }
    return HaylenWaves(moved, slope, lift, crest, stirred);
}
@end
