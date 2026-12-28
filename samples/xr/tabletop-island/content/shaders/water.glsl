// The water of the island: a sheet over the ground whose depth the simulation gives, clear at its edges and deep blue in the open, with foam at the shores and streaks along the streams, and the glassy cut of the sea around the block.
@include haylen/3d/surface3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block island_spline
@include_block island_ground
@include_block island_water

layout(binding=7) uniform water_shape {
    // The radius of the block, the share of the step that passed and how far the swell moves the open sea up and down.
    vec4 block_water;
};

float swell(vec2 point, float time) {
    return sin(point.x * 26.0 + time * 1.1) * 0.5 + sin(point.y * 21.0 - time * 0.9 + point.x * 9.0) * 0.5;
}

void haylen_vertex(inout HaylenVertex v) {
    vec2 point = v.object_position.xz;
    IslandPlace place = island_place(point);
    vec3 ground = island_ground_at(place);
    vec3 water = island_water_at(place, block_water.y);
    float open_sea = smoothstep(0.004, 0.02, -ground.x);
    float wave = swell(point, v.time) * block_water.z * open_sea;
    float surface = ground.x + max(water.x, 0.0) + wave;
    vec3 normal = normalize(vec3(-ground.y - water.y, 1.0, -ground.z - water.z));
    if (v.uv.x > 0.5) {
        v.world_position.y += mix(min(ground.x, surface) - 0.004, surface, v.uv.y);
        normal = vec3(normalize(point).x, 0.0, normalize(point).y);
    } else {
        v.world_position.y += surface;
    }
    v.world_normal = normal;
    v.custom0 = vec4(water.x, ground.x, v.uv.x, open_sea);
    v.custom1 = vec4(ground.yz + water.yz, surface, 0.0);
}
@end

@block surface_fragment
@include_block island_noise

layout(binding=6) uniform water_look {
    vec4 color_shallow;
    vec4 color_deep;
    vec4 color_foam;
    // The strength of the ripples, how clear the water is, the light of its foam and the roughness.
    vec4 water_feel;
};

// Streaks of foam that slide down the slope, in two layers that take turns so they never stretch.
float stream_streaks(vec2 point, vec2 slope, float time) {
    float steepness = length(slope);
    vec2 way = -slope / max(steepness, 1e-4);
    float streaks = 0.0;
    for (int layer = 0; layer < 2; ++layer) {
        float phase = fract(time * 0.7 + 0.5 * float(layer));
        vec2 moved = point - way * phase * 0.05;
        float pattern = island_noise(vec2(dot(moved, vec2(-way.y, way.x)) * 260.0, dot(moved, way) * 70.0) + float(layer) * 17.0);
        streaks += smoothstep(0.15, 0.5, pattern) * (1.0 - abs(phase * 2.0 - 1.0));
    }
    return streaks * smoothstep(0.12, 0.4, steepness);
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 point = f.world_position;
    float depth = f.custom0.x;
    float open_sea = f.custom0.w;
    float deep = 1.0 - exp(-max(depth, 0.0) / water_feel.y);
    vec3 color = mix(color_shallow.rgb, color_deep.rgb, deep);
    float steep = smoothstep(0.10, 0.35, length(f.custom1.xy)) * (1.0 - open_sea);
    float alpha = mix(mix(0.34, 0.62, steep), 0.80, deep) * smoothstep(0.00025, 0.0008, depth);

    if (f.custom0.z > 0.5) {
        // The cut shows the sea as a block of colored glass, deeper toward the bed, with a bright line at its surface.
        float under = f.custom1.z - point.y;
        color = mix(mix(color_shallow.rgb, color_deep.rgb, 0.45), color_deep.rgb, smoothstep(0.0, 0.035, under));
        color = mix(color, color_foam.rgb, 0.55 * (1.0 - smoothstep(0.0008, 0.0016, under)));
        alpha = mix(0.66, 0.88, smoothstep(0.0, 0.04, under)) * smoothstep(0.0003, 0.0012, depth);
        s.normal = f.face_normal;
    } else {
        // Two rings of foam breathe in and out along the shore, and the streams carry streaks.
        float breath = sin(f.time * 0.8 + island_noise(point.xz * 9.0) * 3.0);
        float edge = depth + island_noise(point.xz * 95.0 + f.time * 0.15) * 0.0009;
        float shore = 1.0 - smoothstep(0.0009, 0.0014, abs(edge - 0.0024 - breath * 0.0009));
        shore = max(shore, 1.0 - smoothstep(0.0009, 0.0015, edge));
        float foam = shore * smoothstep(-0.012, -0.0005, f.custom0.y) * (1.0 - smoothstep(0.0, 0.004, f.custom0.y));
        foam = max(foam, stream_streaks(point.xz, f.custom1.xy, f.time) * smoothstep(0.0008, 0.002, depth) * (1.0 - open_sea));
        color = mix(color, color_foam.rgb, foam * color_foam.a);
        alpha = max(alpha, foam * 0.9 * smoothstep(0.0003, 0.0007, depth));

        vec2 drift = vec2(f.time * 0.35, f.time * 0.22);
        vec2 ripple = vec2(island_noise(point.xz * 70.0 + drift), island_noise(point.xz * 70.0 - drift.yx + 31.0));
        s.normal = normalize(f.face_normal + vec3(ripple.x, 0.0, ripple.y) * water_feel.x * (0.3 + 0.7 * open_sea));
    }
    s.base_color = color;
    s.alpha = alpha;
    s.roughness = water_feel.w;
}
@end

@variants surface3d (lit) (normal) (uv) [shadows] [worldeffects]
@variants surface3d (stereo) (lit) (normal) (uv) [shadows] [worldeffects]
