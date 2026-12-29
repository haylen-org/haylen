// The light of the surfaces of 3D, which `haylen/3d/surface3d.glsl` pastes into the fragment stage of every surface shader with `@include_block haylen_lighting3d`: the lights block of a view with its clusters, the shadows of its lights, the light of its screen and the copy of its light behind transmissive surfaces, and the metallic and roughness model of glTF that reflects them. It reads the header of the lights and the depth image of the view that `haylen_view_lights3d` of `haylen/3d/draw3d.glsl` declares, which the stage pastes before it. A surface shader reaches it through its hook alone, which fills a `HaylenSurface`.
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/probegrid3d.glsl

// The clusters of the lights and the decals of a view, whose words `haylen_lighting3d` describes, for a stage that holds the lights block of the view of `haylen_view_lights3d`: the words of the clusters, the cluster of a pixel and the entries of its list. A device without storage buffers reads them from the data image of the lights.
@block haylen_cluster_words3d
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=1) readonly buffer haylen_cluster_words {
    uint haylen_clusters[];
};

uint haylen_cluster_word(int word) {
    return haylen_clusters[word];
}
#else
@sample_type haylen_light_data unfilterable_float
layout(binding=6) uniform texture2D haylen_light_data;
@sampler_type haylen_light_sampler nonfiltering
layout(binding=6) uniform sampler haylen_light_sampler;

uint haylen_cluster_word(int word) {
    int texel = word / 2;
    vec4 halves = texelFetch(sampler2D(haylen_light_data, haylen_light_sampler), ivec2(texel % 1024, 29 + texel / 1024), 0);
    vec2 pair = (word % 2) == 0 ? halves.xy : halves.zw;
    return uint(pair.x + 0.5) | (uint(pair.y + 0.5) << 16u);
}
#endif

// The cluster of a pixel at the depth, by its tile across the image, counted from the top, and its slice of depth, or -1 past the far distance of the clusters, where no light with a position reaches.
int haylen_cluster_at(vec2 pixel, float depth) {
    if (depth >= haylen_cluster_slices.z) {
        return -1;
    }

    int column = min(int(pixel.x / haylen_cluster_tiles.x), 15);
    int row = min(int(pixel.y / haylen_cluster_tiles.y), 8);
    int slice = depth <= haylen_cluster_slices.x ? 0 : clamp(int(floor(log(depth / haylen_cluster_slices.x) * haylen_cluster_slices.y)), 0, 23);
    return (slice * 9 + row) * 16 + column;
}

// The place of a light or a decal of the lights of the view that the list of a cluster holds, which follows the 6912 words of the table, which match `kTableWords` of the clusters, with each place in a half of a word, the lower half first.
int haylen_cluster_entry(int place) {
    uint word = haylen_cluster_word(6912 + place / 2);
    return int(((place % 2) == 0 ? word : word >> 16u) & 65535u);
}

// Where the entries of a list from a value on start. The boxes of a cluster, at most 256 decals, 32 reflection probes and 16 grids of light probes, end its list in that order, so the search runs from its end.
int haylen_find_entry(int first, int count, int least) {
    int start = count;
    for (int index = 0; index < 304; ++index) {
        if (start <= 0 || haylen_cluster_entry(first + start - 1) < least) {
            break;
        }

        --start;
    }
    return start;
}
@end

// The same for a fragment stage, with the cluster of the fragment that it shades.
@block haylen_clusters3d
@include_block haylen_cluster_words3d
// The cluster of the fragment at the depth along the camera.
int haylen_find_cluster(float depth) {
#ifdef HAYLEN_STEREO
    // Both eyes of a pass of two views read the clusters of the group camera that spans them, at the pixel of its image where the point lands.
    return haylen_cluster_at(vec2(haylen_stereo_cluster_x, haylen_stereo_cluster_y) / haylen_stereo_cluster_w, depth);
#else
    return haylen_cluster_at(gl_FragCoord.xy, depth);
#endif
}
@end

// The light of the grids of light probes around a point, for a stage that holds `haylen_clusters3d`, the records of the lights through `haylen_light`, the layers of the light and `haylen_layers_reach`, which tells whether the layers of a light reach what the stage lights.
@block haylen_light_grids3d
@include_block haylen_probe_octahedron3d
@include_block haylen_probe_harmonics3d

// A point in the box of a reflection probe or of a grid of light probes, held at its faces, in meters from its middle along its axes, with the share of the light that the box gives there: whole inside the box, shrinking to 0 over the blend distance outside its faces. The record holds the three rows that take a point of the world into the box and the half of its size with 1 over its blend distance.
vec4 haylen_place_box(int record, vec3 p) {
    vec4 point = vec4(p, 1.0);
    vec3 inside = vec3(dot(haylen_light(record, 0), point), dot(haylen_light(record, 1), point), dot(haylen_light(record, 2), point));
    vec4 box = haylen_light(record, 3);
    vec3 held = clamp(inside, -box.xyz, box.xyz);
    return vec4(held, max(1.0 - distance(inside, held) * box.w, 0.0));
}

// Where the first texel of the probes of one height of a grid lies, at a place between the probes of that height. The probes of a height fill a rectangle of the x axis across and the z axis down for each of their texels, side by side, and the heights stand over each other in columns of so many.
vec2 haylen_grid_place(vec4 corner, vec3 counts, float height, vec2 cell) {
    float column = floor((height + 0.5) / corner.z);
    float row = height - column * corner.z;
    return corner.xy + vec2(column * 7.0 * counts.x, row * counts.z) + cell + 0.5;
}

#ifdef HAYLEN_STORAGE_BUFFERS
@include_block haylen_probe_sight3d

// The weight of a probe of a grid that follows its world for a point, whose place counts in meters along the axes of the grid from its first probe: its share by the distance along each axis, by what the probe sees toward the point and by the side of the surface that it stands on. The maps of what the probes see lie side by side, ten texels on a side with a border of one, from a corner in a page, so many to a row.
float haylen_weigh_probe(vec4 maps, vec3 counts, vec3 cell, vec3 probe, vec3 place, vec3 normal) {
    vec3 near = clamp(1.0 - abs(place / cell - probe), 0.0, 1.0);
    vec3 way = place - probe * cell;
    float number = (probe.y * counts.z + probe.z) * counts.x + probe.x;
    float row = floor((number + 0.5) / maps.z);
    vec2 texel = maps.xy + vec2(number - row * maps.z, row) * 10.0 + 1.0 + haylen_probe_place(way) * 8.0;
    vec2 size = vec2(textureSize(sampler2DArray(haylen_light_layers, haylen_linear_sampler), 0).xy);
    vec2 seen = textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3(texel / size, maps.w), 0.0).rg;
    return near.x * near.y * near.z * haylen_probe_sight(seen, length(way) / haylen_probe_reach(cell)) * haylen_probe_facing(way, normal);
}

// The light of the eight probes around a point, each by its weight. One lookup blends the two probes of a row along the x axis.
void haylen_read_seen_probes(vec4 corner, vec4 maps, vec3 counts, vec3 cell, vec3 place, vec3 normal, out vec4 held[7]) {
    for (int index = 0; index < 7; ++index) {
        held[index] = vec4(0.0);
    }

    vec2 texel = 1.0 / vec2(textureSize(sampler2DArray(haylen_light_layers, haylen_linear_sampler), 0).xy);
    vec3 first = clamp(floor(place / cell), vec3(0.0), counts - 2.0);
    for (int row = 0; row < 4; ++row) {
        vec3 probe = first + vec3(0.0, float(row / 2), float(row % 2));
        float left = haylen_weigh_probe(maps, counts, cell, probe, place, normal);
        float right = haylen_weigh_probe(maps, counts, cell, probe + vec3(1.0, 0.0, 0.0), place, normal);
        float weight = left + right;
        vec2 start = haylen_grid_place(corner, counts, probe.y, probe.xz + vec2(right / max(weight, 1e-12), 0.0));
        for (int index = 0; index < 7; ++index) {
            vec2 across = vec2(float(index) * counts.x, 0.0);
            held[index] += textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3((start + across) * texel, corner.w), 0.0) * weight;
        }
    }
}
#endif

// The light of one grid of light probes for a surface that faces a direction and for one that faces away from it, as illuminance, with the share of the grid as the result. The records of a grid take the places of two lights: its box, the corner of its light in a page in texels with the heights in a column and its layer, the counts of its probes with the distance along the normal of a surface at which it reads the light, its intensity with 1 for a level of a grid of several, which fades over its last cells, and its layers, and for a grid that follows its world the corner of the maps of what its probes see with the maps of a row and their layer, whose count is 0 for any other grid. Seven texels hold a probe, as `haylen_probe_harmonics3d` describes, so a lookup blends four probes and a probe inside a wall counts for nothing. A grid without counts captures its first light and gives none.
float haylen_read_grid(int record, vec3 p, vec3 surface_normal, vec3 n, out vec3 front, out vec3 back) {
    front = vec3(0.0);
    back = vec3(0.0);
    vec4 settings = haylen_light(record + 1, 2);
    if (!haylen_layers_reach(settings.zw)) {
        return 0.0;
    }

    vec4 placed = haylen_place_box(record, p);
    float share = placed.w;
    vec4 counts = haylen_light(record + 1, 1);
#ifdef HAYLEN_STORAGE_BUFFERS
    if (settings.y > 0.5) {
        vec3 half_size = haylen_light(record, 3).xyz;
        vec3 edge = (half_size - abs(placed.xyz)) * (counts.xyz - 1.0) / (2.0 * half_size);
        share = min(share, min(edge.x, min(edge.y, edge.z)));
    }
#endif
    if (share <= 0.0 || counts.x < 0.5) {
        return share;
    }

    vec4 corner = haylen_light(record + 1, 0);
    vec3 size = haylen_light(record, 3).xyz;
    vec3 cell = clamp(haylen_place_box(record, p + surface_normal * counts.w).xyz / size * 0.5 + 0.5, 0.0, 1.0) * (counts.xyz - 1.0);
    vec4 held[7];
    float least = 0.001;
#ifdef HAYLEN_STORAGE_BUFFERS
    vec4 maps = haylen_light(record + 1, 3);
    if (maps.z > 0.5) {
        vec3 side = 2.0 * size / (counts.xyz - 1.0);
        vec3 facing = vec3(dot(haylen_light(record, 0).xyz, surface_normal), dot(haylen_light(record, 1).xyz, surface_normal), dot(haylen_light(record, 2).xyz, surface_normal));
        haylen_read_seen_probes(corner, maps, counts.xyz, side, cell * side, facing, held);
        least = 1e-6;
    } else
#endif
    {
        float height = min(floor(cell.y), counts.y - 2.0);
        vec2 texel = 1.0 / vec2(textureSize(sampler2DArray(haylen_light_layers, haylen_linear_sampler), 0).xy);
        vec2 lower = haylen_grid_place(corner, counts.xyz, height, cell.xz) * texel;
        vec2 upper = haylen_grid_place(corner, counts.xyz, height + 1.0, cell.xz) * texel;
        for (int index = 0; index < 7; ++index) {
            vec2 across = vec2(float(index) * counts.x * texel.x, 0.0);
            vec4 under = textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3(lower + across, corner.w), 0.0);
            vec4 over = textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3(upper + across, corner.w), 0.0);
            held[index] = mix(under, over, cell.y - height);
        }
    }

    float weight = held[6].a;
    if (weight < least) {
        return 0.0;
    }

    vec3 m = vec3(dot(haylen_light(record, 0).xyz, n), dot(haylen_light(record, 1).xyz, n), dot(haylen_light(record, 2).xyz, n));
    haylen_probe_light(held, m, front, back);
    front *= settings.x / weight;
    back *= settings.x / weight;
    return share;
}

// The light of the grids of light probes of a cluster at a point, as the illuminance of a surface that faces a direction and of one that faces away from it, with the share that they leave to the other light around the point as the result. Each grid takes its share of what those before it left, in the order of their priority. A point in the air has no normal and hands a zero vector for it, and one that light reaches from every side alike hands a zero vector for the direction too, for the mean of the illuminance over every direction.
float haylen_grid_light(int cluster, vec3 p, vec3 surface_normal, vec3 n, out vec3 front, out vec3 back) {
    front = vec3(0.0);
    back = vec3(0.0);
    float left = 1.0;
    if (haylen_screen_light.z < 0.5 || cluster < 0) {
        return left;
    }

    int decals = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
    int probes = decals + int(haylen_screen_light.y + 0.5);
    int grids = probes + int(haylen_environment.w + 0.5);
    int first = int(haylen_cluster_word(cluster * 2));
    int count = int(haylen_cluster_word(cluster * 2 + 1));
    int start = haylen_find_entry(first, count, grids);
    for (int index = 0; index < 16; ++index) {
        if (start + index >= count || left < 0.004) {
            break;
        }

        // The records of the boxes follow those of the lights, two for each box.
        int box = haylen_cluster_entry(first + start + index) - decals;
        vec3 found_front;
        vec3 found_back;
        float share = haylen_read_grid(decals + box * 2, p, surface_normal, n, found_front, found_back);
        front += found_front * (share * left);
        back += found_back * (share * left);
        left *= 1.0 - share;
    }
    return left;
}
@end

// The records of the lights, the decals and the profiles of a view, for a stage that holds the header of the lights of the view and, on a device without storage buffers, the data image of `haylen_cluster_words3d`.
@block haylen_light_records3d
// The lights of the view, at most 2048, which match `RenderSettings3D::kMaxLights`, the most that the light budget of the renderer takes, four vectors each: its position and range, the direction its light travels and its type plus 8 times the place of the record of its details, its linear color times its intensity with the intensity of its shadows, and the cosine of the outer angle of a spot with the scale of its fade, the first tile of its shadows plus 1 and the channel of the occlusion image that holds its contact shadows plus 4 times the radius of its source in whole millimeters, or for a directional light half of the angle between the middle and the edge of its source in the first number, or the linear ground color of a hemisphere times its intensity, or for a point light with a profile the place of its profile plus 1 and its packed width axis before its shadows. The profiles of the point lights, at most 8, which match `RenderWorld3D::kMaxLightProfiles`, lie before the records of the lights, 256 vectors each: the shares of the peak intensity of a light along 64 vertical angles from its direction to its back, each a row of 16 horizontal angles around a whole turn from its width axis, four to a vector. The decals of the view, at most 256, which match `RenderWorld3D::kMaxViewDecals`, follow the records of its lights, eight vectors each, which `haylen_apply_decal` describes, then its reflection probes and its grids of light probes, eight vectors each too, which `haylen_read_probe` and `haylen_read_grid` describe, and the details of the lights that have any follow them, four vectors each, whose first holds the specular share of the light and the lower and upper 16 of its layers. The clusters of the lights with a position and of those boxes lie in words of 32 bits: two for each cluster, the first of its entries in the list and their count, and after them the list, the place of each light in 16 bits, two to a word, with each box past the lights: the decals in the order that they lie over each other, and then the reflection probes and the grids in the order that they give their light. The linearly transformed cosines of the reflection of GGX that rectangle and disk lights read lie in two layers of 64 by 64 cells across the roughness and down the square root of 1 minus the cosine of the view: the inverse matrix by its entries at the corners in the first layer, and the share of light that the reflection keeps, the share that Fresnel adds at a grazing view and the middle entry of the matrix in the second. A device with storage buffers reads the three from storage buffers, and the others read them from one data image of floats 1024 texels wide, so the lights of a surface take one texture unit: the cells in its first 8 rows, which match `kLtcRows` of the renderer, the vectors of the profiles one to a texel in the next 2 rows, which match `kProfileRows`, the vectors of the lights and of the decals one to a texel in the next 18 rows, which match `kLightRows`, and the words under them, two to a texel as their lower and upper halves of 16 bits.
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=0) readonly buffer haylen_light_records {
    vec4 haylen_lights[];
};

vec4 haylen_profile_vector(int vector) {
    return haylen_lights[vector];
}

vec4 haylen_light(int index, int part) {
    return haylen_lights[2048 + index * 4 + part];
}
#else
vec4 haylen_profile_vector(int vector) {
    return texelFetch(sampler2D(haylen_light_data, haylen_light_sampler), ivec2(vector % 1024, 8 + vector / 1024), 0);
}

vec4 haylen_light(int index, int part) {
    int texel = index * 4 + part;
    return texelFetch(sampler2D(haylen_light_data, haylen_light_sampler), ivec2(texel % 1024, 10 + texel / 1024), 0);
}
#endif

