// The programs that order the splats of a cloud of 3D on a device with compute, from the farthest to the nearest, as `SplatOrder3D` orders them on the CPU. The program `splatsort3d_keys` gives each splat a key of 16 bits from the logarithm of its distance from the eye, 0 for the farthest, and the last key to a splat outside the view. A stable radix sort then runs four times, once for each four bits of the keys: `splatsort3d_count` counts the digits of each block of 1024 pairs into a table, digit by digit, `splatsort3d_reduce` adds up each 1024 numbers of the table, `splatsort3d_scan` turns first those sums and then the table into the places where each digit of each block starts, and `splatsort3d_scatter` moves the pairs of each block there in their order. The program `splatsort3d_write` writes the splat of each place into the image that the vertex stage of `splat3d` reads, below 0 past the splats in the view, and `splatsort3d_finish` writes the arguments of the draw of those places alone.
@block splatsort3d_params
// The splats of the cloud, the blocks of 1024 pairs that hold them, the lowest bit of the digit of the pass and the numbers of the table. For the scan, the place of its first number and the place in the table of the number that each of its groups starts from, below 0 for the scan of the sums, which starts from 0.
layout(binding=0) uniform splatsort3d_pass {
    ivec4 sort_counts;
    ivec4 sort_scan;
};
@end

@block splatsort3d_pairs
// The key and the splat of each place, one word after the other.
layout(binding=0) readonly buffer splatsort3d_source {
    uint sort_source[];
};
@end

@cs splatsort3d_keys_cs
@include_block splatsort3d_params
layout(local_size_x=128) in;

// The planes of the view in the space of the cloud, which point into the view, the matrix of the cloud into the world by its rows with the eye of the view, and the distance of the farthest key with the steps of the keys for each octave of distance and the shortest distance that a key tells apart.
layout(binding=1) uniform splatsort3d_sight {
    vec4 sort_planes[6];
    vec4 sort_rows[3];
    vec4 sort_eye;
    vec4 sort_range;
};

@sample_type sort_centers unfilterable_float
@sampler_type sort_centers_sampler nonfiltering
layout(binding=0) uniform texture2D sort_centers;
layout(binding=0) uniform sampler sort_centers_sampler;

layout(binding=0) buffer splatsort3d_target {
    uint sort_target[];
};

void main() {
    int splat = int(gl_GlobalInvocationID.x) + int(gl_GlobalInvocationID.y) * 1048576;
    if (splat >= sort_counts.x) {
        return;
    }

    vec4 center = texelFetch(sampler2D(sort_centers, sort_centers_sampler), ivec2(splat & 2047, splat >> 11), 0);
    vec4 point = vec4(center.xyz, 1.0);
    uint key = 65535u;
    bool seen = true;
    for (int plane = 0; plane < 6; ++plane) {
        seen = seen && dot(sort_planes[plane], point) >= -center.w;
    }

    if (seen) {
        vec3 world = vec3(dot(sort_rows[0], point), dot(sort_rows[1], point), dot(sort_rows[2], point));
        float range = max(length(world - sort_eye.xyz), sort_range.z);
        key = uint(clamp((sort_range.x - log2(range)) * sort_range.y, 0.0, 65534.0));
    }

    sort_target[splat * 2] = key;
    sort_target[splat * 2 + 1] = uint(splat);
}
@end

@cs splatsort3d_count_cs
@include_block splatsort3d_params
@include_block splatsort3d_pairs
layout(local_size_x=128) in;

layout(binding=1) buffer splatsort3d_table {
    uint sort_table[];
};

shared uint sort_digits[16];

void main() {
    int block = int(gl_WorkGroupID.x);
    int first = block * 1024 + int(gl_LocalInvocationID.x) * 8;
    if (gl_LocalInvocationID.x < 16u) {
        sort_digits[gl_LocalInvocationID.x] = 0u;
    }

    barrier();
    for (int index = first; index < min(first + 8, sort_counts.x); ++index) {
        uint digit = (sort_source[index * 2] >> uint(sort_counts.z)) & 15u;
        atomicAdd(sort_digits[digit], 1u);
    }

    barrier();
    if (gl_LocalInvocationID.x < 16u) {
        sort_table[int(gl_LocalInvocationID.x) * sort_counts.y + block] = sort_digits[gl_LocalInvocationID.x];
    }
}
@end

@cs splatsort3d_reduce_cs
@include_block splatsort3d_params
layout(local_size_x=128) in;

layout(binding=0) buffer splatsort3d_table {
    uint sort_table[];
};

shared uint sort_sum;

void main() {
    int group = int(gl_WorkGroupID.x);
    int first = group * 1024 + int(gl_LocalInvocationID.x) * 8;
    if (gl_LocalInvocationID.x == 0u) {
        sort_sum = 0u;
    }

    barrier();
    uint sum = 0u;
    for (int index = first; index < min(first + 8, sort_counts.w); ++index) {
        sum += sort_table[index];
    }

    atomicAdd(sort_sum, sum);
    barrier();
    if (gl_LocalInvocationID.x == 0u) {
        sort_table[sort_counts.w + group] = sort_sum;
    }
}
@end

@cs splatsort3d_scan_cs
@include_block splatsort3d_params
layout(local_size_x=128) in;

