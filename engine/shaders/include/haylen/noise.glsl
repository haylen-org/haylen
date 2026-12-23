// The noises of procedural textures, for patterns that a shader computes instead of reading, such as rock, rust, marble or clouds, which a program pastes in with `@include_block haylen_noise`. They hash whole cells with integers as the patterns of `procedural3d.texturePattern` do, so a pattern looks the same on every graphics API.
// A period of whole cells repeats the noise without a seam, so a point that runs over that many cells across a texture tiles, and a period of 0 never repeats. The seed picks another noise.
@block haylen_noise
uint haylen_noise_turn(uint value, uint count) {
    return (value << count) | (value >> (32u - count));
}

uint haylen_noise_finish(uint a, uint b, uint c) {
    c = (c ^ b) - haylen_noise_turn(b, 14u);
    a = (a ^ c) - haylen_noise_turn(c, 11u);
    b = (b ^ a) - haylen_noise_turn(a, 25u);
    c = (c ^ b) - haylen_noise_turn(b, 16u);
    a = (a ^ c) - haylen_noise_turn(c, 4u);
    b = (b ^ a) - haylen_noise_turn(a, 14u);
    return (c ^ b) - haylen_noise_turn(b, 24u);
}

uint haylen_hash_cell2d(ivec2 cell) {
    uvec2 place = uvec2(cell);
    return haylen_noise_finish(0xDEADBF04u + place.x, 0xDEADBF04u + place.y, 0xDEADBF04u);
}

uint haylen_hash_cell3d(ivec3 cell) {
    uvec3 place = uvec3(cell);
    return haylen_noise_finish(0xDEADBF08u + place.x, 0xDEADBF08u + place.y, 0xDEADBF08u + place.z);
}

// The cell that shows in the place of another one once the noise repeated.
int haylen_repeat_cell(int cell, int period) {
    if (period <= 0) {
        return cell;
    }
    int rest = cell - (cell / period) * period;
    return rest < 0 ? rest + period : rest;
}

// Moves the noise of each seed to cells far from those of the others, so no noise is another one a cell aside.
int haylen_noise_offset(int seed) {
    return seed * 7919;
}

float haylen_noise_slope2d(uint hash, vec2 offset) {
    bool steep = (hash & 7u) >= 4u;
    float along = steep ? offset.y : offset.x;
    float across = 2.0 * (steep ? offset.x : offset.y);
    return ((hash & 1u) != 0u ? -along : along) + ((hash & 2u) != 0u ? -across : across);
}

float haylen_noise_slope3d(uint hash, vec3 offset) {
    uint edge = hash & 15u;
    float along = edge < 8u ? offset.x : offset.y;
    float across = edge < 4u ? offset.y : (edge == 12u || edge == 14u ? offset.x : offset.z);
    return ((hash & 1u) != 0u ? -along : along) + ((hash & 2u) != 0u ? -across : across);
}

// Gradient noise of about -1 to 1, which is 0 at every whole coordinate.
float haylen_noise2d(vec2 point, ivec2 period, int seed) {
    vec2 first = floor(point);
    vec2 local = point - first;
    vec2 fade = local * local * local * (local * (local * 6.0 - 15.0) + 10.0);
    float sum = 0.0;
    for (int corner = 0; corner < 4; ++corner) {
        ivec2 step_to = ivec2(corner & 1, corner >> 1);
        vec2 weight = mix(1.0 - fade, fade, vec2(step_to));
        ivec2 cell = ivec2(first) + step_to;
        cell = ivec2(haylen_repeat_cell(cell.x, period.x), haylen_repeat_cell(cell.y, period.y)) + haylen_noise_offset(seed);
        sum += weight.x * weight.y * haylen_noise_slope2d(haylen_hash_cell2d(cell), local - vec2(step_to));
    }
    return sum * 0.6616;
}

float haylen_noise3d(vec3 point, ivec3 period, int seed) {
    vec3 first = floor(point);
    vec3 local = point - first;
    vec3 fade = local * local * local * (local * (local * 6.0 - 15.0) + 10.0);
    float sum = 0.0;
    for (int corner = 0; corner < 8; ++corner) {
        ivec3 step_to = ivec3(corner & 1, (corner >> 1) & 1, corner >> 2);
        vec3 weight = mix(1.0 - fade, fade, vec3(step_to));
        ivec3 cell = ivec3(first) + step_to;
        cell = ivec3(haylen_repeat_cell(cell.x, period.x), haylen_repeat_cell(cell.y, period.y), haylen_repeat_cell(cell.z, period.z)) + haylen_noise_offset(seed);
        sum += weight.x * weight.y * weight.z * haylen_noise_slope3d(haylen_hash_cell3d(cell), local - vec3(step_to));
    }
    return sum * 0.982;
}

