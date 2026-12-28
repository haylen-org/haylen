// The fields of the island that its shaders read: the height of the ground, the depth of the water and the soil of each cell. Each texel holds the four bytes of one float, so the simulation hands its numbers over as they are.

// How the shaders read a field: on the quadratic spline through the nine cells around a point, which is smooth and never leaves the range of the cells, as `Grid.sample` of the scripts does.
@block island_spline
const float ISLAND_CELLS = 64.0;
const float ISLAND_CELL = 0.0125;

float island_float(vec4 texel) {
    uvec4 bytes = uvec4(texel * 255.0 + 0.5);
    return uintBitsToFloat(bytes.x | (bytes.y << 8u) | (bytes.z << 16u) | (bytes.w << 24u));
}

struct IslandPlace {
    ivec2 cell;
    vec3 across;
    vec3 down;
    vec3 across_slope;
    vec3 down_slope;
};

vec3 island_weights(float offset) {
    return vec3(0.5 * (0.5 - offset) * (0.5 - offset), 0.75 - offset * offset, 0.5 * (0.5 + offset) * (0.5 + offset));
}

vec3 island_slopes(float offset) {
    return vec3(offset - 0.5, -2.0 * offset, offset + 0.5) / ISLAND_CELL;
}

IslandPlace island_place(vec2 point) {
    vec2 place = clamp(point / ISLAND_CELL + ISLAND_CELLS * 0.5 - 0.5, vec2(1.0), vec2(ISLAND_CELLS - 2.0));
    vec2 cell = min(floor(place + 0.5), vec2(ISLAND_CELLS - 2.0));
    vec2 offset = place - cell;
    return IslandPlace(ivec2(cell), island_weights(offset.x), island_weights(offset.y), island_slopes(offset.x), island_slopes(offset.y));
}
@end

// The height of the ground at a point with its slope along x and z.
@block island_ground
layout(binding=0) uniform texture2D ground_field;
layout(binding=0) uniform sampler ground_field_sampler;

float ground_cell(ivec2 cell) {
    return island_float(texelFetch(sampler2D(ground_field, ground_field_sampler), cell, 0));
}

vec3 island_ground_at(IslandPlace place) {
    vec3 ground = vec3(0.0);
    for (int row = 0; row < 3; ++row) {
        vec3 cells = vec3(ground_cell(place.cell + ivec2(-1, row - 1)), ground_cell(place.cell + ivec2(0, row - 1)), ground_cell(place.cell + ivec2(1, row - 1)));
        float level = dot(cells, place.across);
        ground += vec3(level * place.down[row], dot(cells, place.across_slope) * place.down[row], level * place.down_slope[row]);
    }
    return ground;
}
@end

// The soil at a point: how green, how wet and how snowy it is, from 0 to 1.
@block island_soil
layout(binding=1) uniform texture2D soil_field;
layout(binding=1) uniform sampler soil_field_sampler;

vec3 soil_cell(ivec2 cell) {
    float packed_soil = island_float(texelFetch(sampler2D(soil_field, soil_field_sampler), cell, 0));
    float green = mod(packed_soil, 256.0);
    float wet = mod(floor(packed_soil / 256.0), 256.0);
    return vec3(green, wet, floor(packed_soil / 65536.0)) / 255.0;
}

vec3 island_soil_at(IslandPlace place) {
    vec3 soil = vec3(0.0);
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            soil += soil_cell(place.cell + ivec2(column - 1, row - 1)) * (place.across[column] * place.down[row]);
        }
    }
    return soil;
}
@end

// The depth of the water at a point, between the last two steps of the simulation.
@block island_water
layout(binding=2) uniform texture2D water_field;
layout(binding=2) uniform sampler water_field_sampler;
layout(binding=3) uniform texture2D water_field_before;
layout(binding=3) uniform sampler water_field_before_sampler;

float water_cell(ivec2 cell, float progress) {
    float before = island_float(texelFetch(sampler2D(water_field_before, water_field_before_sampler), cell, 0));
    float now = island_float(texelFetch(sampler2D(water_field, water_field_sampler), cell, 0));
    return mix(before, now, progress);
}

vec3 island_water_at(IslandPlace place, float progress) {
    vec3 water = vec3(0.0);
    for (int row = 0; row < 3; ++row) {
        vec3 cells = vec3(water_cell(place.cell + ivec2(-1, row - 1), progress), water_cell(place.cell + ivec2(0, row - 1), progress), water_cell(place.cell + ivec2(1, row - 1), progress));
        float level = dot(cells, place.across);
        water += vec3(level * place.down[row], dot(cells, place.across_slope) * place.down[row], level * place.down_slope[row]);
    }
    return water;
}
@end

// Soft noise from -1 to 1 for the patches, the layers and the ripples.
@block island_noise
float noise_hash(vec2 cell) {
    vec2 turned = fract(cell * vec2(0.1031, 0.1137));
    turned += dot(turned, turned.yx + 33.33);
    return fract((turned.x + turned.y) * turned.x);
}

float island_noise(vec2 point) {
    vec2 cell = floor(point);
    vec2 inner = fract(point);
    vec2 blend = inner * inner * (3.0 - 2.0 * inner);
    float low = mix(noise_hash(cell), noise_hash(cell + vec2(1.0, 0.0)), blend.x);
    float high = mix(noise_hash(cell + vec2(0.0, 1.0)), noise_hash(cell + vec2(1.0, 1.0)), blend.x);
    return mix(low, high, blend.y) * 2.0 - 1.0;
}
@end
