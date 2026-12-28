// An island: turf with a path on its top, a fringe of grass that hangs over the rim, and the layers of soil and stone under it. A picture over the whole course says how far each point lies from the edge of the path, so an island needs no triangles for it, and the second texture coordinate of the mesh how deep a point lies under the top.
@include haylen/3d/surface3d.glsl
@include library/noise.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
@include_block isles_noise

layout(binding=6) uniform ground_look {
    vec4 color_grass;
    vec4 color_lush;
    vec4 color_path;
    vec4 color_edge;
    vec4 color_soil;
    vec4 color_clay;
    vec4 color_stone;
    // The roughness of the top, and the meters of the darkest and the brightest tone of the picture.
    vec4 ground_feel;
    // The corner of the picture in the world and its size.
    vec4 path_area;
};

layout(binding=0) uniform texture2D path_picture;
layout(binding=0) uniform sampler path_picture_sampler;

// The widths of the edges come from the caller, since a pixel paints either the top or the side and a branch takes no slopes of its own.
vec3 paint_top(vec2 point, float beside, float soft) {
    float patches = isles_noise(point * 0.42) * 0.65 + isles_noise(point * 1.3 + 9.0) * 0.35;
    float edge = soft + 0.01;
    vec3 grass = mix(color_grass.rgb, color_lush.rgb, smoothstep(0.10 - edge, 0.10 + edge, patches));

    // The mown strip beside the path is lighter, and small tongues of grass reach over the sand.
    float wander = isles_noise(point * 2.6 + 30.0) * 0.10 + isles_noise(point * 6.0) * 0.05;
    float side = beside + wander;
    grass = mix(grass, color_grass.rgb * 1.10, smoothstep(0.42 + soft, 0.42 - soft, side));

    vec3 path = color_path.rgb * (1.0 + 0.05 * step(0.35, isles_noise(point * 1.1 + 70.0)));
    float pebble = isles_noise(point * 4.2 + 5.0);
    path = mix(path, color_edge.rgb, 0.55 * smoothstep(0.72, 0.76, pebble));
    path = mix(path, color_edge.rgb, smoothstep(-0.16 - soft, -0.16 + soft, side));
    return mix(path, grass, smoothstep(-soft, soft, side));
}

vec3 paint_side(vec3 point, float under, float soft) {
    float around = atan(point.z, point.x) * 3.0 + point.x * 0.35 + point.z * 0.35;
    float wander = isles_noise(vec2(around * 1.1, 3.0)) * 0.6 + isles_noise(vec2(around * 3.1, 9.0)) * 0.4;

    // Tongues of turf hang over the soil and throw a line of shade on it.
    float tongue = 0.62 + 0.30 * abs(sin(around * 2.6 + wander)) + 0.12 * wander;
    vec3 turf = mix(color_grass.rgb, color_lush.rgb, smoothstep(0.15, 0.6, under));

    float stones = isles_noise(vec2(around * 2.0, point.y * 2.4));
    vec3 soil = color_soil.rgb * (1.0 + 0.16 * smoothstep(0.55, 0.6, stones));
    vec3 clay = color_clay.rgb * (0.95 + 0.08 * smoothstep(-0.05, 0.05, isles_noise(vec2(around * 0.8, point.y * 5.0))));
    vec3 stone = color_stone.rgb * (0.86 + 0.10 * floor(1.5 + 1.5 * isles_noise(vec2(around * 0.9 + point.y * 0.35, point.y * 0.9))));

    float first = 1.75 + 0.35 * wander;
    float second = 3.0 + 0.6 * wander;
    vec3 color = mix(soil, clay, smoothstep(first - soft, first + soft, under));
    color = mix(color, stone, smoothstep(second - soft, second + soft, under));
    color *= mix(0.72, 1.0, smoothstep(tongue, tongue + 0.28, under));
    return mix(turf, color, smoothstep(tongue - soft, tongue + soft, under));
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 point = f.world_position + haylen_world_start();
    float under = f.uv.y;
    float beside = mix(ground_feel.y, ground_feel.z, texture(sampler2D(path_picture, path_picture_sampler), (point.xz - path_area.xy) / path_area.zw).r);
    float beside_soft = fwidth(beside) + 0.015;
    float under_soft = fwidth(under) + 0.02;
    float over_rim = smoothstep(0.10, 0.22, under);

    vec3 color = vec3(0.0);
    if (over_rim < 1.0) {
        color = paint_top(point.xz, beside, beside_soft);
    }
    if (over_rim > 0.0) {
        color = mix(color, paint_side(point, under, under_soft), over_rim);
    }
    s.base_color = color;
    s.roughness = mix(ground_feel.x, 0.92, over_rim);
}
@end

@variants surface3d (lit) (normal) (uv) [shadows] [occlusion] [worldeffects]
@variants surface3d (gbuffer) (normal) (uv) [motion]
@variants surface3d (caster) (uv)