// Octaves of the noise, each with twice the cells of the one before and its strength times the gain, scaled back to about -1 to 1.
float haylen_fractal2d(vec2 point, ivec2 period, int octaves, float gain, int seed) {
    float amplitude = 1.0;
    float total = 0.0;
    float sum = 0.0;
    for (int octave = 0; octave < octaves; ++octave) {
        sum += amplitude * haylen_noise2d(point, period, seed);
        total += amplitude;
        amplitude *= gain;
        point = point * 2.0 + 0.37;
        period *= 2;
        seed += 4096;
    }
    return sum / max(total, 1.0);
}

float haylen_fractal3d(vec3 point, ivec3 period, int octaves, float gain, int seed) {
    float amplitude = 1.0;
    float total = 0.0;
    float sum = 0.0;
    for (int octave = 0; octave < octaves; ++octave) {
        sum += amplitude * haylen_noise3d(point, period, seed);
        total += amplitude;
        amplitude *= gain;
        point = point * 2.0 + 0.37;
        period *= 2;
        seed += 4096;
    }
    return sum / max(total, 1.0);
}

float haylen_noise_unit(uint hash) {
    return float(hash >> 8u) / 16777215.0;
}

// Each cell holds one point, which the jitter from 0 to 1 moves from its middle. The result holds the distance to the nearest point, the distance to the second nearest one, and a number from 0 to 1 that tells the cell of the nearest point apart.
vec3 haylen_cells2d(vec2 point, ivec2 period, float jitter, int seed) {
    vec2 first = floor(point);
    vec2 local = point - first;
    vec3 nearest = vec3(1e6, 1e6, 0.0);
    for (int neighbor = 0; neighbor < 9; ++neighbor) {
        ivec2 step_to = ivec2(neighbor % 3, neighbor / 3) - 1;
        ivec2 cell = ivec2(first) + step_to;
        cell = ivec2(haylen_repeat_cell(cell.x, period.x), haylen_repeat_cell(cell.y, period.y)) + haylen_noise_offset(seed);
        vec2 moved = vec2(haylen_noise_unit(haylen_hash_cell3d(ivec3(cell, 0))), haylen_noise_unit(haylen_hash_cell3d(ivec3(cell, 1))));
        vec2 difference = vec2(step_to) + (moved - 0.5) * jitter + 0.5 - local;
        float squared = dot(difference, difference);
        if (squared < nearest.x) {
            nearest = vec3(squared, nearest.x, haylen_noise_unit(haylen_hash_cell2d(cell)));
        } else if (squared < nearest.y) {
            nearest.y = squared;
        }
    }
    return vec3(sqrt(nearest.xy), nearest.z);
}

vec3 haylen_cells3d(vec3 point, ivec3 period, float jitter, int seed) {
    vec3 first = floor(point);
    vec3 local = point - first;
    vec3 nearest = vec3(1e6, 1e6, 0.0);
    for (int neighbor = 0; neighbor < 27; ++neighbor) {
        ivec3 step_to = ivec3(neighbor % 3, (neighbor / 3) % 3, neighbor / 9) - 1;
        ivec3 cell = ivec3(first) + step_to;
        cell = ivec3(haylen_repeat_cell(cell.x, period.x), haylen_repeat_cell(cell.y, period.y), haylen_repeat_cell(cell.z, period.z)) + haylen_noise_offset(seed);
        uint hash = haylen_hash_cell3d(cell);
        uvec3 bits = uvec3(hash, haylen_noise_finish(hash, 1u, 0u), haylen_noise_finish(hash, 2u, 0u));
        vec3 moved = vec3(haylen_noise_unit(bits.x), haylen_noise_unit(bits.y), haylen_noise_unit(bits.z));
        vec3 difference = vec3(step_to) + (moved - 0.5) * jitter + 0.5 - local;
        float squared = dot(difference, difference);
        if (squared < nearest.x) {
            nearest = vec3(squared, nearest.x, haylen_noise_unit(haylen_noise_finish(hash, 3u, 0u)));
        } else if (squared < nearest.y) {
            nearest.y = squared;
        }
    }
    return vec3(sqrt(nearest.xy), nearest.z);
}
@end