vec4 haylen_light_position(int index) {
    return haylen_light(index, 0);
}

vec4 haylen_light_direction(int index) {
    return haylen_light(index, 1);
}

vec4 haylen_light_color(int index) {
    return haylen_light(index, 2);
}

vec4 haylen_light_extra(int index) {
    return haylen_light(index, 3);
}

// The type of a light by the last number of its direction: 0 for a directional light, 1 for a point, 2 for a spot, 3 for an ambient, 4 for a hemisphere, 5 for a rectangle and 6 for a disk light.
int haylen_light_type(vec4 direction) {
    return int(direction.w + 0.5) % 8;
}

// The details of a light by the last number of its direction: its specular share, the lower 16 of its layers plus 65536 times the channel of the shadow mask that holds its baked shadows, counted from 1, the upper 16 of its layers and the layer of its cookie counted from 1 plus 512 times what the fog scatters of its light in steps of 1 over 256, which a light without a record of them leaves at 1, at every layer and at 0.
vec4 haylen_light_details(vec4 direction) {
    int record = int(direction.w + 0.5) / 8;
    return record > 0 ? haylen_light(record, 0) : vec4(1.0, 65535.0, 65535.0, 0.0);
}
@end

// The cells of the linearly transformed cosines, which `haylen_light_records3d` describes, for a stage that holds that block.
@block haylen_ltc_cells3d
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=3) readonly buffer haylen_ltc_cells {
    vec4 haylen_ltc[];
};

vec4 haylen_ltc_cell(int cell) {
    return haylen_ltc[cell];
}
#else
vec4 haylen_ltc_cell(int cell) {
    return texelFetch(sampler2D(haylen_light_data, haylen_light_sampler), ivec2(cell % 1024, cell / 1024), 0);
}
#endif
@end

// The share of the light of a point light that its profile sends along a direction, for a stage with `haylen_light_records3d`.
@block haylen_light_profiles3d
// The share of the peak intensity of one sample of a profile, at a row of its vertical angles and a column of its horizontal angles.
float haylen_profile_sample(int profile, int row, int column) {
    int place = row * 16 + column;
    vec4 four = haylen_profile_vector(profile * 256 + place / 4);
    return dot(four, vec4(equal(ivec4(place % 4), ivec4(0, 1, 2, 3))));
}

// The width axis of a light with a profile, which its record packs into one number as two whole numbers of 12 bits of the octahedral encoding of the axis.
vec3 haylen_profile_width(float packed_width) {
    float high = floor(packed_width / 4096.0);
    vec2 place = vec2(high, packed_width - high * 4096.0) * (2.0 / 4095.0) - 1.0;
    vec3 axis = vec3(place, 1.0 - abs(place.x) - abs(place.y));
    float fold = max(-axis.z, 0.0);
    axis.xy += vec2(axis.x >= 0.0 ? -fold : fold, axis.y >= 0.0 ? -fold : fold);
    return normalize(axis);
}

// The share of the peak intensity that a point light with a profile sends along a direction away from it, by the vertical angle from its direction and the horizontal angle around its direction from its width axis toward the cross product of its direction and its width axis, blended between the four nearest samples as `LightProfile3D::sample` blends them.
float haylen_light_profile(int profile, vec3 away, vec3 axis, float packed_width) {
    vec3 width = haylen_profile_width(packed_width);
    vec3 side = cross(axis, width);
    float row = acos(clamp(dot(away, axis), -1.0, 1.0)) * (63.0 / 3.14159265);
    float column = fract(atan(dot(away, side), dot(away, width)) * (1.0 / 6.28318531)) * 16.0;
    int top = min(int(row), 62);
    int left = min(int(column), 15);
    int right = (left + 1) % 16;
    float upper = mix(haylen_profile_sample(profile, top, left), haylen_profile_sample(profile, top, right), column - float(left));
    float lower = mix(haylen_profile_sample(profile, top + 1, left), haylen_profile_sample(profile, top + 1, right), column - float(left));
    return mix(upper, lower, row - float(top));
}
@end

// The atlas of the shadows of a view with the numbers of its tiles.
@block haylen_shadow_atlas3d
// The shadows of the view, at most 132 tiles of the shadow atlas, four cascades of the sun and 128 tiles of spot and point lights, which match `kMaxTiles` of the shadow planner of the renderer: the direction the camera looks along with the count of the cascades of the sun, the far distance of each cascade, the distance where the shadows of the sun end with the scale of their fade and of the blend between cascades, the size of a texel of the atlas with 1 when depth is reversed and the number of the texels of the atlas along a texel of the transmittance map, and for each tile the matrix from the world to its place in the atlas and its depth, the size in meters of one of its texels, at one meter from the light for a perspective tile, with 1 over the range of a spot or point light, or 0 for a cascade, and the biases of the light, the rectangle that keeps its lookups inside it, and its filter: 0 for the percentage-closer filter or 1 for the percentage-closer soft shadows, each with the size of the source of the light, or 2 or 3 for the variance or exponential variance filter with the share of light that it cuts, and the two numbers that turn a depth of the tile into a distance from the light.
layout(binding=4) uniform haylen_surface_shadows {
    vec4 haylen_shadow_forward;
    vec4 haylen_shadow_splits;
    vec4 haylen_shadow_fade;
    vec4 haylen_shadow_atlas_texel;
    mat4 haylen_shadow_matrices[132];
    vec4 haylen_shadow_tiles[132];
    vec4 haylen_shadow_rects[132];
    vec4 haylen_shadow_filters[132];
};

@sample_type haylen_shadow_atlas depth
layout(binding=5) uniform texture2D haylen_shadow_atlas;
layout(binding=5) uniform samplerShadow haylen_shadow_sampler;
@end

// The place of a point of the world in the tile of a light and the tint of the transparent casters there, for a stage that declares `haylen_light_layers` and `haylen_linear_sampler` before it, after `haylen_shadow_atlas3d`.
@block haylen_shadow_places3d
// The number that the mode of the filter of a tile adds when its transparent casters fill its part of the transmittance map, which matches `kTransmittanceMode` of the shadow planner of the renderer.
const float kHaylenTransmittanceMode = 4.0;

// The light that the transparent casters of a tile let through to a point, at its place in the atlas and its depth there with the slope of its plane: four texels of the transmittance map around the place, each tinting where the point lies farther from the light than the nearest caster of the texel by more than the plane of the point climbs across a texel of the map, blended by their nearness, so the edge of a tinted shadow fades over a texel of the map and a transparent surface never tints itself.
vec3 haylen_shadow_tint(vec2 place, float depth, vec2 slope) {
    vec2 texel = haylen_shadow_atlas_texel.xy * haylen_shadow_atlas_texel.w;
    vec2 texels = place / texel - 0.5;
    vec2 base = floor(texels);
    vec2 share = texels - base;
    float climb = dot(abs(slope), texel);
    bool reversed = haylen_shadow_atlas_texel.z > 0.5;
    vec3 tint = vec3(0.0);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 2; ++x) {
            vec4 stored = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), ivec3(ivec2(base) + ivec2(x, y), 0), 0);
            float behind = reversed ? stored.a - depth : depth - stored.a;
            float weight = (x == 0 ? 1.0 - share.x : share.x) * (y == 0 ? 1.0 - share.y : share.y);
            tint += (behind > climb ? stored.rgb : vec3(1.0)) * weight;
        }
    }
    return tint;
}

// The tile of a point light that holds a point, by the way from the point to the light: the light keeps the six faces of its cube in turn, and the point lies in the face of the axis along which it lies farthest from the light.
int haylen_shadow_face(vec3 to_light) {
    vec3 away = abs(to_light);
    return away.x >= away.y && away.x >= away.z ? (to_light.x < 0.0 ? 0 : 1) : (away.y >= away.z ? (to_light.y < 0.0 ? 2 : 3) : (to_light.z < 0.0 ? 4 : 5));
}

// The place of a point of the world in the atlas, with its depth.
vec3 haylen_project_shadow(int tile, vec3 point) {
    vec4 clip = haylen_shadow_matrices[tile] * vec4(point, 1.0);
    return clip.xyz / clip.w;
}
@end

// The cascades of the sun, for a stage with `haylen_shadow_atlas3d`.
@block haylen_sun_cascade3d
// The cascade of the sun that holds a distance along the camera, or the last one past the far end of the others.
int haylen_sun_cascade(float depth) {
    int cascades = int(haylen_shadow_forward.w + 0.5);
    int cascade = cascades - 1;
    for (int index = 0; index < 4; ++index) {
        if (index < cascades && depth < haylen_shadow_splits[index]) {
            cascade = index;
            break;
        }
    }
    return cascade;
}
@end

// The place of a point on the picture of a cookie, for a stage that defines `kHaylenPi`.
@block haylen_cookie_place3d
// The place on the picture of a cookie that a point in the space of the cookie sees the light through: the tile of a directional light, the cone of a spot light, and for a point light the turn around its direction with the angle from the opposite of its direction.
vec2 haylen_cookie_place(int type, vec3 point) {
    if (type == 0) {
        return point.xy + 0.5;
    }
    if (type == 2) {
        return point.xy / max(point.z, 0.0001) + 0.5;
    }
    float height = clamp(point.z / max(length(point), 0.0001), -1.0, 1.0);
    return vec2(atan(point.y, point.x) / (2.0 * kHaylenPi) + 0.5, 1.0 - acos(height) / kHaylenPi);
}

// The light that reaches a point through the linear color of a cookie, by the type of the light and the last row of its cookie. The picture of a sun over water holds the share of its light that the waves gather, which shows from the height in the first number down, is sharpest at the depth whose reciprocal is the third one and blurs again below it, and whose range the second number brings back. The picture of a layer of clouds has a fourth number, the share of the picture that shows, which comes in from the top of the clouds, the height in the first number, down over the meters whose reciprocal is the third one, so what stands in clouds with a body takes a part of it, and stays down to the ground. Every other cookie is the light as it is.
vec3 haylen_cookie_caustics(vec3 color, int type, vec4 row, vec3 point) {
    if (type != 0 || row.z <= 0.0) {
        return color;
    }
    float depth = max(row.x - point.y, 0.0) * row.z;
    float shows = row.w > 0.0 ? min(depth, 1.0) * row.w : 2.0 * depth / (1.0 + depth * depth);
    return 1.0 + (color * row.y - 1.0) * shows;
}
@end

@block haylen_lighting3d
@include_block haylen_brdf3d
// A lit surface with extensions reads the layers over its model, while the simple models of `HAYLEN_SIMPLE` leave them out.
#if defined(HAYLEN_LIT) && defined(HAYLEN_EXTENSIONS) && !defined(HAYLEN_SIMPLE)
#define HAYLEN_LAYERS
#endif
#ifdef HAYLEN_LIT
@include_block haylen_clusters3d

@include_block haylen_light_records3d
@include_block haylen_ltc_cells3d

// Whether a light or a decal of the layers reaches an instance of the layers, which each come as the lower and the upper 16 of their bits.
bool haylen_layers_reach(vec2 layers) {
    uvec2 shared_layers = uvec2(layers + 0.5) & uvec2(haylen_draw_receiver.xy + 0.5);
    return (shared_layers.x | shared_layers.y) != 0u;
}

// Whether the shadows of the lights fall on the instance.
bool haylen_receives_shadows() {
    return haylen_draw_receiver.w > 0.5;
}

#ifdef HAYLEN_BAKED_SHADOWS
// The share of its light that each of up to four lights keeps at the point past its baked shadows, which the surface writes before its light.
vec4 haylen_shadow_mask = vec4(1.0);

// The share of a light that its baked shadows leave at the point, from the record of its details, or 1 for a light without them.
float haylen_masked_share(vec4 details) {
    int channel = int(details.y + 0.5) / 65536;
    if (channel == 0 || !haylen_receives_shadows()) {
        return 1.0;
    }
    return dot(haylen_shadow_mask, vec4(equal(ivec4(channel), ivec4(1, 2, 3, 4))));
}
#endif

@include_block haylen_light_profiles3d

// A layer of the table of the linearly transformed cosines between its cells, blended from the four nearest, at a place that runs from 0 to 63 along both sides of the table.
vec4 haylen_ltc_lookup(int layer, vec2 place) {
    vec2 corner = min(floor(place), vec2(62.0));
    vec2 share = place - corner;
    int first = layer * 4096 + int(corner.y) * 64 + int(corner.x);
    vec4 top = mix(haylen_ltc_cell(first), haylen_ltc_cell(first + 1), share.x);
    vec4 bottom = mix(haylen_ltc_cell(first + 64), haylen_ltc_cell(first + 65), share.x);
    return mix(top, bottom, share.y);
}
#endif
#if defined(HAYLEN_LIT) || defined(HAYLEN_DISPLAY)
// The sampler that blends the four nearest texels and the two nearest mip levels, which the moments of the shadows and the reflection cube of the environment read through, since the vertex stage of a skinned or morphed mesh takes the slot of another sampler.
layout(binding=9) uniform sampler haylen_linear_sampler;

// The reflection cube of the environment of the view: the light of its sky filtered by the reflection of GGX at a roughness that runs from 0 at its first mip level to 1 at its last, whose count of levels less 1 the second number of `haylen_environment` holds. A view without an environment binds a cube of one black texel and gives a reflection intensity of 0.
layout(binding=16) uniform textureCube haylen_environment_cube;

// The light of the sky of the environment that a direction looks along at a roughness, times the reflection intensity of the environment. The cube holds the sky without its rotation, so the direction turns back by the quaternion of `haylen_environment_turn`, the inverse of the rotation of the sky.
vec3 haylen_environment_light(vec3 direction, float roughness) {
    vec4 turn = haylen_environment_turn;
    vec3 sky_direction = direction + 2.0 * cross(turn.xyz, cross(turn.xyz, direction) + turn.w * direction);
    vec3 light = textureLod(samplerCube(haylen_environment_cube, haylen_linear_sampler), sky_direction, roughness * haylen_environment.y).rgb;
    return light * haylen_environment.x;
}
#endif
#ifdef HAYLEN_SHADOWS
@include_block haylen_shadow_atlas3d
#endif
#ifdef HAYLEN_LIT
// The layers of half floats of the light. While a frame has transparent casters, soft shadows or variance filters, the first two lie over the atlas with the same texture coordinates. The first is the transmittance map of the shadows, which the tiles whose casters include transparent surfaces fill: the share of each color of the light that those casters let through, the product of every one that a texel sees, and the depth of the nearest of them in its alpha. The second holds the moments of the depths of the tiles of the variance filters: the depth and its square, or the two warped depths and their squares of the exponential variance filter, or at the tiles of the percentage-closer soft shadows the pyramid of their depths. The layers after them hold the pages of the reflection probes and of the grids of light probes, each one at the place that its record names. One texture holds them all, since a stage reads at most 16 textures on WebGL2. Every read of them names the linear sampler, since OpenGL ES and WebGL2 count a texture once for each sampler that a stage reads it through.
layout(binding=7) uniform texture2DArray haylen_light_layers;
#endif
#if defined(HAYLEN_OCCLUSION) || defined(HAYLEN_SHADOWS)
// The sampler that reads single texels, of the images of the light of the screen and of the depths of the shadow atlas.
@sampler_type haylen_nearest_sampler nonfiltering
layout(binding=8) uniform sampler haylen_nearest_sampler;
#endif
#ifdef HAYLEN_SHADOWS
// The shadow atlas again, whose depths the search for the casters in front of a point reads one by one.
@sample_type haylen_shadow_depths depth
layout(binding=15) uniform texture2D haylen_shadow_depths;
#endif
#ifdef HAYLEN_OCCLUSION
// The occlusion image of the view, the share of the light of the sky that reaches each pixel in its red channel and the shares of the direct light of the lights with contact shadows in the others, which the effects of the view wrote at its size, and the images of the reflections and the indirect light of the view, light without exposure premultiplied by the share in their alpha that it replaces of the light of the sky, which read at each pixel through the sampler of single texels. A view whose effects write neither of them binds an image of one black texel in its place, which every pixel reads. The images of a pass of two views are arrays of a layer for each eye, which each fragment reads at the layer of its eye.
#ifdef HAYLEN_STEREO
layout(binding=8) uniform texture2DArray haylen_view_occlusion;
layout(binding=11) uniform texture2DArray haylen_view_reflections;
layout(binding=12) uniform texture2DArray haylen_view_indirect;
#define haylen_screen_texel(image, pixel) texelFetch(sampler2DArray(image, haylen_nearest_sampler), ivec3(pixel, haylen_stereo_layer), 0)
#define haylen_screen_last(image) (textureSize(sampler2DArray(image, haylen_nearest_sampler), 0).xy - 1)
#else
layout(binding=8) uniform texture2D haylen_view_occlusion;
layout(binding=11) uniform texture2D haylen_view_reflections;
layout(binding=12) uniform texture2D haylen_view_indirect;
#define haylen_screen_texel(image, pixel) texelFetch(sampler2D(image, haylen_nearest_sampler), pixel, 0)
#define haylen_screen_last(image) (textureSize(sampler2D(image, haylen_nearest_sampler), 0) - 1)
#endif
#endif
#ifdef HAYLEN_TRANSMISSION
// The copy of the light of the view that the transmissive surfaces show behind them, the light times the exposure of the view, kept compressed in a view of 8 bits, with smaller mip levels that blur it for rough surfaces, and the turn of the world into the clip space of the view and the row that gives the depth of a point along its camera, with the size of the view in pixels and the count of the mip levels of the copy in its fourth number. A pass of two views takes the turn and the row of each eye and a copy with a layer for each eye, which each fragment reads at the layer of its eye.
#ifdef HAYLEN_STEREO
layout(binding=5) uniform haylen_surface_transmission {
    mat4 haylen_transmission_eye_view_projection[2];
    vec4 haylen_transmission_eye_depth_row[2];
    vec4 haylen_transmission_pixels;
};
layout(binding=13) uniform texture2DArray haylen_view_copy;
#define haylen_transmission_view_projection haylen_transmission_eye_view_projection[haylen_stereo_layer]
#define haylen_transmission_depth_row haylen_transmission_eye_depth_row[haylen_stereo_layer]
#define haylen_view_copy_lod(place, level) textureLod(sampler2DArray(haylen_view_copy, haylen_view_copy_sampler), vec3(place, float(haylen_stereo_layer)), level)
#else
layout(binding=5) uniform haylen_surface_transmission {
    mat4 haylen_transmission_view_projection;
    vec4 haylen_transmission_depth_row;
    vec4 haylen_transmission_pixels;
};
layout(binding=13) uniform texture2D haylen_view_copy;
#define haylen_view_copy_lod(place, level) textureLod(sampler2D(haylen_view_copy, haylen_view_copy_sampler), place, level)
#endif
layout(binding=11) uniform sampler haylen_view_copy_sampler;
#endif

