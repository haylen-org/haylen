// The surface of a terrain on the surface contract of `haylen/3d/surface3d.glsl`: up to 16 paint layers, whose weights a texture array over the whole terrain holds, four layers in the channels of each of its layers, and whose colors with their heights and normals two texture arrays hold, one layer of the arrays for each paint layer. Layers blend by their heights where they meet, so stones show through sand before the sand covers them, steep slopes take their textures along the three axes of the world, so cliffs show no stretched texels, far ground takes larger tiles, so the repeats fade with the distance, and stochastic tiling hides the repeats of every tile.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The viewers of the frame in the world, each with 1 in its fourth number and 0 for none.
layout(binding=1) uniform terrain3d_viewers {
    vec4 terrain_viewers[4];
};

// A chunk moves into the shape of the next coarser level before that level takes its place, by the distance of each vertex from the nearest viewer of the frame, so every pass of every view draws the same ground. The second texture coordinates hold the rise of the vertex to the coarser surface and the normal there as two whole numbers of 12 bits. The custom data of the instance holds its edges that meet a coarser chunk plus 16 times those that meet a finer one, its side in meters, 0 for a mesh that is no chunk of a terrain, and the distances where the travel starts and ends.
void haylen_vertex(inout HaylenVertex v) {
#ifdef HAYLEN_UV
    float side = v.custom_data.y;
    if (side <= 0.0) {
        return;
    }

    float nearest = 1e30;
    for (int index = 0; index < 4; ++index) {
        vec4 viewer = terrain_viewers[index];
        if (viewer.w > 0.5) {
            nearest = min(nearest, distance(viewer.xyz, v.world_position));
        }
    }
    float share = clamp((nearest - v.custom_data.z) / (v.custom_data.w - v.custom_data.z), 0.0, 1.0);

    // An edge takes the shape of the coarser one of the two chunks that share it, at the smallest x, the largest x, the smallest z and the largest z.
    int edges = int(v.custom_data.x + 0.5);
    vec4 gaps = vec4(v.object_position.x, side - v.object_position.x, v.object_position.z, side - v.object_position.z);
    for (int edge = 0; edge < 4; ++edge) {
        if (gaps[edge] < side * 1e-4) {
            share = ((edges >> edge) & 1) != 0 ? 1.0 : (((edges >> (edge + 4)) & 1) != 0 ? 0.0 : share);
        }
    }

    v.world_position.y += v.uv1.x * share;
#ifdef HAYLEN_NORMAL
    // A normal with a height of 1 holds the slopes of the ground, which blend along a triangle as they do along the parts that a finer level cuts it into, so the light stays the same too.
    float row = floor(v.uv1.y / 4096.0);
    vec2 level = vec2(row, v.uv1.y - row * 4096.0) / 4095.0 * 2.0 - 1.0;
    vec2 coarser = level / sqrt(max(1.0 - dot(level, level), 1e-6));
    vec2 slopes = mix(v.world_normal.xz / max(v.world_normal.y, 1e-3), coarser, share);
    v.world_normal = vec3(slopes.x, 1.0, slopes.y);
#endif
#endif
}
@end

@block surface_fragment
// The material of the terrain: the area that the weights cover, the corner of the smallest x and z with 1 over the size on each axis, the place of the first sample of the terrain, the settings: the count of the paint layers of the terrain, the share that weighs the height of a layer against its weight and tells how far under the highest layer another one still shows, and the cosines of the slopes where the projections along the axes start and finish, the distance: where the far tiles start and finish in meters along the camera, how many times larger the far tiles are, and the cell of the stochastic tiling in meters, 0 without it, the textures, whose first number is 1 when the colors of the layers hold sRGB values that the sampler does not decode, and for each layer the size of its tile in meters, its roughness, its metallic share and the strength of its normal texture.
layout(binding=6) uniform terrain3d_material {
    vec4 terrain_area;
    vec4 terrain_place;
    vec4 terrain_settings;
    vec4 terrain_distance;
    vec4 terrain_textures;
    vec4 terrain_layers[16];
};