layout(binding=0) buffer splatsort3d_table {
    uint sort_table[];
};

shared uint sort_sums[128];

// Each invocation adds up its eight numbers, one invocation turns the sums into the sums before them, and each invocation then writes the sum before each of its numbers in place of the number.
void main() {
    int group = int(gl_WorkGroupID.x);
    int invocation = int(gl_LocalInvocationID.x);
    int first = sort_scan.x + group * 1024 + invocation * 8;
    int end = min(first + 8, sort_scan.y);
    uint sum = 0u;
    for (int index = first; index < end; ++index) {
        sum += sort_table[index];
    }

    sort_sums[invocation] = sum;
    barrier();
    if (invocation == 0) {
        uint total = sort_scan.z >= 0 ? sort_table[sort_scan.z + group] : 0u;
        for (int index = 0; index < 128; ++index) {
            uint own = sort_sums[index];
            sort_sums[index] = total;
            total += own;
        }
    }

    barrier();
    uint place = sort_sums[invocation];
    for (int index = first; index < end; ++index) {
        uint own = sort_table[index];
        sort_table[index] = place;
        place += own;
    }
}
@end

@cs splatsort3d_scatter_cs
@include_block splatsort3d_params
@include_block splatsort3d_pairs
layout(local_size_x=128) in;

layout(binding=1) readonly buffer splatsort3d_table {
    uint sort_table[];
};

layout(binding=2) buffer splatsort3d_target {
    uint sort_target[];
};

// The counts of the sixteen digits of the eight pairs of each invocation, two digits in each word.
shared uint sort_counted[1024];

void main() {
    int block = int(gl_WorkGroupID.x);
    int invocation = int(gl_LocalInvocationID.x);
    int first = block * 1024 + invocation * 8;
    int end = min(first + 8, sort_counts.x);
    uint own[8];
    for (int word = 0; word < 8; ++word) {
        own[word] = 0u;
    }

    for (int index = first; index < end; ++index) {
        uint digit = (sort_source[index * 2] >> uint(sort_counts.z)) & 15u;
        own[digit >> 1u] += 1u << ((digit & 1u) * 16u);
    }

    for (int word = 0; word < 8; ++word) {
        sort_counted[word * 128 + invocation] = own[word];
    }

    // The first eight invocations turn the counts of two digits each into the counts of the invocations before.
    barrier();
    if (invocation < 8) {
        uint total = 0u;
        for (int index = invocation * 128; index < invocation * 128 + 128; ++index) {
            uint counted = sort_counted[index];
            sort_counted[index] = total;
            total += counted;
        }
    }

    barrier();
    for (int word = 0; word < 8; ++word) {
        own[word] = sort_counted[word * 128 + invocation];
    }

    for (int index = first; index < end; ++index) {
        uint key = sort_source[index * 2];
        uint digit = (key >> uint(sort_counts.z)) & 15u;
        uint shift = (digit & 1u) * 16u;
        uint before = (own[digit >> 1u] >> shift) & 65535u;
        own[digit >> 1u] += 1u << shift;
        int place = int(sort_table[int(digit) * sort_counts.y + block] + before);
        sort_target[place * 2] = key;
        sort_target[place * 2 + 1] = sort_source[index * 2 + 1];
    }
}
@end

@cs splatsort3d_write_cs
@include_block splatsort3d_params
@include_block splatsort3d_pairs
layout(local_size_x=16, local_size_y=8) in;

layout(binding=0, r32f) uniform writeonly image2D sort_order;

void main() {
    ivec2 texel = ivec2(gl_GlobalInvocationID.xy);
    int place = texel.x + texel.y * 2048;
    if (place >= sort_counts.x) {
        imageStore(sort_order, texel, vec4(-1.0, 0.0, 0.0, 0.0));
        return;
    }

    float splat = sort_source[place * 2] == 65535u ? -1.0 : float(sort_source[place * 2 + 1]);
    imageStore(sort_order, texel, vec4(splat, 0.0, 0.0, 0.0));
}
@end

@cs splatsort3d_finish_cs
@include_block splatsort3d_params
@include_block splatsort3d_pairs
layout(local_size_x=1) in;

layout(binding=1) buffer splatsort3d_arguments {
    uint sort_arguments[];
};

// The splats outside the view lie past the ones in it, so a search by halves finds the first one, and the draw takes an instance of the shared indices for each 128 places before it.
void main() {
    int low = 0;
    int high = sort_counts.x;
    while (low < high) {
        int middle = (low + high) / 2;
        if (sort_source[middle * 2] == 65535u) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }

    sort_arguments[0] = 768u;
    sort_arguments[1] = uint((low + 127) / 128);
    sort_arguments[2] = 0u;
    sort_arguments[3] = 0u;
    sort_arguments[4] = 0u;
}
@end

@program splatsort3d_keys splatsort3d_keys_cs
@program splatsort3d_count splatsort3d_count_cs
@program splatsort3d_reduce splatsort3d_reduce_cs
@program splatsort3d_scan splatsort3d_scan_cs
@program splatsort3d_scatter splatsort3d_scatter_cs
@program splatsort3d_write splatsort3d_write_cs
@program splatsort3d_finish splatsort3d_finish_cs