#ifdef HAYLEN_LIT
// The share of the change of the normal across a pixel that widens the highlight, and the most it widens it, as squared roughness.
const float kHaylenNormalVariance = 0.15;
const float kHaylenMaxWidening = 0.2;

// Widens the roughness by how much the normal turns across the pixel, from the creases of a normal texture or the curve of a mesh, so a highlight narrower than a pixel spreads over it instead of sparkling as the surface moves.
float haylen_filter_roughness(float roughness, vec3 n) {
    vec3 across = dFdx(n);
    vec3 down = dFdy(n);
    float variance = kHaylenNormalVariance * (dot(across, across) + dot(down, down));
    float alpha = roughness * roughness;
    float widened = clamp(alpha * alpha + min(2.0 * variance, kHaylenMaxWidening), 0.0, 1.0);
    return sqrt(sqrt(widened));
}

@include_block haylen_lobes3d

#ifdef HAYLEN_SHADOWS
// The share of a texel that the lookups of the shadows move along the normal of a surface edge on to the light, times the normal bias of the light.
const float kHaylenShadowOffset = 0.5;

// The steepest plane that the lookups of the shadows follow, as the tangent of its angle to the light, about 84 degrees, past which a surface takes almost no light and the depth of its plane would run away.
const float kHaylenMaxShadowSlope = 10.0;

// The steepest plane that the percentage-closer soft shadows follow, about 89.4 degrees, since their wide blocks would shadow a surface that falls faster than the plane they compare it with.
const float kHaylenMaxSoftSlope = 100.0;

// Nine lookups of the hardware comparison of depths at the one level of the atlas, which the loops of the lights may run without the slopes of a pixel, each the bilinear blend of four texels, weighted into a tent five texels wide around the point, so the edge of a shadow fades over its texels as a penumbra instead of showing them. Each lookup compares the depth that the plane of the surface has at its own place, from the depth at the point and the slope of the plane, so a surface at any angle to the light never shadows itself inside the tent.
float haylen_filter_shadow(vec2 point, float depth, vec2 slope) {
    vec2 size = 1.0 / haylen_shadow_atlas_texel.xy;
    vec2 texels = point * size;
    vec2 base = floor(texels + 0.5);
    vec2 share = texels + 0.5 - base;
    base = (base - 0.5) * haylen_shadow_atlas_texel.xy;
    vec3 weights_x = vec3(4.0 - 3.0 * share.x, 7.0, 1.0 + 3.0 * share.x);
    vec3 offsets_x = vec3((3.0 - 2.0 * share.x) / weights_x.x - 2.0, (3.0 + share.x) / 7.0, share.x / weights_x.z + 2.0);
    vec3 weights_y = vec3(4.0 - 3.0 * share.y, 7.0, 1.0 + 3.0 * share.y);
    vec3 offsets_y = vec3((3.0 - 2.0 * share.y) / weights_y.x - 2.0, (3.0 + share.y) / 7.0, share.y / weights_y.z + 2.0);
    float lit = 0.0;
    for (int y = 0; y < 3; ++y) {
        for (int x = 0; x < 3; ++x) {
            vec2 place = base + vec2(offsets_x[x], offsets_y[y]) * haylen_shadow_atlas_texel.xy;
            float plane = depth + dot(slope, place - point);
            lit += weights_x[x] * weights_y[y] * textureLod(sampler2DShadow(haylen_shadow_atlas, haylen_shadow_sampler), vec3(place, plane), 0.0);
        }
    }
    return lit / 144.0;
}

// How much the sharp edge of a shadow narrows the tent that finds it, which leaves it about 1.4 texels wide.
const float kHaylenEdgeContrast = 1.4;

// The sharp edge of a shadow, four lookups of the hardware comparison weighted into a tent four texels wide around the point, whose middle then narrows. The line where the tent holds half of the light runs straight along a slanted caster, and the narrowing keeps that line, while a single lookup follows the sides of the texels, which draws a slanted edge as a stair and a caster thinner than a texel as a row of dots.
float haylen_filter_edge(vec2 point, float depth, vec2 slope) {
    vec2 texels = point / haylen_shadow_atlas_texel.xy - 0.5;
    vec2 base = floor(texels);
    vec2 share = texels - base;
    vec2 near = (3.0 - 2.0 * share) * 0.25;
    vec2 far = 1.0 - near;
    vec4 offsets = vec4((share - 1.0) * 0.25 / near, 1.0 + share * 0.25 / far);
    vec4 weights = vec4(near, far);
    float lit = 0.0;
    for (int index = 0; index < 4; ++index) {
        ivec2 pick = ivec2((index & 1) * 2, (index >> 1) * 2 + 1);
        vec2 place = (base + 0.5 + vec2(offsets[pick.x], offsets[pick.y])) * haylen_shadow_atlas_texel.xy;
        float plane = depth + dot(slope, place - point);
        lit += weights[pick.x] * weights[pick.y] * textureLod(sampler2DShadow(haylen_shadow_atlas, haylen_shadow_sampler), vec3(place, plane), 0.0);
    }
    return clamp((lit - 0.5) * kHaylenEdgeContrast + 0.5, 0.0, 1.0);
}

@include_block haylen_shadow_places3d
// The half width of the tent of the percentage-closer filter in texels, which the penumbra of a shadow reaches as it widens away from where its caster meets it.
const float kHaylenTentReach = 2.5;

// The distance from the light of a depth of the tile: `b / (depth - a)` for the perspective of a spot or point light, and `(depth - a) / b` from the near plane of a cascade.
float haylen_shadow_distance(float depth, vec4 mode, bool perspective) {
    return perspective ? mode.w / (depth - mode.z) : (depth - mode.z) / mode.w;
}

// The half width in texels of the penumbra that a source of the size of the light casts over the distance from a caster to the point, by similar triangles: the radius of the source of a spot or point light over the distance of the caster from it, or the tangent of half the angle of the source of a directional light.
float haylen_penumbra(float receiver, float blocker, float texel, vec4 mode, bool perspective) {
    return perspective ? mode.y * (receiver - blocker) / (max(blocker, 1e-4) * texel) : (receiver - blocker) * mode.y / texel;
}

// The casters in front of a point at the four corners of a square of texels around a place of the tile: the sum of their distances from the light and their count.
vec2 haylen_find_casters(vec2 middle, float reach, vec2 point, float depth, vec2 slope, vec4 mode, vec4 rect, bool perspective) {
    float toward = haylen_shadow_atlas_texel.z > 0.5 ? 1.0 : -1.0;
    vec2 casters = vec2(0.0);
    for (int corner = 0; corner < 4; ++corner) {
        vec2 way = vec2(float(corner & 1), float(corner >> 1)) * 2.0 - 1.0;
        vec2 place = clamp(middle + way * reach * haylen_shadow_atlas_texel.xy, rect.xy, rect.zw);
        float stored = texelFetch(sampler2D(haylen_shadow_depths, haylen_nearest_sampler), ivec2(place / haylen_shadow_atlas_texel.xy), 0).r;
        if ((stored - depth - dot(slope, place - point)) * toward > 0.0) {
            casters += vec2(haylen_shadow_distance(stored, mode, perspective), 1.0);
        }
    }
    return casters;
}

// The percentage-closer filter, which hardens where a caster meets the point: a search over the reach of the tent finds the casters in front of the point, whose mean distance from the light gives the penumbra that the size of the source of the light casts, from the sharp edge at the contact to the tent away from it. A point where the sharp edge and the four outer texels of the tent agree takes all the light or none without the rest of the lookups, and a light without a size casts a sharp edge at any distance.
float haylen_filter_contact(vec2 point, float depth, vec2 slope, vec4 info, vec4 mode, vec4 rect) {
    float edge = haylen_filter_edge(point, depth, slope);
    if (mode.y <= 0.0) {
        return edge;
    }

    bool perspective = info.y > 0.0;
    vec2 casters = haylen_find_casters(point, 2.25, point, depth, slope, mode, rect, perspective);
    if ((edge >= 1.0 && casters.y < 0.5) || (edge <= 0.0 && casters.y > 3.5)) {
        return edge;
    }

    vec2 middle = floor(point / haylen_shadow_atlas_texel.xy + 0.5) * haylen_shadow_atlas_texel.xy;
    casters += haylen_find_casters(middle, 0.5, point, depth, slope, mode, rect, perspective);
    if (casters.y < 0.5) {
        return edge;
    }

    float receiver = haylen_shadow_distance(depth, mode, perspective);
    float texel = perspective ? info.x * receiver : info.x;
    float soft = smoothstep(0.5, kHaylenTentReach, haylen_penumbra(receiver, casters.x / casters.y, texel, mode, perspective));
    return soft > 0.0 ? mix(edge, haylen_filter_shadow(point, depth, slope), soft) : edge;
}

// The pyramid of the depths of a tile of the percentage-closer soft shadows, which lies at the place of the tile in the layer of the moments: the texels between the edge of a tile and the rectangle of its lookups, the share of the range of a level that blends into the level before, the blocks along the radius of the penumbra where a level starts, which keep the light behind an edge out of its umbra, the coarsest level, and the share of a distance that its half floats may miss, twice over.
const float kHaylenRectMargin = 3.5;
const float kHaylenLevelBlend = 0.15;
const float kHaylenFilterBlocks = 2.0;
const float kHaylenBlockLevels = 4.0;
const float kHaylenHalfError = 0.001;

// The distance of a depth of the tile from the light as the pyramid keeps it, a share of the farthest distance of the tile, which a depth past either end of the tile stops at. A cascade counts it back from its far end, from -1 to 0, since what takes its light lies near that end, where half floats then hold steps far smaller than a texel however far its casters stand.
float haylen_shadow_reach(float depth, vec4 info, vec4 mode) {
    float inside = clamp(depth, 0.0, 1.0);
    return info.y > 0.0 ? min(mode.w * info.y / (inside - mode.z), 1.0) : abs(inside - mode.z) - 1.0;
}

// The width of the penumbra in texels that a caster at a distance of the pyramid throws on a receiver at a distance in meters.
float haylen_reach_penumbra(float receiver, float reach, float texel, vec4 info, vec4 mode) {
    bool perspective = info.y > 0.0;
    float blocker = perspective ? reach / info.y : (reach + 1.0) / abs(mode.w);
    return haylen_penumbra(receiver, blocker, texel, mode, perspective);
}

// The share of the light of a block that reaches a receiver between its nearest and its farthest distance, from the mean and the mean square of the distances between them. A block of a caster, the receiver and one surface behind it has one answer, the curve through no light at the caster and all of it at both others. Where the receiver is the farthest surface, a curve that stays near zero until close to it takes over, so casters at several distances let no light through.
float haylen_block_light(vec4 block, float receiver) {
    float place = clamp((receiver - block.x) / (block.y - block.x), 1e-3, 1.0);
    float between = block.z + (block.z - block.w) / place;
    float farthest = 2.0 * block.w - block.z;
    return clamp(mix(between, farthest, smoothstep(0.6, 0.95, place)), 0.0, 1.0);
}

// The share of a block that a disk around the zero covers, from the first corner of the block and the radius of the disk in blocks. The chords of the disk at two places across the block and two along it measure it, so the blocks of a row or a column cover the same however the disk lies between them, and an edge has no grain.
float haylen_cover_block(vec2 corner, float rim) {
    vec4 places = corner.xxyy + vec4(0.2113, 0.7887, 0.2113, 0.7887);
    vec4 chords = sqrt(max(rim * rim - places * places, 0.0));
    vec4 low = corner.yyxx;
    return dot(max(min(chords, low + 1.0) - max(-chords, low), 0.0), vec4(0.25));
}

// The blocks of one level of the pyramid under a disk around the point: the share of light that they let through, how far what blocks it stands before the surface weighted by the shares that they block, and the sum of those shares. A block that the rim of the disk crosses counts by the part that the disk covers, so the light has neither steps nor grain as the disk moves. Each block compares the plane of the surface at its own middle, moved toward the light by what the plane falls over half a block, so a surface at any angle to the light never shadows itself.
vec3 haylen_read_blocks(int level, float radius, vec2 texels, float depth, vec2 slope, vec4 info, vec4 mode, ivec2 origin, int across, float first) {
    int count = across >> level;
    float side = first * float(1u << uint(level));
    vec2 place = texels / side;
    float rim = radius / side;
    ivec2 corner = origin + (level == 0 ? ivec2(0) : ivec2(across, across - 2 * count));
    float toward = haylen_shadow_atlas_texel.z > 0.5 ? 1.0 : -1.0;
    float lean = toward * dot(abs(slope), haylen_shadow_atlas_texel.xy) * side * 0.5;
    ivec2 low = ivec2(floor(place - rim));
    ivec2 high = ivec2(floor(place + rim));

    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int y = low.y; y <= high.y; ++y) {
        for (int x = low.x; x <= high.x; ++x) {
            float weight = haylen_cover_block(vec2(x, y) - place, rim);
            if (weight <= 0.0) {
                continue;
            }

            ivec2 index = clamp(ivec2(x, y), ivec2(0), ivec2(count - 1));
            vec4 block = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), ivec3(corner + index, 1), 0);
            float plane = depth + dot(slope, ((vec2(index) + 0.5) * side - texels) * haylen_shadow_atlas_texel.xy);
            float front = haylen_shadow_reach(plane + lean, info, mode);
            front -= abs(front) * kHaylenHalfError;
            float middle = haylen_shadow_reach(plane, info, mode);
            float light = 1.0;
            if (block.x < front) {
                light = block.y < front ? 0.0 : haylen_block_light(block, middle);
            }

            // What blocks the light stands at the mean distance of the block without its lit part, which lies at the farthest distance or before it, so several casters count by what each one covers. The gap to it runs from between the middle of the surface in the block and where it falls the most.
            float blocked = 1.0 - light;
            float caster = block.x + (block.y - block.x) * clamp((block.z - light) / max(blocked, 1e-3), 0.0, 1.0);
            float gap = max(0.5 * (middle + front) - caster, 0.0);
            sum += weight * vec3(light, blocked * gap, blocked);
            total += weight;
        }
    }
    return sum / total;
}

