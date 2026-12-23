// The short waves of a sea of 3D, which `WaterDetail3D` runs in the dispatches of the frame. The waves of each cascade, a square of water that repeats, come from the spectrum of a wind with random phases, which `waterwaves3d_seed` writes once. Each step then turns every wave to the time of the water in `waterwaves3d_advance`, sums the waves of each row and of each column in `waterwaves3d_transform` by the fast Fourier transform, writes how far the water moves, its slope and the sharpness of its crests into the images that the water surface reads in `waterwaves3d_maps`, and halves them level by level in `waterwaves3d_reduce`.
@block waterwaves3d_params
// The texels along a side of a cascade with their power of two, the seed of the phases, and the texels between the neighbors of a line and between the lines that a transform sums. The time in seconds within the period after which every wave repeats, with the turn of the slowest wave in radians per second, the share of its sharpness that a crest of the step before keeps, and the choppiness. The scale and the peak frequency of the spectrum with the share of the waves that runs in every direction, the direction of the wind, and the length in meters of each cascade with its lowest and its highest wave number. The first texels of the level that a reduction reads and of the one that it writes, with the texels along a side of the smaller one.
layout(binding=0) uniform waterwaves3d_step {
    ivec4 wave_counts;
    ivec4 wave_strides;
    vec4 wave_time;
    vec4 wave_sea;
    vec4 wave_wind;
    vec4 wave_cascades[3];
    ivec4 wave_levels;
};

const float kWavePi = 3.14159265359;
const float kWaveGravity = 9.80665;

// The texel of an invocation: its column, its row and its cascade.
ivec3 wave_texel(int index, int side) {
    int area = side * side;
    int inside = index % area;
    return ivec3(inside % side, inside / side, index / area);
}

// The wave number along both axes of a texel of a cascade, whose second half holds the waves that run back.
vec2 wave_number(ivec3 texel) {
    ivec2 mode = texel.xy - ivec2(greaterThanEqual(texel.xy, ivec2(wave_counts.x / 2))) * wave_counts.x;
    return vec2(mode) * 2.0 * kWavePi / wave_cascades[texel.z].x;
}

vec2 wave_multiply(vec2 a, vec2 b) {
    return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}
@end

@cs waterwaves3d_seed_cs
@include_block waterwaves3d_params
layout(local_size_x=64) in;

layout(binding=0) buffer waterwaves3d_seeds {
    vec4 wave_seeds[];
};