// The weights of the paint layers, four in the channels of each layer of the array, the color of each layer with its height in the alpha channel, and the normal of each layer in the space of its tangents.
layout(binding=0) uniform texture2DArray terrain_weights;
layout(binding=0) uniform sampler terrain_weights_sampler;
layout(binding=1) uniform texture2DArray terrain_colors;
layout(binding=1) uniform sampler terrain_colors_sampler;
layout(binding=2) uniform texture2DArray terrain_normals;
layout(binding=2) uniform sampler terrain_normals_sampler;

// The least weight of a layer that shows, just above one step of a byte, and the most layers that one point blends.
const float kTerrainLeastWeight = 0.004;
const int kTerrainBlended = 8;

// A sample of a layer: its color with its height, and its normal in the world.
struct TerrainSample {
    vec4 color;
    vec3 normal;
};

// The places that every layer reads at a scale of its own, in meters, with the slopes of each projection across the pixel, which every lookup takes through `textureGrad`, since a lookup of a layer runs only where the layer shows.
struct TerrainLookup {
    HaylenStochasticGrid ground;
    HaylenTriplanar sides;
    vec2 x_slope_x;
    vec2 x_slope_y;
    vec2 z_slope_x;
    vec2 z_slope_y;
    float steep;
    bool stochastic;
};

// The color of a layer in linear light with its height as the texture holds it. Every sample decodes before the lookups blend, since only linear light blends into the light between two colors.
vec4 terrain_color(vec2 uv, vec2 slope_x, vec2 slope_y, float layer) {
    vec4 texel = textureGrad(sampler2DArray(terrain_colors, terrain_colors_sampler), vec3(uv, layer), slope_x, slope_y);
    return terrain_textures.x > 0.5 ? vec4(haylen_decode_srgb(texel.rgb), texel.a) : texel;
}

vec3 terrain_normal(vec2 uv, vec2 slope_x, vec2 slope_y, float layer, float strength) {
    vec3 normal = textureGrad(sampler2DArray(terrain_normals, terrain_normals_sampler), vec3(uv, layer), slope_x, slope_y).rgb * 2.0 - 1.0;
    return vec3(normal.xy * strength, normal.z);
}

// A layer seen from above, through stochastic tiling where the material asks for it.
TerrainSample terrain_ground(TerrainLookup lookup, int layer, float scale, vec3 surface_normal) {
    float index = float(layer);
    float strength = terrain_layers[layer].w;
    TerrainSample result;
    vec3 flat_normal;
    if (lookup.stochastic) {
        HaylenStochastic tile = haylen_stochastic_at(lookup.ground, scale);
        vec4 first = terrain_color(tile.first, tile.slope_x, tile.slope_y, index);
        vec4 second = terrain_color(tile.second, tile.slope_x, tile.slope_y, index);
        vec4 third = terrain_color(tile.third, tile.slope_x, tile.slope_y, index);
        result.color = haylen_stochastic_blend(tile, first, second, third);
        vec3 first_normal = terrain_normal(tile.first, tile.slope_x, tile.slope_y, index, strength);
        vec3 second_normal = terrain_normal(tile.second, tile.slope_x, tile.slope_y, index, strength);
        vec3 third_normal = terrain_normal(tile.third, tile.slope_x, tile.slope_y, index, strength);
        flat_normal = first_normal * tile.weights.x + second_normal * tile.weights.y + third_normal * tile.weights.z;
    } else {
        vec2 uv = lookup.ground.point * scale;
        vec2 slope_x = lookup.ground.slope_x * scale;
        vec2 slope_y = lookup.ground.slope_y * scale;
        result.color = terrain_color(uv, slope_x, slope_y, index);
        flat_normal = terrain_normal(uv, slope_x, slope_y, index, strength);
    }

    HaylenTriplanar above = lookup.sides;
    above.weights = vec3(0.0, 1.0, 0.0);
    result.normal = haylen_triplanar_normal(above, surface_normal, vec3(0.0, 0.0, 1.0), flat_normal, vec3(0.0, 0.0, 1.0));
    return result;
}