// The blocks under a disk at the coarsest level that has the wanted blocks along its radius, blended into the level before it at the start of its range, so a penumbra that widens across a surface shows no seam where the levels change.
vec3 haylen_read_disk(float radius, vec2 texels, float depth, vec2 slope, vec4 info, vec4 mode, ivec2 origin, int across, float first, float coarsest, float wanted) {
    float level = clamp(log2(radius / (first * wanted)), 0.0, coarsest);
    float whole = floor(level);
    vec3 found = haylen_read_blocks(int(whole), radius, texels, depth, slope, info, mode, origin, across, first);
    float blend = 1.0 - smoothstep(0.0, kHaylenLevelBlend, level - whole);
    if (whole < 0.5 || blend <= 0.0) {
        return found;
    }

    return mix(found, haylen_read_blocks(int(whole) - 1, radius, texels, depth, slope, info, mode, origin, across, first), blend);
}

// The percentage-closer soft shadows: the blocks of the pyramid over the disk through which the point sees the source of the light find the casters in front of it, whose mean distance from the surface gives the width of the penumbra by similar triangles, and the blocks over a disk of that width give the share of light. A point without casters in its blocks and a penumbra within the tent take the percentage-closer filter, which reads the shadow map itself, so a shadow stays sharp where its caster touches it, and a point whose blocks are all covered takes no light.
float haylen_filter_soft(vec2 point, float depth, vec2 slope, vec4 info, vec4 mode, vec4 rect) {
    bool perspective = info.y > 0.0;
    vec2 size = 1.0 / haylen_shadow_atlas_texel.xy;
    vec2 start = rect.xy * size - kHaylenRectMargin;
    vec2 texels = point * size - start;
    float first = 2.0 * haylen_shadow_atlas_texel.w;
    int across = int((rect.z - rect.x) * size.x + 2.0 * kHaylenRectMargin + 0.5) / int(first);
    ivec2 origin = ivec2(start / haylen_shadow_atlas_texel.w + 0.5);
    float coarsest = min(kHaylenBlockLevels, floor(log2(float(across)) - 1.5));

    float receiver = haylen_shadow_distance(depth, mode, perspective);
    float texel = perspective ? info.x * receiver : info.x;
    float source = perspective ? mode.y / texel : receiver * mode.y / texel;
    float search = min(source, 2.0 * first * exp2(coarsest));
    if (search <= kHaylenTentReach) {
        return haylen_filter_contact(point, depth, slope, info, mode, rect);
    }

    // Blocks that fall along a steep surface hide the casters that stand over it by less than they fall, so the search goes on over the disk that such a caster could throw its penumbra over.
    float reach = haylen_shadow_reach(depth, info, mode);
    float toward = haylen_shadow_atlas_texel.z > 0.5 ? 1.0 : -1.0;
    float fall = max(reach - haylen_shadow_reach(depth + toward * dot(abs(slope), haylen_shadow_atlas_texel.xy), info, mode), 0.0);
    vec3 found = vec3(0.0);
    for (int turn = 0; turn < 2; ++turn) {
        search = max(search, first);
        found = haylen_read_disk(search, texels, depth, slope, info, mode, origin, across, first, coarsest, 1.0);
        if (found.z > 0.0) {
            break;
        }

        float hidden = haylen_reach_penumbra(receiver, reach - 0.5 * search * fall, texel, info, mode);
        if (hidden <= kHaylenTentReach) {
            break;
        }
        search = min(search, hidden);
    }

    if (found.z <= 0.0) {
        return haylen_filter_contact(point, depth, slope, info, mode, rect);
    }
    if (found.x <= 0.0) {
        return 0.0;
    }

    // The penumbra stops where its own blocks still tell the caster from the fall of the surface.
    float gap = found.y / found.z;
    float penumbra = min(haylen_reach_penumbra(receiver, reach - gap, texel, info, mode), search);
    penumbra = min(penumbra, 2.0 * gap / max(fall, 1e-6));

    // The disk of the first level holds one block at least, and the filter of the tent hands over to it as the penumbra widens.
    float wide = smoothstep(kHaylenTentReach, max(first, 2.0 * kHaylenTentReach), penumbra);
    if (wide <= 0.0) {
        return haylen_filter_contact(point, depth, slope, info, mode, rect);
    }

    float lit = haylen_read_disk(max(penumbra, first), texels, depth, slope, info, mode, origin, across, first, coarsest, kHaylenFilterBlocks).x;
    return wide < 1.0 ? mix(haylen_filter_contact(point, depth, slope, info, mode, rect), lit, wide) : lit;
}

// The smallest variance of the moments of the variance filter, just above what their half floats miss, so a caster close to a surface still keeps the light from it, and the smallest deviation of the depths of the exponential one.
const float kHaylenMinVariance = 0.000001;
const float kHaylenMinDeviation = 0.00002;

// The upper bound of Chebyshev on the share of light past a depth, from the mean and the mean square of the depths around it, without the share of light that leaks around stacked casters.
float haylen_chebyshev(vec2 moments, float depth, float least, float leak) {
    if (depth <= moments.x) {
        return 1.0;
    }

    float variance = max(moments.y - moments.x * moments.x, least);
    float apart = depth - moments.x;
    float share = variance / (variance + apart * apart);
    return clamp((share - leak) / (1.0 - leak), 0.0, 1.0);
}

// The blurred moments of the variance filter at the point, blended from the four texels around it here instead of in the sampler. The variance is the small difference of two close moments, which a GPU that rounds what its sampler blends to half floats would lose.
vec2 haylen_read_moments(vec2 place) {
    vec2 texel = place / (haylen_shadow_atlas_texel.xy * haylen_shadow_atlas_texel.w) - 0.5;
    vec2 blend = fract(texel);
    ivec3 corner = ivec3(floor(texel), 1);
    vec4 near_left = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), corner, 0);
    vec4 near_right = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), corner + ivec3(1, 0, 0), 0);
    vec4 far_left = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), corner + ivec3(0, 1, 0), 0);
    vec4 far_right = texelFetch(sampler2DArray(haylen_light_layers, haylen_linear_sampler), corner + ivec3(1, 1, 0), 0);
    vec4 moments = mix(mix(near_left, near_right, blend.x), mix(far_left, far_right, blend.x), blend.y);
    return moments.xy + moments.zw;
}

// The variance filter compares the depth with the blurred moments of the depths at the point, each kept in two parts that add up, and the exponential one compares the depth warped up and down, whose sharper falls keep less light from leaking.
float haylen_filter_moments(vec2 place, float depth, bool exponential, float leak) {
    if (!exponential) {
        return haylen_chebyshev(haylen_read_moments(place), depth, kHaylenMinVariance, leak);
    }

    vec4 moments = textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3(place, 1.0), 0.0);
    float warped = depth * 2.0 - 1.0;
    float positive = exp(kHaylenMomentsExponent * warped);
    float negative = -exp(-kHaylenMomentsExponent * warped);
    float positive_least = kHaylenMinDeviation * kHaylenMomentsExponent * positive;
    float negative_least = kHaylenMinDeviation * kHaylenMomentsExponent * negative;
    float lit = haylen_chebyshev(moments.xy, positive, positive_least * positive_least, leak);
    return min(lit, haylen_chebyshev(moments.zw, negative, negative_least * negative_least, leak));
}

// The share of each color of the light of one tile that reaches the point, from 0 in shadow to 1 in light, through the filter of its light, tinted by the transparent casters in front of it where the tile holds any. The point moves toward the light by the depth bias of the light, in texels of the tile, and the slope of the depth of the plane of its surface comes from how the projection moves a point of the plane, so every lookup of the filter compares the depth of the surface at its own place. A share of a texel along the normal, which grows with the angle between the surface and the light, moves only the place of the lookups, for a curved surface whose plane leaves it inside the filter, and keeps the depth where it is, so the shadow keeps its length. The variance filters compare the distance of the point from a spot or point light, or its depth in a cascade.
vec3 haylen_sample_shadow(int tile, vec3 p, vec3 surface_normal, vec3 l, float distance) {
    vec4 info = haylen_shadow_tiles[tile];
    float texel = info.y > 0.0 ? info.x * distance : info.x;
    float facing = clamp(dot(surface_normal, l), 0.0, 1.0);
    float angle = sqrt(1.0 - facing * facing);

    // The rows of one projection give the place of the point, how a step in the world moves that place and its depth, and the move along the normal, so the plane needs no projection of its own for each point of it.
    mat4 rows = transpose(haylen_shadow_matrices[tile]);
    vec4 receiver = vec4(p + l * (info.z * texel), 1.0);
    vec4 clip = vec4(dot(rows[0], receiver), dot(rows[1], receiver), dot(rows[2], receiver), dot(rows[3], receiver));
    vec3 coordinate = clip.xyz / clip.w;
    vec3 step_x = rows[0].xyz - coordinate.x * rows[3].xyz;
    vec3 step_y = rows[1].xyz - coordinate.y * rows[3].xyz;
    vec3 step_z = rows[2].xyz - coordinate.z * rows[3].xyz;

    // Along each of these two directions of the plane, one of the two coordinates of the place stays.
    vec3 keeps_x = cross(step_x, surface_normal);
    vec3 keeps_y = cross(step_y, surface_normal);
    float determinant = dot(step_x, keeps_y);
    vec2 slope = abs(determinant) > 1e-12 ? vec2(dot(step_z, keeps_y), -dot(step_z, keeps_x)) / determinant : vec2(0.0);

    // The transmittance map adds a number of its own to the mode of the filter.
    vec4 mode = haylen_shadow_filters[tile];
    bool tinted = mode.x > kHaylenTransmittanceMode - 0.5;
    if (tinted) {
        mode.x -= kHaylenTransmittanceMode;
    }

    float steepest = kHaylenMaxShadowSlope;
    if (HAYLEN_PCSS) {
        if (mode.x > 0.5 && mode.x < 1.5) {
            steepest = kHaylenMaxSoftSlope;
        }
    }
    float followed = min(1.0, steepest * facing / max(angle, 1e-4));
    slope *= followed;

    // A texel of the tile holds the depth of its middle, which the plane leaves by its slope over half a texel and the blend of four texels by a whole one, so the depth moves toward the light by that much.
    float spread = sign(dot(step_z, l)) * dot(abs(slope), haylen_shadow_atlas_texel.xy);

    vec3 aside = vec3(dot(rows[0].xyz, surface_normal), dot(rows[1].xyz, surface_normal), dot(rows[3].xyz, surface_normal)) * (info.w * texel * kHaylenShadowOffset * angle);
    vec2 place = (clip.xy + aside.xy) / (clip.w + aside.z);
    vec4 rect = haylen_shadow_rects[tile];
    vec2 clamped = clamp(place, rect.xy, rect.zw);
    float depth = coordinate.z + spread + dot(slope, clamped - coordinate.xy);
    vec3 tint = tinted ? haylen_shadow_tint(clamped, depth, slope) : vec3(1.0);

    // A constant stands alone in its condition, so the targets that compile its value leave the filter out of the variants without it.
    if (HAYLEN_MOMENTS) {
        if (mode.x > 1.5) {
            float cascade_depth = haylen_shadow_atlas_texel.z > 0.5 ? 1.0 - coordinate.z : coordinate.z;
            float compared = info.y > 0.0 ? (distance - info.z * texel) * info.y : cascade_depth;
            return tint * haylen_filter_moments(clamped, compared, mode.x > 2.5, mode.y);
        }
    }
    if (HAYLEN_PCSS) {
        if (mode.x > 0.5) {
            // Past the steepest plane that the lookups follow, the source shrinks with the light that the surface takes, since its blocks would lie off the surface.
            mode.y *= followed;
            return tint * haylen_filter_soft(clamped, depth, slope, info, mode, rect);
        }
    }
    return tint * haylen_filter_contact(clamped, depth, slope, info, mode, rect);
}

@include_block haylen_sun_cascade3d

// The share of each color of the light of the sun that its shadows leave at the point of the pixel, with the share of the point that lies within their reach in the fourth number, which is 0 for a point that they never reach.
vec4 haylen_sun_share = vec4(1.0, 1.0, 1.0, 0.0);

// Reads the share of a directional light with shadows at a point: the cascade that holds the point, blended into the next one near its far end and faded near the end of the shadows.
void haylen_read_sun(int light, vec3 p, vec3 surface_normal) {
    haylen_sun_share = vec4(1.0, 1.0, 1.0, 0.0);
    int tile = int(haylen_light_extra(light).z + 0.5) - 1;
    float depth = dot(p - haylen_lights_eye(), haylen_shadow_forward.xyz);
    if (tile < 0 || depth >= haylen_shadow_fade.x || !haylen_receives_shadows()) {
        return;
    }

    int cascade = haylen_sun_cascade(depth);
    float start = cascade == 0 ? 0.0 : haylen_shadow_splits[cascade - 1];
    float blend = clamp((depth - haylen_shadow_splits[cascade]) * haylen_shadow_fade.z / (haylen_shadow_splits[cascade] - start) + 1.0, 0.0, 1.0);
    int last = tile + min(cascade + int(ceil(blend)), int(haylen_shadow_forward.w + 0.5) - 1);
    tile += cascade;

    // The first tile gives all of its share to the zero that the light starts from. A branch for it would make the compiler copy the filters for each tile.
    vec3 toward = -haylen_light_direction(light).xyz;
    vec3 lit = vec3(0.0);
    for (int read = tile; read <= last; ++read) {
        lit = mix(lit, haylen_sample_shadow(read, p, surface_normal, toward, 1.0), read == tile ? 1.0 : blend);
    }
    haylen_sun_share = vec4(lit, clamp((haylen_shadow_fade.x - depth) * haylen_shadow_fade.y, 0.0, 1.0));
}

// Reads the share of the one directional light of the view that casts shadows. A lit stage calls it before it works out its surface, while it holds few values: a GPU that draws in tiles slows down with every register that a blended program over several samples keeps, and the filters of the shadows need the most of them. The loop of the lights never reads the cascades, since the code that Metal makes of that loop inside it for the A10X ends in an address fault of the GPU.
void haylen_find_sun_share(vec3 p, vec3 surface_normal) {
    int count = int(haylen_light_counts.x + 0.5);
    for (int light = 0; light < count; ++light) {
        if (haylen_light_type(haylen_light_direction(light)) == 0 && haylen_light_extra(light).z > 0.5) {
            haylen_read_sun(light, p, surface_normal);
            return;
        }
    }
}

#ifdef HAYLEN_LAYERS
// The distance in meters that the light of a tile crosses inside its casters before it reaches a point: how far the point lies from the light past the nearest caster of its texel, which the light that scatters through a surface fades over, so a thin ear lets the light through and a head or another body in front of the light holds it back.
float haylen_shadow_thickness(int tile, vec3 p) {
    vec4 info = haylen_shadow_tiles[tile];
    vec4 mode = haylen_shadow_filters[tile];
    bool perspective = info.y > 0.0;
    vec3 coordinate = haylen_project_shadow(tile, p);
    vec4 rect = haylen_shadow_rects[tile];
    vec2 place = clamp(coordinate.xy, rect.xy, rect.zw);
    float stored = texelFetch(sampler2D(haylen_shadow_depths, haylen_nearest_sampler), ivec2(place / haylen_shadow_atlas_texel.xy), 0).r;
    return max(haylen_shadow_distance(coordinate.z, mode, perspective) - haylen_shadow_distance(stored, mode, perspective), 0.0);
}

// The distance that the light of the sun crosses inside its casters before it reaches a point, in the cascade that holds the point, or 0 past the end of the shadows.
float haylen_sun_shadow_thickness(int first, vec3 p) {
    float depth = dot(p - haylen_lights_eye(), haylen_shadow_forward.xyz);
    if (depth >= haylen_shadow_fade.x) {
        return 0.0;
    }

    return haylen_shadow_thickness(first + haylen_sun_cascade(depth), p);
}
#endif
#endif