uint wave_scramble(uint value) {
    uint state = value * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

// Two numbers of the normal distribution, the same for a texel and a seed in every frame.
vec2 wave_normal(ivec3 texel) {
    uint first = wave_scramble(uint(texel.x) + wave_scramble(uint(texel.y) + wave_scramble(uint(texel.z) + wave_scramble(uint(wave_counts.z)))));
    uint second = wave_scramble(first);
    float share = (float(first >> 8u) + 1.0) / 16777217.0;
    float angle = float(second >> 8u) / 16777216.0 * 2.0 * kWavePi;
    return sqrt(-2.0 * log(share)) * vec2(cos(angle), sin(angle));
}

// The amplitude of the wave of a texel at the time 0, by the density of the energy of `math::WaveSpectrum3D` around its frequency and its direction.
vec2 wave_seed(ivec3 texel) {
    vec3 cascade = wave_cascades[texel.z].xyz;
    vec2 number = wave_number(texel);
    float size = length(number);
    if (size < cascade.y || size >= cascade.z) {
        return vec2(0.0);
    }

    float frequency = sqrt(kWaveGravity * size);
    float ratio = wave_sea.y / frequency;
    float width = frequency <= wave_sea.y ? 0.07 : 0.09;
    float away = (frequency / wave_sea.y - 1.0) / width;
    float peak = pow(3.3, exp(-0.5 * away * away));
    float density = wave_sea.x / (frequency * frequency * frequency * frequency * frequency) * exp(-1.25 * ratio * ratio * ratio * ratio) * peak;

    float along = max(dot(number / size, wave_wind.xy), 0.0);
    float spread = (1.0 - wave_sea.z) * 2.0 / kWavePi * along * along + wave_sea.z / (2.0 * kWavePi);
    float cell = 2.0 * kWavePi / cascade.x;
    float energy = density * spread * kWaveGravity / (2.0 * frequency * size) * cell * cell;
    return 0.5 * sqrt(energy) * wave_normal(texel);
}

// Each texel also keeps the conjugate of the wave that runs the other way, so a step reads one texel.
void main() {
    int side = wave_counts.x;
    int index = int(gl_GlobalInvocationID.x);
    if (index >= side * side * 3) {
        return;
    }

    ivec3 texel = wave_texel(index, side);
    ivec3 opposite = ivec3((side - texel.xy) % side, texel.z);
    vec2 back = wave_seed(opposite);
    wave_seeds[index] = vec4(wave_seed(texel), back.x, -back.y);
}
@end

@cs waterwaves3d_advance_cs
@include_block waterwaves3d_params
layout(local_size_x=64) in;

layout(binding=0) readonly buffer waterwaves3d_seeds {
    vec4 wave_seeds[];
};

layout(binding=1) buffer waterwaves3d_waves {
    vec4 wave_values[];
};

// Two real surfaces travel in one complex wave, the first in its real part and the second in its imaginary one.
vec2 wave_pack(vec2 first, vec2 second) {
    return vec2(first.x - second.y, first.y + second.x);
}

// The frequencies are whole multiples of the slowest one, so the water repeats without a jump and the time stays small.
void main() {
    int side = wave_counts.x;
    int index = int(gl_GlobalInvocationID.x);
    if (index >= side * side * 3) {
        return;
    }

    vec2 number = wave_number(wave_texel(index, side));
    float size = max(length(number), 1e-6);
    float turns = floor(sqrt(kWaveGravity * size) / wave_time.y + 0.5);
    float angle = turns * wave_time.y * wave_time.x;
    vec2 turn = vec2(cos(angle), -sin(angle));
    vec4 seed = wave_seeds[index];
    vec2 height = wave_multiply(seed.xy, turn) + wave_multiply(seed.zw, vec2(turn.x, -turn.y));
    vec2 ahead = vec2(-height.y, height.x);

    // The water moves toward the crests along the direction of each wave, and the slopes and the stretch of the surface are the derivatives of its height and of that move.
    vec2 along = number / size * wave_time.w;
    vec2 stretch = -number * along;
    float shear = -number.x * along.y;
    wave_values[index * 2] = vec4(wave_pack(ahead * along.x, ahead * along.y), wave_pack(height, height * shear));
    wave_values[index * 2 + 1] = vec4(wave_pack(ahead * number.x, ahead * number.y), wave_pack(height * stretch.x, height * stretch.y));
}
@end

@cs waterwaves3d_transform_cs
@include_block waterwaves3d_params
layout(local_size_x=64) in;

layout(binding=0) buffer waterwaves3d_waves {
    vec4 wave_values[];
};

// The line that the workgroup sums, of up to 256 texels.
shared vec4 line_first[256];
shared vec4 line_second[256];

vec4 wave_turn(vec4 value, vec2 turn) {
    return vec4(wave_multiply(value.xy, turn), wave_multiply(value.zw, turn));
}

// Every workgroup sums one line of one cascade in place, a row or a column by the strides, reading it in the order of the reversed bits.
void main() {
    int side = wave_counts.x;
    int steps = wave_counts.y;
    int line = int(gl_WorkGroupID.x);
    int start = (line / side) * side * side + (line % side) * wave_strides.y;
    int own = int(gl_LocalInvocationID.x);
    for (int place = own; place < side; place += 64) {
        int from = int(bitfieldReverse(uint(place)) >> uint(32 - steps));
        int texel = start + from * wave_strides.x;
        line_first[place] = wave_values[texel * 2];
        line_second[place] = wave_values[texel * 2 + 1];
    }

    for (int step = 0; step < steps; ++step) {
        barrier();
        int reach = int(1u << uint(step));
        for (int pair = own; pair < side / 2; pair += 64) {
            int inside = pair & (reach - 1);
            int low = ((pair >> step) << (step + 1)) + inside;
            float angle = kWavePi * float(inside) / float(reach);
            vec2 turn = vec2(cos(angle), sin(angle));
            vec4 first = wave_turn(line_first[low + reach], turn);
            vec4 second = wave_turn(line_second[low + reach], turn);
            line_first[low + reach] = line_first[low] - first;
            line_second[low + reach] = line_second[low] - second;
            line_first[low] += first;
            line_second[low] += second;
        }
    }

    barrier();
    for (int place = own; place < side; place += 64) {
        int texel = start + place * wave_strides.x;
        wave_values[texel * 2] = line_first[place];
        wave_values[texel * 2 + 1] = line_second[place];
    }
}
@end

@cs waterwaves3d_maps_cs
@include_block waterwaves3d_params
layout(local_size_x=64) in;

layout(binding=0) buffer waterwaves3d_waves {
    vec4 wave_values[];
};

@sampler_type wave_before_sampler nonfiltering
@sample_type wave_before unfilterable_float
layout(binding=0) uniform texture2DArray wave_before;
layout(binding=0) uniform sampler wave_before_sampler;

layout(binding=0, rgba16f) uniform writeonly image2DArray wave_displacement;
layout(binding=1, rgba16f) uniform writeonly image2DArray wave_slope;

// The sharpness of a crest is how much the water draws together there, 1 where the surface folds, the same measure as that of the long waves. A crest that passes leaves its sharpness behind, which fades by the share of the step, so its foam stays on the water for a while, and the waves of the shortest square, which are centimeters long, break without foam. The mean square of the slope goes down the mip levels next to the mean slope, which tells how much of the waves a level lost.
void main() {
    int side = wave_counts.x;
    int index = int(gl_GlobalInvocationID.x);
    if (index >= side * side * 3) {
        return;
    }

    ivec3 texel = wave_texel(index, side);
    vec4 first = wave_values[index * 2];
    vec4 second = wave_values[index * 2 + 1];
    vec2 stretch = 1.0 + second.zw;
    float sharpness = texel.z < 2 ? clamp(1.0 - (stretch.x * stretch.y - first.w * first.w), 0.0, 2.0) : 0.0;
    if (wave_time.z > 0.0) {
        sharpness = max(sharpness, texelFetch(sampler2DArray(wave_before, wave_before_sampler), texel, 0).w * wave_time.z);
    }

    vec4 displacement = vec4(first.x, first.z, first.y, sharpness);
    vec4 slope = vec4(second.xy / max(stretch, vec2(0.25)), sharpness, 0.0);
    slope.w = dot(slope.xy, slope.xy);
    wave_values[index * 2] = displacement;
    wave_values[index * 2 + 1] = slope;
    imageStore(wave_displacement, texel, displacement);
    imageStore(wave_slope, texel, slope);
}
@end

@cs waterwaves3d_reduce_cs
@include_block waterwaves3d_params
layout(local_size_x=64) in;

layout(binding=0) buffer waterwaves3d_waves {
    vec4 wave_values[];
};

layout(binding=0, rgba16f) uniform writeonly image2DArray wave_displacement;
layout(binding=1, rgba16f) uniform writeonly image2DArray wave_slope;

// The levels of all the cascades follow each other in the buffer, since a program reads no image that it writes.
void main() {
    int side = wave_levels.z;
    int index = int(gl_GlobalInvocationID.x);
    if (index >= side * side * 3) {
        return;
    }

    ivec3 texel = wave_texel(index, side);
    int larger = side * 2;
    int corner = wave_levels.x + texel.z * larger * larger + texel.y * 2 * larger + texel.x * 2;
    vec4 displacement = vec4(0.0);
    vec4 slope = vec4(0.0);
    for (int part = 0; part < 4; ++part) {
        int from = corner + (part & 1) + (part >> 1) * larger;
        displacement += wave_values[from * 2] * 0.25;
        slope += wave_values[from * 2 + 1] * 0.25;
    }

    int target = wave_levels.y + index;
    wave_values[target * 2] = displacement;
    wave_values[target * 2 + 1] = slope;
    imageStore(wave_displacement, texel, displacement);
    imageStore(wave_slope, texel, slope);
}
@end

@program waterwaves3d_seed waterwaves3d_seed_cs
@program waterwaves3d_advance waterwaves3d_advance_cs
@program waterwaves3d_transform waterwaves3d_transform_cs
@program waterwaves3d_maps waterwaves3d_maps_cs
@program waterwaves3d_reduce waterwaves3d_reduce_cs