// A layer projected along the three axes of the world, for steep slopes.
TerrainSample terrain_sides(TerrainLookup lookup, int layer, float scale, vec3 surface_normal) {
    float index = float(layer);
    float strength = terrain_layers[layer].w;
    vec2 ground_x = lookup.ground.slope_x * scale;
    vec2 ground_y = lookup.ground.slope_y * scale;
    vec4 x = terrain_color(lookup.sides.x * scale, lookup.x_slope_x * scale, lookup.x_slope_y * scale, index);
    vec4 y = terrain_color(lookup.sides.y * scale, ground_x, ground_y, index);
    vec4 z = terrain_color(lookup.sides.z * scale, lookup.z_slope_x * scale, lookup.z_slope_y * scale, index);
    vec3 x_normal = terrain_normal(lookup.sides.x * scale, lookup.x_slope_x * scale, lookup.x_slope_y * scale, index, strength);
    vec3 y_normal = terrain_normal(lookup.sides.y * scale, ground_x, ground_y, index, strength);
    vec3 z_normal = terrain_normal(lookup.sides.z * scale, lookup.z_slope_x * scale, lookup.z_slope_y * scale, index, strength);
    TerrainSample result;
    result.color = haylen_triplanar_blend(lookup.sides, x, y, z);
    result.normal = haylen_triplanar_normal(lookup.sides, surface_normal, x_normal, y_normal, z_normal);
    return result;
}

// A layer at one scale, from above on gentle slopes, along the axes on steep ones and both between.
TerrainSample terrain_layer(TerrainLookup lookup, int layer, float scale, vec3 surface_normal) {
    if (lookup.steep <= 0.0) {
        return terrain_ground(lookup, layer, scale, surface_normal);
    }

    TerrainSample sides = terrain_sides(lookup, layer, scale, surface_normal);
    if (lookup.steep >= 1.0) {
        return sides;
    }

    TerrainSample ground = terrain_ground(lookup, layer, scale, surface_normal);
    TerrainSample result;
    result.color = mix(ground.color, sides.color, lookup.steep);
    result.normal = normalize(mix(ground.normal, sides.normal, lookup.steep));
    return result;
}