// The integral of the clamped cosine over pi across the edge from one corner to the next of a polygon on the sphere of directions, as a vector whose z is the share of the edge, with a fitted form of the angle over its sine, divided by 2 pi, that holds its precision at every angle.
vec3 haylen_integrate_edge(vec3 from, vec3 to) {
    float x = dot(from, to);
    float y = abs(x);
    float a = 0.8543985 + (0.4965155 + 0.0145206 * y) * y;
    float b = 3.4175940 + (4.1616724 + y) * y;
    float v = a / b;
    float angle_over_sine = x > 0.0 ? v : 0.5 * inversesqrt(max(1.0 - x * x, 1e-7)) - v;
    return cross(from, to) * angle_over_sine;
}

// The flat area that a rectangle or disk light shines from: its middle, the halves of its width and of its height as vectors, and whether it is the ellipse that touches the sides of the rectangle.
struct HaylenArea {
    vec3 center;
    vec3 across;
    vec3 up;
    bool disk;
};

// The share of a rectangle of four corners, around a point in the frame of a normal and a view, that the clamped cosine turned by the inverse matrix gathers, past the part of the rectangle below the horizon of the surface, which its corners cut away. The corners run clockwise seen from the point, so the lit side gathers a negative sum.
float haylen_integrate_rectangle(mat3 to_local, vec3 p, HaylenArea area) {
    vec3 corners[4] = vec3[4](area.center - area.across - area.up, area.center + area.across - area.up, area.center + area.across + area.up, area.center - area.across + area.up);
    vec3 local[4];
    for (int index = 0; index < 4; ++index) {
        local[index] = to_local * (corners[index] - p);
    }

    // Each edge keeps the part above the horizon: a corner above it, and the point where an edge crosses it.
    vec3 clipped[5];
    int count = 0;
    for (int index = 0; index < 4; ++index) {
        vec3 from = local[index];
        vec3 to = local[index < 3 ? index + 1 : 0];
        if (from.z > 0.0) {
            clipped[count] = from;
            count += 1;
        }
        if ((from.z > 0.0) != (to.z > 0.0)) {
            clipped[count] = mix(from, to, from.z / (from.z - to.z));
            count += 1;
        }
    }

    if (count < 3) {
        return 0.0;
    }

    vec3 sum = vec3(0.0);
    vec3 first = normalize(clipped[0]);
    vec3 previous = first;
    for (int index = 1; index < 5; ++index) {
        if (index >= count) {
            break;
        }
        vec3 next = normalize(clipped[index]);
        sum += haylen_integrate_edge(previous, next);
        previous = next;
    }
    sum += haylen_integrate_edge(previous, first);
    return max(-sum.z, 0.0);
}

// The roots of a cubic whose highest factor is 1 and whose others, from its constant up, come in `factors`, with the smallest of them in the middle. Each of the largest and the smallest root comes from the depressed form that keeps it exact, and the third from the two.
vec3 haylen_solve_cubic(vec3 factors) {
    float b = factors.z / 3.0;
    float c = factors.y / 3.0;
    float d = factors.x;
    vec3 delta = vec3(c - b * b, d - b * c, b * d - c * c);
    float root = sqrt(max(4.0 * delta.x * delta.z - delta.y * delta.y, 0.0));

    float turn = atan(root, 2.0 * b * delta.x - delta.y) / 3.0;
    float radius = 2.0 * sqrt(max(-delta.x, 0.0));
    float first = radius * cos(turn);
    float third = radius * cos(turn + 2.0943951);
    vec2 large = vec2((first + third > 2.0 * b ? first : third) - b, 1.0);

    turn = atan(d * root, d * delta.y - 2.0 * c * delta.z) / 3.0;
    radius = 2.0 * sqrt(max(-delta.z, 0.0));
    first = radius * cos(turn);
    third = radius * cos(turn + 2.0943951);
    vec2 small = vec2(-d, (first + third < 2.0 * c ? first : third) + c);

    float e = large.y * small.y;
    float f = -large.x * small.y - large.y * small.x;
    float g = large.x * small.x;
    vec2 middle = vec2(c * f - b * g, c * e - b * f);
    vec3 roots = vec3(small.x / small.y, middle.x / middle.y, large.x / large.y);
    if (roots.x < roots.y && roots.x < roots.z) {
        return roots.yxz;
    }
    if (roots.z < roots.x && roots.z < roots.y) {
        return roots.xzy;
    }
    return roots;
}

// The integral of the clamped cosine over pi across a round cap of the directions, by the cosine of the angle between its middle and the normal and the square of the sine of the angle between its middle and its edge, cut where the cap passes under the horizon.
float haylen_integrate_cap(float middle, float edge2) {
    float edge = sqrt(edge2);
    if (middle >= edge) {
        return middle * edge2;
    }
    if (middle <= -edge) {
        return 0.0;
    }

    float side = sqrt(max(1.0 - middle * middle, 1e-9));
    float sine = min(sqrt(max(1.0 - edge2, 0.0)) / side, 1.0);
    float cosine = sqrt(max(1.0 - sine * sine, 0.0));
    float under = 1.57079633 - asin(sine) + sine * cosine - 2.0 * side * sqrt(max(1.0 - edge2, 0.0)) * cosine;
    float over = middle * (cosine * sqrt(max(edge2 - cosine * cosine, 0.0)) + edge2 * asin(min(cosine / edge, 1.0)));
    return max(middle > 0.0 ? middle * edge2 + (under - over) / kHaylenPi : (under + over) / kHaylenPi, 0.0);
}

// The integral of the clamped cosine over pi across a disk or an ellipse, whose middle and halves a matrix takes into the frame of the cosine: the ellipse turns into the one with its axes across each other, the cone through its edge into the round cap of the same light, and the cap adds its light above the horizon.
float haylen_integrate_disk(mat3 to_local, vec3 p, HaylenArea area) {
    vec3 center = to_local * (area.center - p);
    vec3 first = to_local * area.across;
    vec3 second = to_local * area.up;
    float d11 = dot(first, first);
    float d22 = dot(second, second);
    float d12 = dot(first, second);
    float a = 1.0 / d11;
    float b = 1.0 / d22;
    if (abs(d12) > 1e-4 * sqrt(d11 * d22)) {
        float trace = d11 + d22;
        float determinant = sqrt(max(d11 * d22 - d12 * d12, 0.0));
        float u = 0.5 * sqrt(max(trace - 2.0 * determinant, 0.0));
        float v = 0.5 * sqrt(trace + 2.0 * determinant);
        float longest = (u + v) * (u + v);
        float shortest = (u - v) * (u - v);
        vec3 along = d11 > d22 ? d12 * first + (longest - d11) * second : d12 * second + (longest - d22) * first;
        vec3 beside = d11 > d22 ? d12 * first + (shortest - d11) * second : d12 * second + (shortest - d22) * first;
        a = 1.0 / longest;
        b = 1.0 / shortest;
        first = normalize(along);
        second = normalize(beside);
    } else {
        first *= sqrt(a);
        second *= sqrt(b);
    }

    vec3 facing = cross(first, second);
    facing = dot(center, facing) < 0.0 ? -facing : facing;
    float depth = max(dot(center, facing), 1e-6);
    vec2 place = vec2(dot(first, center), dot(second, center)) / depth;
    a *= depth * depth;
    b *= depth * depth;

    float product = a * b;
    vec3 factors = vec3(product, product * (1.0 + dot(place, place)) - a - b, 1.0 - a * (1.0 + place.x * place.x) - b * (1.0 + place.y * place.y));
    vec3 roots = haylen_solve_cubic(factors);
    vec3 middle = normalize(first * (a * place.x / (a - roots.y)) + second * (b * place.y / (b - roots.y)) + facing);
    float width = sqrt(max(-roots.y / roots.z, 0.0));
    float height = sqrt(max(-roots.y / roots.x, 0.0));
    return haylen_integrate_cap(middle.z, width * height / sqrt((1.0 + width * width) * (1.0 + height * height)));
}

// The integral of the clamped cosine over pi across the area of a light, whose directions a matrix takes into the frame of the cosine.
float haylen_integrate_area(mat3 to_local, vec3 p, HaylenArea area) {
    return area.disk ? haylen_integrate_disk(to_local, p, area) : haylen_integrate_rectangle(to_local, p, area);
}

// The matrix that takes a direction of the world into the frame of a normal and a view, whose x runs along the view over the surface and whose z along the normal.
mat3 haylen_view_frame(vec3 n, vec3 v) {
    vec3 tangent = v - n * dot(v, n);
    tangent = dot(tangent, tangent) > 1e-8 ? normalize(tangent) : normalize(cross(n, abs(n.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0)));
    return transpose(mat3(tangent, cross(n, tangent), n));
}

// The share of the light of an area that a surface gathers by the plain cosine of its diffuse light.
float haylen_gather_area(vec3 n, vec3 v, vec3 p, HaylenArea area) {
    return haylen_integrate_area(haylen_view_frame(n, v), p, area);
}

// The reflection of GGX of the light of an area through the linearly transformed cosine of the width of the highlight and the angle of the view, as the share of the light that it keeps and the share that Fresnel adds at a grazing view.
vec2 haylen_reflect_area(vec3 n, vec3 v, vec3 p, float alpha, HaylenArea area) {
    // The table runs across the roughness and down the square root of 1 minus the cosine of the view, from the middle of its first cell to the middle of its last.
    vec2 cell = vec2(sqrt(alpha), sqrt(1.0 - clamp(dot(n, v), 0.0, 1.0))) * 63.0;
    vec4 matrix = haylen_ltc_lookup(0, cell);
    vec4 amplitude = haylen_ltc_lookup(1, cell);
    // The table keeps the inverse by its rows: its first row and first column, first row and last column, last row and first column and last row and last column, and its middle entry with the amplitudes.
    mat3 inverse = mat3(vec3(matrix.x, 0.0, matrix.z), vec3(0.0, amplitude.z, 0.0), vec3(matrix.y, 0.0, matrix.w));
    return amplitude.xy * haylen_integrate_area(inverse * haylen_view_frame(n, v), p, area);
}

#ifdef HAYLEN_LIGHTING
// The light that the `haylen_light` hook of a surface shader reflects toward the eye from one light, which `haylen/3d/surface3d.glsl` defines after the hooks of the source.
vec3 haylen_surface_light(vec3 direction, vec3 color, vec3 attenuation, float specular);
#endif

// The light that the surface reflects toward the eye from one light along `l`, of the color, held back by the attenuation of its distance, its cone and its shadows: by the shading model of the surface, or by the `haylen_light` hook of a surface shader whose variants take the feature `lighting`.
vec3 haylen_direct_light(HaylenLobes lobes, vec3 n, vec3 v, vec3 l, vec3 color, vec3 attenuation) {
#ifdef HAYLEN_LIGHTING
    return haylen_surface_light(l, color, attenuation, lobes.highlight);
#else
    return haylen_reflect_light(lobes, n, v, l) * (color * attenuation);
#endif
}

#ifdef HAYLEN_LAYERS
// The light that reaches a surface that shows only its shadows, as a luminance: without the shadows of its lights in the first number and with them in the second.
vec2 haylen_shadow_light = vec2(0.0);

const vec3 kHaylenShadowWeights = vec3(0.2126, 0.7152, 0.0722);

// Gathers one light of a cosine to the surface, with the share of it that its distance and its cone leave in `open` and the share that its shadows leave of that in `kept`.
void haylen_gather_shadow(float n_dot_l, vec3 color, float open, vec3 kept) {
    haylen_shadow_light += max(n_dot_l, 0.0) * vec2(open * dot(color, kHaylenShadowWeights), dot(color * kept, kHaylenShadowWeights));
}

// The share of the light of the surface that its shadows hold back, from 0 in full light to 1 where no light arrives.
float haylen_held_light() {
    return haylen_shadow_light.x > 0.0 ? clamp(1.0 - haylen_shadow_light.y / haylen_shadow_light.x, 0.0, 1.0) : 0.0;
}
#endif

// The light of a rectangle or disk light, whose luminance reaches the point from every point of its lit side: the reflection of GGX, scaled by the share it keeps with the Fresnel reflection, and the diffuse light of a plain cosine that the reflection leaves, and with the layers the retroreflection of the base, the light of the thin film at a head-on view, the light that passes from the other side of the surface, evenly to every side, and the reflection of the clear coat over them. An area light reflects the highlight of a stretched surface as wide along every direction and leaves the sheen unlit.
vec3 haylen_light_area(int index, HaylenLobes lobes, vec3 n, vec3 v, vec3 p) {
    vec4 place = haylen_light_position(index);
    vec4 direction = haylen_light_direction(index);
    vec3 facing = direction.xyz;
    vec3 center = place.xyz;

    // The side of the area that faces away from its direction gives no light.
    if (dot(facing, p - center) <= 0.0) {
        return vec3(0.0);
    }

    vec4 extra = haylen_light_extra(index);
    HaylenArea area = HaylenArea(center, extra.xyz, normalize(cross(facing, extra.xyz)) * extra.w, haylen_light_type(direction) == 6);
    float diffuse = haylen_gather_area(n, v, p, area);
    float distance = length(center - p);
    float ratio = distance / place.w;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);

#ifdef HAYLEN_LAYERS
    // An area light casts no shadows, so its light stays whole.
    if (lobes.shading == kHaylenShadingShadowOnly) {
        float reached = kHaylenPi * diffuse * window * window;
        haylen_gather_shadow(1.0, haylen_light_color(index).rgb, reached, vec3(reached));
        return vec3(0.0);
    }
#endif

    // The hook of a surface shader and a simple, toon or hair surface take the light of the area from its center, with the energy that the area gives a diffuse surface.
#ifdef HAYLEN_LIGHTING
    vec3 to_center = normalize(center - p);
    return haylen_surface_light(to_center, haylen_light_color(index).rgb, vec3(kHaylenPi * diffuse / max(dot(n, to_center), 1e-3) * window * window), lobes.highlight);
#else
#ifdef HAYLEN_SIMPLE
    vec3 to_center = normalize(center - p);
    vec3 lit = haylen_reflect_light(lobes, n, v, to_center) * (kHaylenPi * diffuse / max(dot(n, to_center), 1e-3));
#else
    vec2 shares = haylen_reflect_area(n, v, p, lobes.alpha, area);
    vec3 f0 = lobes.f0;
#ifdef HAYLEN_LAYERS
    if (lobes.retroreflection > 0.0) {
        shares = mix(shares, haylen_reflect_area(n, haylen_retro_view(n, v), p, lobes.alpha, area), lobes.retroreflection);
    }
    f0 = mix(f0, lobes.film, lobes.iridescence);
#endif
    vec3 scattered = lobes.diffuse_color;
#ifdef HAYLEN_LAYERS
    scattered += lobes.scatter_color;
#endif
    vec3 lit = (f0 * shares.x + (lobes.f90 - f0) * shares.y) * (lobes.highlight * lobes.energy) + (1.0 - lobes.reflected_share) * scattered * diffuse;
#ifdef HAYLEN_LAYERS
    // Only a surface that lets light through asks for the light of the area that reaches its other side.
    vec3 passed = lobes.transmitted_color + lobes.scatter_color * exp(-lobes.scatter_thickness / lobes.scatter_radius);
    if (max(passed.r, max(passed.g, passed.b)) > 0.0) {
        lit += (1.0 - lobes.reflected_share) * passed * haylen_gather_area(-n, v, p, area);
    }
    if (lobes.clearcoat > 0.0) {
        vec2 coat = haylen_reflect_area(lobes.clearcoat_normal, v, p, lobes.clearcoat_alpha, area);
        lit = lit * lobes.clearcoat_cover + vec3(lobes.clearcoat * lobes.highlight * (0.04 * coat.x + 0.96 * coat.y));
    }
    if (lobes.shading != kHaylenShadingStandard) {
        vec3 to_center = normalize(center - p);
        lit = haylen_reflect_light(lobes, n, v, to_center) * (kHaylenPi * diffuse / max(dot(n, to_center), 1e-3));
    }
#endif
#endif
    return lit * (haylen_light_color(index).rgb * window * window);
#endif
}

#ifdef HAYLEN_OCCLUSION
// The occlusion image of the light of the screen at the pixel, which every light that needs it reads again. The Vulkan driver of the Adreno 610 loses the light of whole pixels when one of its values lives through the loop of the lights.
vec4 haylen_screen_shares() {
    return haylen_screen_texel(haylen_view_occlusion, min(ivec2(gl_FragCoord.xy), haylen_screen_last(haylen_view_occlusion)));
}

