// The block of land: its top follows the heights of the simulation and shows sand, grass, rock and snow by the soil of each point, and its cut shows the layers under the grass. The mesh marks its cut with 1 in the first texture coordinate, whose second one runs from the bottom of the cut to the ground.
@include haylen/3d/surface3d.glsl
@include library/fields.glsl

@block surface_vertex
@include_block island_spline
@include_block island_ground
@include_block island_soil

layout(binding=7) uniform ground_shape {
    // The radius of the block, the radius of its rounded lip and the height of the bottom of its cut.
    vec4 block_shape;
};

void haylen_vertex(inout HaylenVertex v) {
    vec2 point = v.object_position.xz;
    IslandPlace place = island_place(point);
    vec3 ground = island_ground_at(place);
    float lip = block_shape.y;
    vec3 normal;
    float height;
    if (v.uv.x > 0.5) {
        height = mix(block_shape.z, ground.x - lip, v.uv.y);
        normal = vec3(normalize(point).x, 0.0, normalize(point).y);
    } else {
        // The rim bends over into the cut along a quarter of a circle.
        float over = clamp((length(point) - (block_shape.x - lip)) / lip, 0.0, 1.0);
        height = ground.x - lip * (1.0 - sqrt(max(1.0 - over * over, 0.0)));
        normal = normalize(vec3(-ground.y, 1.0, -ground.z));
        vec2 out_way = normalize(point + vec2(1e-6));
        normal = normalize(mix(normal, vec3(out_way.x, 0.0, out_way.y), over * over));
    }
    v.world_position.y += height;
    v.world_normal = normal;
    v.custom0 = vec4(ground.x, length(ground.yz), height, v.uv.x);
    v.custom1 = vec4(island_soil_at(place), 0.0);
}
@end

@block surface_fragment
@include_block island_noise

layout(binding=6) uniform ground_look {
    vec4 color_sand;
    vec4 color_wet_sand;
    vec4 color_dry;
    vec4 color_grass;
    vec4 color_lush;
    vec4 color_rock;
    vec4 color_snow;
    vec4 color_soil;
    vec4 color_clay;
    vec4 color_stone;
    // What deep water leaves of the light on its bed, and the bed of a pond.
    vec4 color_depths;
    vec4 color_bed;
};

// The layers of the cut by their depth under the ground, each with an edge that wanders around the block.
vec3 ground_layers(vec3 point, float under, float green, float snow, float height) {
    float around = atan(point.z, point.x) * 0.4;
    float wander = island_noise(vec2(around * 22.0, 3.0)) * 0.6 + island_noise(vec2(around * 57.0, 9.0)) * 0.4;
    float drip = max(0.0, island_noise(vec2(around * 130.0, 1.0))) * 0.5 + 0.5;
    vec3 turf = height < 0.004 ? color_sand.rgb : mix(mix(color_sand.rgb, color_grass.rgb, smoothstep(0.35, 0.5, green)), color_snow.rgb, smoothstep(0.4, 0.6, snow));
    float turf_depth = height < 0.004 ? 0.008 + 0.002 * wander : 0.0055 + 0.004 * drip;
    vec3 color = color_stone.rgb;
    float pebble = island_noise(vec2(around * 90.0, point.y * 190.0));
    color *= 0.94 + 0.10 * step(0.35, pebble);
    color = mix(color_clay.rgb * (0.96 + 0.06 * step(0.2, island_noise(vec2(around * 30.0, point.y * 260.0)))), color, step(0.047 + 0.006 * wander, under));
    vec3 soil = color_soil.rgb * (1.0 + 0.22 * step(0.55, island_noise(vec2(around * 110.0, point.y * 230.0 + 40.0))));
    color = mix(soil, color, step(0.024 + 0.004 * wander, under));
    return mix(turf, color, step(turf_depth, under));
}

vec3 ground_top(vec3 point, float height, float slope, vec3 soil) {
    float patches = island_noise(point.xz * 34.0) * 0.6 + island_noise(point.xz * 81.0) * 0.4;
    float green = soil.x + patches * 0.16;
    float wet = soil.y;

    // Under the sea and at its edge lies sand, darker where the waves wet it, and dry land over it turns to straw.
    vec3 color = mix(color_wet_sand.rgb, color_sand.rgb, smoothstep(0.0005, 0.0035, height + patches * 0.0008));
    color = mix(color, color_dry.rgb, smoothstep(0.009, 0.012, height + patches * 0.004) * step(0.0, height));
    color = mix(color, color * color_depths.rgb, smoothstep(-0.002, -0.032, height));
    color = mix(color, color_bed.rgb, smoothstep(0.93, 0.99, wet) * smoothstep(0.0, 0.004, height));
    vec3 grass = mix(color_grass.rgb, color_lush.rgb, smoothstep(0.02, 0.10, patches * 0.5 + wet - 0.72));
    color = mix(color, grass, smoothstep(0.36, 0.42, green));

    // Rock shows where the ground is too steep for soil, in flat steps of tone.
    float steep = smoothstep(0.74, 0.80, slope + patches * 0.08) * smoothstep(0.014, 0.024, height);
    vec3 rock = color_rock.rgb * (0.90 + 0.14 * floor(2.5 + 1.5 * island_noise(vec2(point.x * 60.0 + point.z * 25.0, point.y * 160.0))) / 2.0);
    color = mix(color, rock, steep);
    return mix(color, color_snow.rgb, smoothstep(0.44, 0.52, soil.z + patches * 0.12 - steep * 0.25));
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 point = f.world_position;
    float height = f.custom0.x;
    vec3 soil = f.custom1.xyz;
    vec3 top = ground_top(point, height, f.custom0.y, soil);
    float under = height - point.y;
    float on_cut = max(f.custom0.w, smoothstep(0.0015, 0.0025, under));
    s.base_color = mix(top, ground_layers(point, under, soil.x, soil.z, height), on_cut);
    s.roughness = mix(0.92, 0.55, smoothstep(0.85, 1.0, soil.y) * (1.0 - on_cut) * step(0.0, height));
}
@end

@variants surface3d (lit) (normal) (uv) [shadows] [worldeffects]
@variants surface3d (caster) (uv)
@variants surface3d (stereo) (lit) (normal) (uv) [shadows] [worldeffects]
@variants surface3d (stereo) (caster) (uv)