// Whether a layer is one of the strongest that a point blends, where the first of two equal weights counts as the stronger one.
bool terrain_leads(vec4 weights[4], int count, int layer) {
    float weight = weights[layer >> 2][layer & 3];
    int stronger = 0;
    for (int other = 0; other < count; ++other) {
        float rival = weights[other >> 2][other & 3];
        stronger += rival > weight || (rival == weight && other < layer) ? 1 : 0;
    }
    return stronger < kTerrainBlended;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec2 area = (f.world_position.xz - terrain_area.xy) * terrain_area.zw;
    int count = clamp(int(terrain_settings.x + 0.5), 1, 16);
    vec4 weights[4];
    int present = 0;
    for (int group = 0; group < 4; ++group) {
        weights[group] = vec4(0.0);
        if (group * 4 < count) {
            weights[group] = textureLod(sampler2DArray(terrain_weights, terrain_weights_sampler), vec3(area, float(group)), 0.0);
            present += int(dot(step(vec4(kTerrainLeastWeight), weights[group]), vec4(1.0)));
        }
    }

    // The layers tile over the ground, in the meters that the meshes of the chunks hold and above the base of the terrain, so they keep their place on it when the terrain moves, such as with the origin of a large world.
    vec3 ground = vec3(f.uv.x, f.world_position.y - terrain_place.y, f.uv.y);

    // Every lookup of the layers shares the slopes of its coordinates in meters, so a layer that shows in only part of a pixel block samples the same mip level as its neighbors.
    TerrainLookup lookup;
    lookup.stochastic = terrain_distance.w > 0.0;
    lookup.ground = haylen_stochastic_grid(ground.xz, vec2(0.0), max(terrain_distance.w, 1e-3), vec2(0.0));
    lookup.sides = haylen_triplanar(ground, f.face_normal, 1.0, 4.0);
    lookup.ground.slope_x *= haylen_texture_scale();
    lookup.ground.slope_y *= haylen_texture_scale();
    lookup.x_slope_x = dFdx(lookup.sides.x) * haylen_texture_scale();
    lookup.x_slope_y = dFdy(lookup.sides.x) * haylen_texture_scale();
    lookup.z_slope_x = dFdx(lookup.sides.z) * haylen_texture_scale();
    lookup.z_slope_y = dFdy(lookup.sides.z) * haylen_texture_scale();
    lookup.steep = 1.0 - smoothstep(terrain_settings.w, terrain_settings.z, abs(f.face_normal.y));
    float far = smoothstep(terrain_distance.x, terrain_distance.y, f.view_depth);

    // Each layer that shows takes its weight raised by its height, and the layers that reach within the blend depth of the highest one share the point, so the higher material shows through where layers meet. The samples hold only the layers that show, so a surface of many layers costs a point what the layers there cost.
    TerrainSample samples[kTerrainBlended];
    vec2 surfaces[kTerrainBlended];
    float raised[kTerrainBlended];
    float highest = -1.0;
    int shown = 0;
    for (int layer = 0; layer < count; ++layer) {
        float weight = weights[layer >> 2][layer & 3];
        if (weight >= kTerrainLeastWeight && (present <= kTerrainBlended || terrain_leads(weights, count, layer))) {
            float scale = 1.0 / max(terrain_layers[layer].x, 1e-3);
            TerrainSample near_sample;
            TerrainSample far_sample;
            if (far < 1.0) {
                near_sample = terrain_layer(lookup, layer, scale, f.face_normal);
            }
            if (far > 0.0) {
                far_sample = terrain_layer(lookup, layer, scale / max(terrain_distance.z, 1.0), f.face_normal);
            }
            if (far <= 0.0) {
                samples[shown] = near_sample;
            } else if (far >= 1.0) {
                samples[shown] = far_sample;
            } else {
                samples[shown].color = mix(near_sample.color, far_sample.color, far);
                samples[shown].normal = normalize(mix(near_sample.normal, far_sample.normal, far));
            }

            surfaces[shown] = terrain_layers[layer].yz;
            raised[shown] = weight + samples[shown].color.a * terrain_settings.y;
            highest = max(highest, raised[shown]);
            ++shown;
        }
    }

    vec3 color = vec3(0.0);
    vec3 normal = vec3(0.0);
    vec2 surface = vec2(0.0);
    float total = 0.0;
    for (int index = 0; index < shown; ++index) {
        float share = max(raised[index] - highest + max(terrain_settings.y, 1e-3), 0.0);
        color += samples[index].color.rgb * share;
        normal += samples[index].normal * share;
        surface += surfaces[index] * share;
        total += share;
    }

    if (total <= 0.0) {
        return;
    }

    s.base_color = color / total;
    s.normal = normalize(normal);
    s.roughness = surface.x / total;
    s.metallic = surface.y / total;
}
@end

// A terrain is lit, with the normals and the texture coordinates of the meshes of its tiles, and takes shadows with the soft filters of their lights, the light of the screen, the G-buffer, the mask of outlines, the shadow maps with the moments of the variance filters and logarithmic depth. A terrain in the views of two eyes that a pass of two views draws at once takes every variant of the views, of the G-buffer of their depth prepass, of the mask of their outlines and of the casters of their planar shadows again with `stereo`.
@variants surface3d (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [mask] [logdepth] [worldeffects]
@variants surface3d (lit) (normal) (uv) (shadows) [pcss] [moments] [occlusion] [mask] [logdepth] (lampshadows)
@variants surface3d (gbuffer) (normal) (uv) [motion] [mask] [logdepth]
@variants surface3d (caster) (uv) [mask] [depthmoments]
@variants surface3d (outline) (normal) (uv) [mask] [logdepth]
@variants surface3d (stereo) (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [mask] [logdepth] [worldeffects]
@variants surface3d (stereo) (lit) (normal) (uv) (shadows) [pcss] [moments] [occlusion] [mask] [logdepth] (lampshadows)
@variants surface3d (stereo) (gbuffer) (normal) (uv) [motion] [mask] [logdepth]
@variants surface3d (stereo) (caster) (uv) [mask]
@variants surface3d (stereo) (outline) (normal) (uv) [mask] [logdepth]