// The share of the direct light of a directional, point or spot light that its contact shadows, stencil volumes and planar shadows leave, from the channel of the occlusion image that its fourth extra names beside the radius of its source, or all of it for a light without them and on an instance that takes no shadows.
float haylen_contact_share(int index) {
    if (!haylen_receives_shadows()) {
        return 1.0;
    }

    int channel = int(haylen_light_extra(index).w + 0.5) % 4;
    if (channel == 0) {
        return 1.0;
    }

    vec4 shares = haylen_screen_shares();
    return channel == 1 ? shares.g : (channel == 2 ? shares.b : shares.a);
}
#endif

#ifndef HAYLEN_TRANSMISSION
// The textures of the decals and of the cookies of the lights of the frame, one layer for each, whose base colors hold their color times their alpha and whose colors keep the curve of sRGB. A transmissive surface takes no decals and no cookies, since the copy of the light of the view takes the slot.
layout(binding=13) uniform texture2DArray haylen_decal_layers;

// The change of the point of the surface across a pixel and down one, which the surface writes before it cuts any pixel away, for the cookies of its lights.
vec3 haylen_point_across = vec3(0.0);
vec3 haylen_point_down = vec3(0.0);

@include_block haylen_cookie_place3d

// The color that the cookie of a light lets through toward a point, from the record of the details of the light, or white for a light without one. A picture that repeats blends its last texels with its first across its edges, which the sampler of the array holds instead.
vec3 haylen_light_cookie(vec4 direction, vec3 p) {
    float layer = mod(haylen_light_details(direction).w, 512.0);
    if (layer < 0.5) {
        return vec3(1.0);
    }

    int record = int(direction.w + 0.5) / 8;
    int type = haylen_light_type(direction);
    vec4 row_x = haylen_light(record, 1);
    vec4 row_y = haylen_light(record, 2);
    vec4 row_z = haylen_light(record, 3);
    vec4 here = vec4(p, 1.0);
    vec3 point = vec3(dot(row_x, here), dot(row_y, here), dot(row_z, here));
    vec3 point_across = vec3(dot(row_x.xyz, haylen_point_across), dot(row_y.xyz, haylen_point_across), dot(row_z.xyz, haylen_point_across));
    vec3 point_down = vec3(dot(row_x.xyz, haylen_point_down), dot(row_y.xyz, haylen_point_down), dot(row_z.xyz, haylen_point_down));
    vec2 place = haylen_cookie_place(type, point);
    vec2 across = haylen_cookie_place(type, point + point_across) - place;
    vec2 down = haylen_cookie_place(type, point + point_down) - place;
    if (type == 1) {
        across.x -= floor(across.x + 0.5);
        down.x -= floor(down.x + 0.5);
    }

    vec2 size = vec2(textureSize(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), 0).xy);
    vec2 repeats = type == 0 ? vec2(1.0) : (type == 1 ? vec2(1.0, 0.0) : vec2(0.0));
    vec2 held = mix(clamp(place, 0.0, 1.0), fract(place), repeats);
    vec3 color = textureGrad(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), vec3(held, layer - 1.0), across, down).rgb;
    vec2 spread = max(abs(across), abs(down)) * size;
    vec2 texel = max(max(spread.x, spread.y), 1.0) / size;
    vec2 beyond = repeats * clamp(0.5 - min(held, 1.0 - held) / texel, 0.0, 0.5);
    if (beyond.x > 0.0) {
        color = mix(color, textureGrad(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), vec3(1.0 - held.x, held.y, layer - 1.0), across, down).rgb, beyond.x);
    }
    if (beyond.y > 0.0) {
        color = mix(color, textureGrad(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), vec3(held.x, 1.0 - held.y, layer - 1.0), across, down).rgb, beyond.y);
    }
    return haylen_cookie_caustics(haylen_decode_srgb(color), type, row_z, p);
}
#else
vec3 haylen_light_cookie(vec4 direction, vec3 p) {
    return vec3(1.0);
}
#endif

// The direct light of a directional, point or spot light. The light of a point or spot light fades with its distance and, for a spot, toward the edge of its cone, or for a point light with a profile by the share of its peak intensity that the profile sends toward the surface. The shadows of a light that casts them, or its baked shadows where it casts none, and its contact shadows hold it back by the intensity of its shadows, and its highlights are as wide as its source makes them. The stage reads the shadows of the sun before its lights, and only the programs of a view where a point or spot light casts a shadow read the shadows of those lights.
vec3 haylen_light_direct(int index, vec4 direction, HaylenLobes lobes, vec3 n, vec3 v, vec3 p, vec3 surface_normal, float masked) {
    int type = haylen_light_type(direction);
    bool sun = type == 0;
    vec4 extra = haylen_light_extra(index);
    vec4 light_color = haylen_light_color(index);
    vec3 l = -direction.xyz;
    vec3 to_light = l;
    float distance = 1.0;
    float fade = 1.0;
    float width = extra.x;
    if (!sun) {
        vec4 place = haylen_light_position(index);
        to_light = place.xyz - p;
        distance = length(to_light);
        l = to_light / max(distance, 0.0001);
        fade = haylen_fade_with_distance(distance, place.w);
        width = floor((extra.w + 0.5) / 4.0) * 0.0005 / max(distance, 0.0001);
        if (type == 2) {
            float along = clamp((dot(-l, direction.xyz) - extra.x) * extra.y, 0.0, 1.0);
            fade *= along * along;
        }
    }

    haylen_widen_lobes(lobes, width);
    vec3 color = light_color.rgb;
    if (kHaylenWorldEffects) {
        if (type == 1 && extra.x > 0.5) {
            fade *= haylen_light_profile(int(extra.x + 0.5) - 1, -l, direction.xyz, extra.y);
        }
        color *= haylen_light_cookie(direction, p);
    }
    vec3 kept = vec3(masked);
#ifdef HAYLEN_SHADOWS
    int shadow = haylen_receives_shadows() ? int(extra.z + 0.5) - 1 : -1;
    if (shadow >= 0 && fade > 0.0) {
        if (sun) {
            kept = mix(vec3(masked), haylen_sun_share.rgb, haylen_sun_share.a);
        }
        if (kHaylenLampShadows) {
            if (!sun) {
                shadow += type == 1 ? haylen_shadow_face(to_light) : 0;
                kept = haylen_sample_shadow(shadow, p, surface_normal, l, distance);
            }
        }
    }
#endif
#ifdef HAYLEN_OCCLUSION
    kept *= haylen_contact_share(index);
#endif
    vec3 shaded = fade * mix(vec3(1.0), kept, light_color.a);
#ifdef HAYLEN_LAYERS
    if (lobes.shading == kHaylenShadingShadowOnly) {
        haylen_gather_shadow(dot(n, l), color, fade, shaded);
        return vec3(0.0);
    }
#endif
    vec3 lit = haylen_direct_light(lobes, n, v, l, color, shaded);
#ifdef HAYLEN_LAYERS
    // The light behind a scattering surface passes through it whatever shadow its own body casts, over the thickness that the shadows of the light measure.
    if (fade > 0.0 && dot(n, l) < 0.0 && max(max(lobes.scatter_color.r, lobes.scatter_color.g), lobes.scatter_color.b) > 0.0) {
        float through = lobes.scatter_thickness;
#ifdef HAYLEN_SHADOWS
        if (shadow >= 0) {
            through = max(through, sun ? haylen_sun_shadow_thickness(shadow, p) : haylen_shadow_thickness(shadow, p));
        }
#endif
        lit += haylen_scatter_through(lobes, n, v, l, through) * (color * fade);
    }
#endif
    return lit;
}

#ifndef HAYLEN_TRANSMISSION
// What the decals of a point change of a lit surface: its base color in linear light, its metallic share, its roughness, its normal, its occlusion and its emission.
struct HaylenDecalSurface {
    vec3 base_color;
    float metallic;
    float roughness;
    vec3 normal;
    float occlusion;
    vec3 emission;
};

// A texture of a decal at a place of its picture with the change of that place across a pixel, held half a texel of its mip level inside the region of the decal, so the pictures next to it in a sheet never bleed into its edges.
vec4 haylen_decal_texel(float layer, vec2 place, vec2 across, vec2 down, vec4 region) {
    vec2 size = vec2(textureSize(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), 0).xy);
    vec2 spread = max(abs(across), abs(down)) * size;
    vec2 margin = min(vec2(max(max(spread.x, spread.y), 1.0) * 0.5) / size, region.zw * 0.5);
    vec2 held = clamp(place, region.xy + margin, region.xy + region.zw - margin);
    return textureGrad(sampler2DArray(haylen_decal_layers, haylen_linear_sampler), vec3(held, layer - 1.0), across, down);
}

// Two whole numbers of a record of a decal, the first below 256 and the second above it.
vec2 haylen_decal_pair(float packed_pair) {
    float high = floor(packed_pair / 256.0);
    return vec2(packed_pair - high * 256.0, high);
}

// One decal over a point of the surface. Its record takes the places of two lights: the three rows that take a point of the world into its box, whose sides lie at 0.5 from its middle, its color with the share by which it covers, its emission with the scale of its normals, its region of its textures, the cosine of its largest angle with the scale of its fade and the lower and upper 16 of its layers, and its metallic share and roughness, below 0 for a share that the surface keeps, with the layers of its base color and normal texture in one number and those of its other two in the last one, which adds 65536 for a decal that leaves the base color of the surface.
void haylen_apply_decal(int record, vec3 p, vec3 across, vec3 down, vec3 surface_normal, inout HaylenDecalSurface s) {
    vec4 limits = haylen_light(record + 1, 2);
    vec4 row_z = haylen_light(record, 2);
    vec3 backward = normalize(row_z.xyz);
    float facing = clamp((dot(surface_normal, backward) - limits.x) * limits.y, 0.0, 1.0);
    if (facing <= 0.0 || !haylen_layers_reach(limits.zw)) {
        return;
    }

    vec4 row_x = haylen_light(record, 0);
    vec4 row_y = haylen_light(record, 1);
    vec4 point = vec4(p, 1.0);
    vec3 local = vec3(dot(row_x, point), dot(row_y, point), dot(row_z, point));
    if (any(greaterThan(abs(local), vec3(0.5)))) {
        return;
    }

    vec4 region = haylen_light(record + 1, 1);
    vec4 flipped = vec4(region.zw, -region.zw);
    vec2 place = region.xy + vec2(local.x + 0.5, 0.5 - local.y) * region.zw;
    vec2 place_across = vec2(dot(row_x.xyz, across), dot(row_y.xyz, across)) * flipped.xw;
    vec2 place_down = vec2(dot(row_x.xyz, down), dot(row_y.xyz, down)) * flipped.xw;

    vec4 color = haylen_light(record, 3);
    vec4 emission = haylen_light(record + 1, 0);
    vec4 shares = haylen_light(record + 1, 3);
    vec2 first_layers = haylen_decal_pair(shares.z);
    bool covers = shares.w < 65536.0;
    vec2 last_layers = haylen_decal_pair(covers ? shares.w : shares.w - 65536.0);
    vec3 base = color.rgb;
    float share = color.a * facing;
    if (first_layers.x > 0.5) {
        vec4 texel = haylen_decal_texel(first_layers.x, place, place_across, place_down, region);
        base *= haylen_decode_srgb(clamp(texel.rgb / max(texel.a, 1.0 / 255.0), 0.0, 1.0));
        share *= texel.a;
    }

    if (share <= 0.0) {
        return;
    }

    float metallic = shares.x;
    float roughness = shares.y;
    float occlusion = 1.0;
    if (last_layers.x > 0.5) {
        vec3 texel = haylen_decal_texel(last_layers.x, place, place_across, place_down, region).rgb;
        occlusion = texel.r;
        roughness *= texel.g;
        metallic *= texel.b;
    }

    vec3 emitted = emission.rgb;
    if (last_layers.y > 0.5) {
        emitted *= haylen_decode_srgb(haylen_decal_texel(last_layers.y, place, place_across, place_down, region).rgb);
    }

    // The picture lies flat on the surface of the mesh, with its width and its height turned into the plane of the surface, so its normals take the place of the ones that the material tilts.
    if (first_layers.y > 0.5) {
        vec2 tilt = haylen_decal_texel(first_layers.y, place, place_across, place_down, region).rg * 2.0 - 1.0;
        float height = sqrt(max(1.0 - dot(tilt, tilt), 0.0));
        vec3 right = normalize(row_x.xyz);
        vec3 up = normalize(row_y.xyz);
        right -= surface_normal * dot(surface_normal, right);
        up -= surface_normal * dot(surface_normal, up);
        vec3 tilted = (right * tilt.x + up * tilt.y) * emission.a + surface_normal * max(height, 1e-3);
        s.normal = normalize(mix(s.normal, normalize(tilted), share));
    }

    if (covers) {
        s.base_color = mix(s.base_color, base, share);
        s.emission *= 1.0 - share;
    }
    s.metallic = metallic < 0.0 ? s.metallic : mix(s.metallic, metallic, share);
    s.roughness = roughness < 0.0 ? s.roughness : mix(s.roughness, roughness, share);
    s.occlusion = mix(s.occlusion, covers ? occlusion : s.occlusion * occlusion, share);
    s.emission += emitted * share;
}

// Lays the decals of the cluster of the point over the surface, in their order, which the list of the cluster keeps after its lights. The change of the point across a pixel comes from the caller, since the lookups of a decal lie past branches that differ between pixels.
void haylen_apply_decals(vec3 p, vec3 across, vec3 down, vec3 surface_normal, inout HaylenDecalSurface s) {
    if (haylen_screen_light.y < 0.5) {
        return;
    }

    int cluster = haylen_find_cluster(dot(haylen_depth_row, vec4(p, 1.0)));
    if (cluster < 0) {
        return;
    }

    int lights = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
    int decals = int(haylen_screen_light.y + 0.5);
    int first = int(haylen_cluster_word(cluster * 2));
    int count = int(haylen_cluster_word(cluster * 2 + 1));
    int start = haylen_find_entry(first, count, lights);
    for (int index = 0; index < 256; ++index) {
        if (start + index >= count) {
            break;
        }

        // The reflection probes of the cluster follow its decals in the list.
        int decal = haylen_cluster_entry(first + start + index) - lights;
        if (decal >= decals) {
            break;
        }

        haylen_apply_decal(lights + decal * 2, p, across, down, surface_normal, s);
    }
}
#endif

@include_block haylen_light_grids3d

#ifndef HAYLEN_SIMPLE
// The light that a level of a probe holds along a direction. The levels lie as mip levels do in a page: the first at the corner of the probe, and each smaller one to the right of it, under the one before. Every level keeps a border of one texel that holds what lies past its edges, so the lookup blends across the folds of the octahedron.
vec3 haylen_probe_level(vec4 corner, vec2 place, float level) {
    float side = corner.z * exp2(-level);
    vec2 start = level < 0.5 ? vec2(0.0) : vec2(corner.z, corner.z - 2.0 * side);
    vec2 texel = corner.xy + start + 1.0 + place * (side - 2.0);
    vec2 size = vec2(textureSize(sampler2DArray(haylen_light_layers, haylen_linear_sampler), 0).xy);
    return textureLod(sampler2DArray(haylen_light_layers, haylen_linear_sampler), vec3(texel / size, corner.w), 0.0).rgb;
}

// What one reflection probe mirrors toward a point along a direction at a roughness, with the share of the light that it takes in its alpha. Its records take the places of two lights: its box as `haylen_place_box` reads it, its place in a page in texels with the side of its first level and its layer, the place of its capture in its box with its intensity, the count of its levels less 1 with 1 where its box bends the directions, and its layers. The box takes the reflected ray to the wall that it hits, and the probe shows what its capture sees there, so the reflection of a room stays where its walls stand.
vec4 haylen_read_probe(int record, vec3 p, vec3 direction, float roughness) {
    vec4 settings = haylen_light(record + 1, 2);
    if (!haylen_layers_reach(settings.zw)) {
        return vec4(0.0);
    }

    vec4 placed = haylen_place_box(record, p);
    if (placed.w <= 0.0) {
        return vec4(0.0);
    }

    vec4 capture = haylen_light(record + 1, 1);
    vec3 seen = direction;
    if (settings.y > 0.5) {
        vec3 across = haylen_light(record, 0).xyz;
        vec3 up = haylen_light(record, 1).xyz;
        vec3 back = haylen_light(record, 2).xyz;
        vec3 box = haylen_light(record, 3).xyz;
        vec3 ray = vec3(dot(across, direction), dot(up, direction), dot(back, direction));
        vec3 safe = vec3(abs(ray.x) < 1e-6 ? 1e-6 : ray.x, abs(ray.y) < 1e-6 ? 1e-6 : ray.y, abs(ray.z) < 1e-6 ? 1e-6 : ray.z);
        vec3 walls = (vec3(safe.x > 0.0 ? box.x : -box.x, safe.y > 0.0 ? box.y : -box.y, safe.z > 0.0 ? box.z : -box.z) - placed.xyz) / safe;
        vec3 hit = placed.xyz + ray * min(walls.x, min(walls.y, walls.z)) - capture.xyz;
        seen = normalize(across * hit.x + up * hit.y + back * hit.z);
    }

    vec4 corner = haylen_light(record + 1, 0);
    vec2 place = haylen_probe_place(seen);
    float level = clamp(roughness, 0.0, 1.0) * settings.x;
    float lower = floor(level);
    vec3 light = haylen_probe_level(corner, place, lower);
    if (level > lower) {
        light = mix(light, haylen_probe_level(corner, place, lower + 1.0), level - lower);
    }
    return vec4(light * capture.w, placed.w);
}

// The light that the reflection probes around a point mirror along a direction at a roughness, with the share that they leave to the sky in its alpha. The probes of the cluster of the point follow its decals in the list in the order of their priority, and each one takes its share of what those before it left.
vec4 haylen_probe_light(vec3 p, vec3 direction, float roughness) {
    vec4 gathered = vec4(0.0, 0.0, 0.0, 1.0);
    int cluster = haylen_environment.w > 0.5 ? haylen_find_cluster(dot(haylen_depth_row, vec4(p, 1.0))) : -1;
    if (cluster < 0) {
        return gathered;
    }

    int lights = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
    int decals = int(haylen_screen_light.y + 0.5);
    int first = int(haylen_cluster_word(cluster * 2));
    int count = int(haylen_cluster_word(cluster * 2 + 1));
    int start = haylen_find_entry(first, count, lights + decals);
    int probes = int(haylen_environment.w + 0.5);
    for (int index = 0; index < 32; ++index) {
        if (start + index >= count || gathered.a < 0.004) {
            break;
        }

        // The grids of light probes of the cluster follow its reflection probes in the list.
        int probe = haylen_cluster_entry(first + start + index) - lights - decals;
        if (probe >= probes) {
            break;
        }

        vec4 found = haylen_read_probe(lights + (decals + probe) * 2, p, direction, roughness);
        gathered = vec4(gathered.rgb + found.rgb * (found.a * gathered.a), gathered.a * (1.0 - found.a));
    }
    return gathered;
}

// The light of the sky along a direction, as the illuminance of a sky of its radiance, with the reflection probes around the point in front of it.
vec3 haylen_cover_sky(vec3 sky, vec3 p, vec3 direction, float roughness) {
    vec4 probes = haylen_probe_light(p, direction, roughness);
    return sky * probes.a + probes.rgb * kHaylenPi;
}
#endif

// The color of an ambient or hemisphere light, which acts as a sky around the surface, seen when looking along a direction: the color of an ambient light from every side, and the color of the side of the sky of a hemisphere light that the direction points to, blended across the horizon.
vec3 haylen_sky_color(int index, vec3 facing) {
    vec4 direction = haylen_light_direction(index);
    vec3 color = haylen_light_color(index).rgb;
    if (haylen_light_type(direction) == 3) {
        return color;
    }
    return mix(haylen_light_extra(index).rgb, color, 0.5 - 0.5 * dot(facing, direction.xyz));
}

#ifdef HAYLEN_BAKED_SHADOWS
// The light of the surface: the direct light of each light without a position and of each light of the cluster of the pixel, which the shadows of a light that casts them hold back, and the light of the ambient and hemisphere lights, which act as a sky of their colors around the surface, whose diffuse light the occlusion darkens, since it comes from every side, and whose reflection it darkens by the narrower share that a surface reflects the sky from. A hemisphere light reflects the color of the side of its sky that the reflection of the view points to, turned toward the normal as the roughness spreads the reflection. With the layers, the sky also lights the diffuse light that passes from behind, the sheen and the clear coat, whose reflection takes the sky alone, and a stretched highlight reflects the sky along the normal that its stretch bends. A light lights only the instances that share a layer with it, and the lights that take light away leave the surface black at the darkest.
vec3 haylen_light_surface(vec3 n, vec3 v, vec3 p, vec3 surface_normal, vec3 base, float metallic, float roughness, float occlusion, float transmission, float ior, HaylenLayers layers, vec4 baked_light, vec4 reflection) {
    HaylenLobes lobes = haylen_make_lobes(n, v, base, metallic, roughness, transmission, ior, layers);
    float n_dot_v = max(dot(n, v), 0.0001);
    vec3 facing = n;
#ifdef HAYLEN_LAYERS
    if (lobes.anisotropy > 0.0) {
        vec3 bent_tangent = cross(lobes.across, v);
        vec3 bent_normal = cross(bent_tangent, lobes.across);
        float bend = 1.0 - lobes.anisotropy * (1.0 - roughness);
        bend *= bend;
        facing = normalize(mix(bent_normal, n, bend * bend));
    }
    vec3 coat_reflected = normalize(mix(reflect(-v, lobes.clearcoat_normal), lobes.clearcoat_normal, lobes.clearcoat_alpha));
    vec3 coat_sky = vec3(0.0);
    vec3 behind = vec3(0.0);
    // A retroreflective base reflects the sky back along the view.
    vec3 retro_reflected = normalize(mix(v, facing, lobes.alpha));
    vec3 retro_sky = vec3(0.0);
#endif
    vec3 reflected = normalize(mix(reflect(-v, facing), facing, lobes.alpha));
    vec3 direct = vec3(0.0);
    vec3 ambient = vec3(0.0);
    vec3 sky = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);

    // The lights without a position come first and those of the cluster of the pixel after them, in one loop, so the program holds the light of each once.
    int cluster = haylen_find_cluster(dot(haylen_depth_row, vec4(p, 1.0)));
    int first = cluster >= 0 ? int(haylen_cluster_word(cluster * 2)) : 0;
    int lights = count + (cluster >= 0 ? int(haylen_cluster_word(cluster * 2 + 1)) : 0);
    int known = int(haylen_light_counts.x + haylen_light_counts.y + 0.5);
    for (int index = 0; index < 4096; ++index) {
        if (index >= lights) {
            break;
        }

        // The decals of the cluster follow its lights in the list.
        int light = index < count ? index : haylen_cluster_entry(first + index - count);
        if (light >= known) {
            break;
        }

        vec4 direction = haylen_light_direction(light);
        vec4 details = haylen_light_details(direction);
        if (!haylen_layers_reach(details.yz)) {
            continue;
        }

        int type = haylen_light_type(direction);
        lobes.highlight = details.x;
        if (type < 3) {
            direct += haylen_light_direct(light, direction, lobes, n, v, p, surface_normal, haylen_masked_share(details));
        } else if (type >= 5) {
            if (kHaylenWorldEffects) {
                direct += haylen_light_area(light, lobes, n, v, p);
            }
        } else {
            ambient += haylen_sky_color(light, n);
#ifndef HAYLEN_SIMPLE
            sky += haylen_sky_color(light, reflected) * details.x;
#endif
#ifdef HAYLEN_LAYERS
            coat_sky += haylen_sky_color(light, coat_reflected) * details.x;
            behind += haylen_sky_color(light, -n);
            if (lobes.retroreflection > 0.0) {
                retro_sky += haylen_sky_color(light, retro_reflected) * details.x;
            }
#endif
        }
    }

    // The environment adds the illuminance of its ambient light and the light of its sky along the reflection, filtered at the roughness of the reflection, which the accumulation of the sky keeps as the illuminance of a sky of that radiance.
    if (haylen_environment.x > 0.0 || haylen_environment.z > 0.0) {
        ambient += haylen_environment_irradiance(n);
#ifndef HAYLEN_SIMPLE
        sky += haylen_environment_light(reflected, roughness) * kHaylenPi;
#endif
#ifdef HAYLEN_LAYERS
        coat_sky += haylen_environment_light(coat_reflected, layers.clearcoat_roughness) * kHaylenPi;
        behind += haylen_environment_irradiance(-n);
        if (lobes.retroreflection > 0.0) {
            retro_sky += haylen_environment_light(retro_reflected, roughness) * kHaylenPi;
        }
#endif
    }
#ifndef HAYLEN_SIMPLE
    if (kHaylenWorldEffects) {
        if (haylen_environment.w > 0.5) {
            sky = haylen_cover_sky(sky, p, reflected, roughness);
#ifdef HAYLEN_LAYERS
            coat_sky = haylen_cover_sky(coat_sky, p, coat_reflected, layers.clearcoat_roughness);
            if (lobes.retroreflection > 0.0) {
                retro_sky = haylen_cover_sky(retro_sky, p, retro_reflected, roughness);
            }
#endif
        }
    }
#endif

    // The light of the probes around the point takes the place of the ambient light by the share of their grids.
    if (kHaylenWorldEffects) {
        if (haylen_screen_light.z > 0.5) {
            vec3 probes_front;
            vec3 probes_back;
            float left = haylen_grid_light(cluster, p, surface_normal, n, probes_front, probes_back);
            ambient = ambient * left + probes_front;
#ifdef HAYLEN_LAYERS
            behind = behind * left + probes_back;
#endif
        }
    }

#ifdef HAYLEN_OCCLUSION
    occlusion *= mix(1.0, haylen_screen_shares().r, haylen_screen_light.x);
#endif
    // A sky that gives a surface facing it the illuminance E has the radiance E / pi in every direction. The light that a light map baked takes the place of the light of the sky by its share.
    ambient = mix(ambient, baked_light.rgb, baked_light.a);
    vec3 diffuse_light = ambient * occlusion;
#ifdef HAYLEN_LAYERS
    // The light of the sky reaches the shadows of the lights too, so it lightens them, and the occlusion of the screen darkens it.
    if (lobes.shading == kHaylenShadingShadowOnly) {
        haylen_shadow_light += vec2(dot(ambient, kHaylenShadowWeights), dot(diffuse_light, kHaylenShadowWeights));
        return vec3(0.0);
    }
#endif
#ifdef HAYLEN_SIMPLE
    // A simple surface takes the light from every side by its diffuse share alone, with the indirect light that the screen found.
#ifdef HAYLEN_OCCLUSION
    vec4 gathered = haylen_screen_texel(haylen_view_indirect, min(ivec2(gl_FragCoord.xy), haylen_screen_last(haylen_view_indirect)));
    diffuse_light = diffuse_light * (1.0 - gathered.a) + gathered.rgb;
#endif
    return max(direct + lobes.diffuse_color / kHaylenPi * diffuse_light, vec3(0.0));
#else
    vec3 mirrored = sky / kHaylenPi * haylen_occlude_reflection(n_dot_v, roughness, occlusion);

    // A normal that a normal texture tilts reflects some directions from under the surface of the mesh, where no light of the sky comes from, so the reflection fades as it dips under the horizon of the mesh.
    float horizon = clamp(1.0 + dot(reflected, surface_normal), 0.0, 1.0);
    mirrored *= horizon * horizon;
#ifdef HAYLEN_OCCLUSION
    // The indirect light of the screen adds the light it found and keeps the light of the sky for the share of its rays that found nothing, and the reflections of the screen replace the reflection of the sky by the share they found. An image of one texel gives its texel to every pixel.
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 bounced = haylen_screen_texel(haylen_view_indirect, min(pixel, haylen_screen_last(haylen_view_indirect)));
    vec4 found = haylen_screen_texel(haylen_view_reflections, min(pixel, haylen_screen_last(haylen_view_reflections)));
    diffuse_light = diffuse_light * (1.0 - bounced.a) + bounced.rgb;
    mirrored = mirrored * (1.0 - found.a) + found.rgb;
#endif
    mirrored = mix(mirrored, reflection.rgb, reflection.a);

    // The light of the sky that the reflection takes leaves the diffuse light the rest.
    vec3 left = 1.0 - lobes.reflected_share;
#ifndef HAYLEN_LAYERS
    return max(direct + lobes.diffuse_color / kHaylenPi * diffuse_light * left + mirrored * lobes.reflected_share, vec3(0.0));
#else
    // The retroreflection takes the share of its base from the sky back along the view, which the reflections of the screen never find.
    if (lobes.retroreflection > 0.0) {
        float retro_horizon = clamp(1.0 + dot(retro_reflected, surface_normal), 0.0, 1.0);
        vec3 retro_mirrored = retro_sky / kHaylenPi * haylen_occlude_reflection(n_dot_v, roughness, occlusion) * (retro_horizon * retro_horizon);
        mirrored = mix(mirrored, retro_mirrored, lobes.retroreflection);
    }
    vec3 scattered = (lobes.diffuse_color + lobes.scatter_color) / kHaylenPi * diffuse_light;
    vec3 sky_through = lobes.scatter_color * exp(-lobes.scatter_thickness / lobes.scatter_radius) / kHaylenPi * behind * occlusion;
    vec3 under = (scattered + sky_through + lobes.transmitted_color / kHaylenPi * behind * occlusion) * left + mirrored * lobes.reflected_share;
    under = under * lobes.sheen_cover + lobes.sheen_color * lobes.sheen_share / kHaylenPi * diffuse_light;
    float coat_n_dot_v = max(dot(lobes.clearcoat_normal, v), 0.0001);
    vec2 coat_share = haylen_reflect_sky(coat_n_dot_v, layers.clearcoat_roughness);
    float coat_horizon = clamp(1.0 + dot(coat_reflected, surface_normal), 0.0, 1.0);
    vec3 coat = coat_sky / kHaylenPi * haylen_occlude_reflection(coat_n_dot_v, layers.clearcoat_roughness, occlusion) * (coat_horizon * coat_horizon * layers.clearcoat * (0.04 * coat_share.x + coat_share.y));
    return max(direct + under * lobes.clearcoat_cover + coat, vec3(0.0));
#endif
#endif
}
#endif

// The light of the sky that reaches a point from a direction, the radiance E / pi of the ambient and hemisphere lights of the view with the sharp sky of its environment, behind the reflection probes around the point, which shows behind a transmissive surface where its light comes from outside the view.
vec3 haylen_sky_light(vec3 p, vec3 direction) {
    vec3 sky = vec3(0.0);
    int count = int(haylen_light_counts.x + 0.5);
    for (int index = 0; index < 2048; ++index) {
        if (index >= count) {
            break;
        }

        vec4 light_direction = haylen_light_direction(index);
        if (haylen_light_type(light_direction) != 0 && haylen_layers_reach(haylen_light_details(light_direction).yz)) {
            sky += haylen_sky_color(index, direction);
        }
    }
    vec3 light = max(sky, vec3(0.0)) / kHaylenPi + haylen_environment_light(direction, 0.0);
#ifndef HAYLEN_SIMPLE
    vec4 probes = haylen_probe_light(p, direction, 0.0);
    light = light * probes.a + probes.rgb;
#endif
    return light;
}
#endif

#ifdef HAYLEN_TRANSMISSION
// The share of the half size of the view, from its edges inward, over which the light that a transmissive surface bends turns at most from the copy of the light of the view to the light of the sky, so what bends out of the view never ends at a hard line.
const float kHaylenTransmissionEdge = 0.1;

// Where the light that leaves the volume of a transmissive surface meets the scene, as a point, or as a direction with a w of 0: on the plane that faces the camera at the distance whose reciprocal the scene gives, inside the volume where the scene lies closer than the point where the light leaves, as the floor of a pool does, and along the light where nothing lies or the light runs away from the plane. The distance that the light crossed inside the volume comes back in `crossed`.
vec4 haylen_transmission_hit(vec3 p, vec3 inside, float chord, vec3 exit_point, vec3 leaving, float scene_inverse, out float crossed) {
    float exit_depth = dot(haylen_transmission_depth_row, vec4(exit_point, 1.0));
    if (exit_depth * scene_inverse > 1.0) {
        float entry_depth = dot(haylen_transmission_depth_row, vec4(p, 1.0));
        float inside_along = max(dot(haylen_transmission_depth_row.xyz, inside), 1e-4);
        crossed = clamp((1.0 - entry_depth * scene_inverse) / (inside_along * scene_inverse), 0.0, chord);
        return vec4(p + inside * crossed, 1.0);
    }

    crossed = chord;
    float along = dot(haylen_transmission_depth_row.xyz, leaving) * scene_inverse;
    if (along <= 0.0) {
        return vec4(leaving, 0.0);
    }
    return vec4(exit_point * along + leaving * (1.0 - exit_depth * scene_inverse), along);
}

// The point of the copy of the light of the view, from 0 to 1, where a point or a direction of the world shows, with the share of the copy it takes in its third number: 1 inside the view, fading to 0 at its edges and behind the camera. The fade is no wider than the light moved on the screen, so light that passes straight shows the copy up to the last pixel.
vec3 haylen_transmission_place(vec4 hit) {
    vec4 clip = haylen_transmission_view_projection * hit;
    vec2 device = clip.xy / max(clip.w, 1e-6);
    device.y = -device.y;
    vec2 moved = abs(device - (gl_FragCoord.xy / haylen_transmission_pixels.xy * 2.0 - 1.0));
    float edge = clamp(max(moved.x, moved.y), 1e-4, kHaylenTransmissionEdge);
    float inside_view = clamp((1.0 - max(abs(device.x), abs(device.y))) / edge, 0.0, 1.0);
    return vec3(device * 0.5 + 0.5, clip.w > 0.0 ? inside_view : 0.0);
}

// 1 over the distance of the opaque scene in the pixel of the depth of the G-buffer at a place of the view, or 0, as far as the sky, at a place outside the view.
float haylen_transmission_scene(vec3 place, vec4 depth_numbers) {
    ivec2 last = ivec2(haylen_transmission_pixels.xy) - 1;
    ivec2 texel = clamp(ivec2(place.xy * haylen_transmission_pixels.xy), ivec2(0), last);
    float scene = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, texel), depth_numbers);
    return place.z > 0.0 ? scene : 0.0;
}

// 1 over the distance of the opaque scene at a place of the view, blended between the four pixels around it, which follows a floor or a wall seen at any angle without steps, since 1 over the distance changes linearly across the screen on a flat surface. The scale is how many pixels the light moves for a step of 1 over the distance. Where the four distances move it by more than a pixel, they belong to more than one object, and the one nearest to `reached` stays alone.
float haylen_transmission_surface(vec2 place, float reached, float scale, vec4 depth_numbers) {
    vec2 texel = place * haylen_transmission_pixels.xy - 0.5;
    vec2 corner = floor(texel);
    vec2 weight = texel - corner;
    ivec2 last = ivec2(haylen_transmission_pixels.xy) - 1;
    ivec2 first = clamp(ivec2(corner), ivec2(0), last);
    ivec2 second = clamp(ivec2(corner) + 1, ivec2(0), last);
    float top_left = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, first), depth_numbers);
    float top_right = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, ivec2(second.x, first.y)), depth_numbers);
    float bottom_left = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, ivec2(first.x, second.y)), depth_numbers);
    float bottom_right = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, second), depth_numbers);

    float nearest = max(max(top_left, top_right), max(bottom_left, bottom_right));
    float farthest = min(min(top_left, top_right), min(bottom_left, bottom_right));
    if ((nearest - farthest) * scale > 1.0) {
        float top = abs(top_left - reached) < abs(top_right - reached) ? top_left : top_right;
        float bottom = abs(bottom_left - reached) < abs(bottom_right - reached) ? bottom_left : bottom_right;
        return abs(top - reached) < abs(bottom - reached) ? top : bottom;
    }
    return mix(mix(top_left, top_right, weight.x), mix(bottom_left, bottom_right, weight.x), weight.y);
}

// 1 over the farthest distance at which the light that left the volume still shows in the view, or 0 where it stays in the view out to the sky.
float haylen_transmission_end(vec3 exit_point, vec3 leaving) {
    float exit_inverse = 1.0 / dot(haylen_transmission_depth_row, vec4(exit_point, 1.0));
    float along = dot(haylen_transmission_depth_row.xyz, leaving);
    if (along <= 0.0) {
        return exit_inverse;
    }

    vec4 far_clip = haylen_transmission_view_projection * vec4(leaving, 0.0);
    vec4 exit_clip = haylen_transmission_view_projection * vec4(exit_point, 1.0) * (along * exit_inverse);
    vec4 far_sides = far_clip.wwww + vec4(far_clip.xy, -far_clip.xy);
    vec4 exit_sides = exit_clip.wwww + vec4(exit_clip.xy, -exit_clip.xy);
    vec4 crossings = -far_sides / max(exit_sides - far_sides, vec4(1e-6));
    crossings *= step(far_sides, vec4(0.0)) * step(vec4(0.0), exit_sides);
    return exit_inverse * clamp(max(max(crossings.x, crossings.y), max(crossings.z, crossings.w)), 0.0, 1.0);
}

// The most steps of the search along the light behind a transmissive surface, and the pixels of the view that a step crosses where fewer reach the end.
const int kHaylenTransmissionSteps = 8;
const float kHaylenTransmissionStride = 4.0;

// 1 over the distance at which the light through a transmissive surface meets the scene. The search follows the light on the screen from the surface out, in steps of 1 over the distance, which cross the screen evenly. Within each step the light may meet a slanted surface that both ends of the step see, where the lines between their distances cross, or the object of either end, at its own distance. It meets it only where the scene at that place lies as far as the light does there, within a pixel, so a distance between two objects never counts. Light that passes behind an object goes on, and where it never shows again, it takes what lies beside that object at its distance.
float haylen_transmission_reach(vec3 p, vec3 inside, float chord, vec3 exit_point, vec3 leaving, float scene, vec4 depth_numbers) {
    float crossed = 0.0;
    float start = 1.0 / dot(haylen_transmission_depth_row, vec4(p, 1.0));
    float end = haylen_transmission_end(exit_point, leaving);
    float exit_inverse = 1.0 / dot(haylen_transmission_depth_row, vec4(exit_point, 1.0));
    vec2 own_place = gl_FragCoord.xy / haylen_transmission_pixels.xy;
    vec2 exit_place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, exit_inverse, crossed)).xy;
    vec2 end_place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, end, crossed)).xy;
    float path = length((exit_place - own_place) * haylen_transmission_pixels.xy) + length((end_place - exit_place) * haylen_transmission_pixels.xy);
    if (path < 0.5) {
        return scene;
    }

    float steps = clamp(ceil(path / kHaylenTransmissionStride), 1.0, float(kHaylenTransmissionSteps));
    float light = start;
    vec2 light_place = own_place;
    float beside = -1.0;

    // The candidate that the scene confirmed, with its place on the view and its scale, where a negative one is none.
    float reached = -1.0;
    float scale = 0.0;
    vec3 place = vec3(0.0);
    for (int index = 1; index <= kHaylenTransmissionSteps; ++index) {
        if (float(index) > steps || reached >= 0.0) {
            break;
        }

        float next_light = mix(start, end, float(index) / steps);
        vec3 next_place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, next_light, crossed));
        float next_scene = haylen_transmission_scene(next_place, depth_numbers);
        scale = length((next_place.xy - light_place) * haylen_transmission_pixels.xy) / max(light - next_light, 1e-9);
        if (light >= scene) {
            bool passed = next_light <= next_scene;
            float between = (light * (next_scene - next_light) + next_light * (light - scene)) / max(next_scene - next_light + light - scene, 1e-9);
            vec3 candidates = vec3(passed ? between : -1.0, passed && next_scene <= light ? next_scene : -1.0, scene >= next_light ? scene : -1.0);
            for (int choice = 0; choice < 3; ++choice) {
                float candidate = candidates[choice];
                if (candidate >= 0.0 && reached < 0.0) {
                    place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, candidate, crossed));
                    reached = abs(haylen_transmission_scene(place, depth_numbers) - candidate) * scale <= 1.0 ? candidate : -1.0;
                }
            }

            if (passed && reached < 0.0 && beside < 0.0) {
                beside = next_scene;
            }
        }

        light = next_light;
        light_place = next_place.xy;
        scene = next_scene;
    }

    if (reached < 0.0) {
        return beside >= 0.0 ? beside : scene;
    }

    // The distance of the surface moves the place by less than a pixel, which at the edge of an object lands on the other side of it, where the light takes what that side shows.
    float surface = haylen_transmission_surface(place.xy, reached, scale, depth_numbers);
    place = haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, surface, crossed));
    float shown = haylen_transmission_scene(place, depth_numbers);
    return place.z > 0.0 && abs(shown - surface) * scale > 1.0 ? shown : surface;
}

// How the ray of the view bends into the surface by an index of refraction, with its direction inside the volume, the distance to where it leaves the volume and the direction in which it leaves.
void haylen_transmission_bend(vec3 n, vec3 v, float ior, int refraction, float thickness, out vec3 inside, out float chord, out vec3 leaving) {
    inside = refract(-v, n, 1.0 / ior);
    float entering = max(-dot(n, inside), 1e-4);
    chord = 0.0;
    leaving = -v;
    if (thickness > 0.0 && refraction == kHaylenRefractionSphere) {
        // Where the rounding of a grazing ray would leave no light, the light leaves along the sphere, the limit of the exact ray.
        chord = thickness * entering;
        vec3 exit_normal = normalize(inside * chord + n * (thickness * 0.5));
        float cosine = dot(inside, exit_normal);
        float k = max(1.0 - ior * ior * (1.0 - cosine * cosine), 0.0);
        leaving = normalize(ior * inside + (sqrt(k) - ior * cosine) * exit_normal);
    } else if (thickness > 0.0 && refraction == kHaylenRefractionPlanar) {
        chord = thickness / entering;
    }
}

// The pixel of the view where the light that crossed the volume shows on the plane that faces the camera at the distance whose reciprocal the scene gives.
vec2 haylen_transmission_guess(vec3 p, vec3 inside, float chord, vec3 leaving, float scene) {
    float crossed = 0.0;
    return haylen_transmission_place(haylen_transmission_hit(p, inside, chord, p + inside * chord, leaving, scene, crossed)).xy * haylen_transmission_pixels.xy;
}

// How many pixels of the view the light moves from one pixel of the surface to the next, from its whole movement and the one that it has at the distance of this pixel alone. The rest comes from the distances of the scene behind the two pixels: a slanted wall moves the light by less than a pixel, and more means two objects, whose edge does not shrink what the glass shows.
float haylen_transmission_movement(vec2 whole, vec2 own) {
    return length(length(whole - own) > 1.0 ? own : whole);
}

// Where the light that crossed the volume of a transmissive surface shows in the copy of the light of the view, with the distance it crossed inside the volume.
vec3 haylen_transmission_target(vec3 p, vec3 inside, float chord, vec3 leaving, float scene, vec4 depth_numbers, out float crossed) {
    vec3 exit_point = p + inside * chord;
    float reached = haylen_transmission_reach(p, inside, chord, exit_point, leaving, scene, depth_numbers);
    return haylen_transmission_place(haylen_transmission_hit(p, inside, chord, exit_point, leaving, reached, crossed));
}

// The light of the copy of the light of the view at a place from 0 to 1 and a mip level, without the exposure of the view.
vec3 haylen_copied_light(vec2 place, float level) {
    vec3 copied = haylen_view_copy_lod(place, level).rgb;
    if (haylen_light_counts.z > 0.5) {
        copied = haylen_expand_light(copied);
    }
    return copied / haylen_eye.w;
}

// The light that reaches a place of the copy of the light of the view at a mip level, or the light of the sky along the direction the light leaves in, where the place lies outside the view. The copy holds what lies behind the surface through all of the fog between it and the eye, so the part of the fog in front of the surface, which `medium` holds, leaves it here and comes back once with the surface.
vec3 haylen_transmission_light(vec3 p, vec3 place, vec3 leaving, float level, vec4 medium) {
    vec3 sky = haylen_media_cover(haylen_sky_light(p, leaving), haylen_media_sky_fog(haylen_draw_ray_start(p), leaving));
    vec3 behind = mix(sky, haylen_copied_light(place.xy, level), place.z);
    return haylen_media_behind(behind, medium);
}

// The light behind a transmissive surface that passes through it. The ray of the view bends into the surface by the index of refraction and crosses the volume that the refraction describes, as thick as the thickness: a thin wall lets it through as it came, a sphere tangent to the surface at the point bends it out again where it leaves, as far from the center as it came in, so it never reflects inside, and a slab lets it out parallel to how it came in. The light that leaves meets the scene where it reaches the depth of the G-buffer on its way across the view, and the copy of the light of the view shows what lies at that point, or the light of the sky where the point lies outside the view. The copy blurs by the roughness of the material as the index of refraction spreads it, and by how far the light moves across the pixel, so a view that the volume shrinks never sparkles. A dispersion above 0 bends the red and the blue light by indices of refraction spread around the index of the surface, as the Abbe number of glTF describes, so the edges of what lies behind split into their colors. The light takes the base color, the attenuation color over the distance it crossed, and the share that the surface does not reflect.
vec3 haylen_transmit_light(vec3 n, vec3 v, vec3 p, vec3 base, float metallic, float roughness, float transmission, float ior, float dispersion, int refraction, float thickness, vec3 attenuation_color, float attenuation, vec4 depth_numbers) {
    float scene = haylen_scene_inverse_distance(haylen_view_depth_texel(haylen_nearest_sampler, ivec2(gl_FragCoord.xy)), depth_numbers);
    vec3 inside = vec3(0.0);
    float chord = 0.0;
    vec3 leaving = vec3(0.0);
    float crossed = 0.0;
    haylen_transmission_bend(n, v, ior, refraction, thickness, inside, chord, leaving);
    vec3 place = haylen_transmission_target(p, inside, chord, leaving, scene, depth_numbers, crossed);

    vec2 guess = haylen_transmission_guess(p, inside, chord, leaving, scene);
    vec2 across = haylen_transmission_guess(p + dFdx(p), inside + dFdx(inside), chord + dFdx(chord), leaving + dFdx(leaving), scene) - guess;
    vec2 down = haylen_transmission_guess(p + dFdy(p), inside + dFdy(inside), chord + dFdy(chord), leaving + dFdy(leaving), scene) - guess;
    float footprint = max(haylen_transmission_movement(dFdx(guess), across), haylen_transmission_movement(dFdy(guess), down));
    float spread = roughness * clamp(ior * 2.0 - 2.0, 0.0, 1.0);
    float level = min(max(log2(max(haylen_transmission_pixels.x, haylen_transmission_pixels.y)) * spread, log2(max(footprint, 1.0))), haylen_transmission_pixels.w - 1.0);
    vec4 medium = haylen_draw_fog(p);
    vec3 behind = haylen_transmission_light(p, place, leaving, level, medium);

    // A dispersive volume bends red less and blue more than the index of refraction, by a spread that its Abbe number sets, so the light behind it splits into its colors at the edges.
    if (dispersion > 0.0) {
        float half_spread = (ior - 1.0) * 0.025 * dispersion;
        vec3 red_inside = vec3(0.0);
        float red_chord = 0.0;
        vec3 red_leaving = vec3(0.0);
        float red_crossed = 0.0;
        haylen_transmission_bend(n, v, ior - half_spread, refraction, thickness, red_inside, red_chord, red_leaving);
        vec3 red = haylen_transmission_target(p, red_inside, red_chord, red_leaving, scene, depth_numbers, red_crossed);
        vec3 blue_inside = vec3(0.0);
        float blue_chord = 0.0;
        vec3 blue_leaving = vec3(0.0);
        float blue_crossed = 0.0;
        haylen_transmission_bend(n, v, ior + half_spread, refraction, thickness, blue_inside, blue_chord, blue_leaving);
        vec3 blue = haylen_transmission_target(p, blue_inside, blue_chord, blue_leaving, scene, depth_numbers, blue_crossed);
        behind.r = haylen_transmission_light(p, red, red_leaving, level, medium).r;
        behind.b = haylen_transmission_light(p, blue, blue_leaving, level, medium).b;
    }

    vec3 tint = attenuation > 0.0 ? pow(max(attenuation_color, vec3(1e-4)), vec3(crossed * attenuation)) : vec3(1.0);
    float reflectance = (ior - 1.0) / (ior + 1.0);
    float f0 = reflectance * reflectance;
    float fresnel = f0 + (1.0 - f0) * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 5.0);
    return behind * base * tint * (transmission * (1.0 - metallic) * (1.0 - fresnel));
}
#endif
@end
