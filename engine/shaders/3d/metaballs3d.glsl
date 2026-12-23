// The programs that put the surface of `procedural3d::Metaballs3D` into the vertices of a mesh on a device with compute, as `Metaballs3D::build` does on the CPU. The program `metaballs3d_field` sums the pulls of the balls near each sample of the cells that they reach, and the other two walk those cells through the blocks of `haylen/3d/marching3d.glsl`, whose grid holds the count of the balls and the sum of the pulls at the surface.
@include haylen/3d/marching3d.glsl

// The balls, each a texel of its center and its reach, one of its linear color and one of its strength.
@block metaballs3d_balls
layout(binding=0) readonly buffer metaballs3d_list {
    vec4 ball_values[];
};

// The pull of a ball at a place.
float pull(int ball, vec3 place) {
    vec4 center = ball_values[ball * 3];
    vec3 offset = place - center.xyz;
    float share = max(1.0 - dot(offset, offset) / (center.w * center.w), 0.0);
    return ball_values[ball * 3 + 2].x * share * share;
}

// The balls stand in words of 16 bits, one bit for each ball that reaches a box, so a sample or a vertex adds only the balls near it.
int countWords() {
    return (grid_counts.x + 15) / 16;
}

uint findNear(int word, vec3 low, vec3 high) {
    uint near = 0u;
    int first = word * 16;
    for (int ball = first; ball < min(first + 16, grid_counts.x); ++ball) {
        vec4 center = ball_values[ball * 3];
        vec3 offset = center.xyz - clamp(center.xyz, low, high);
        near |= uint(dot(offset, offset) < center.w * center.w) << uint(ball - first);
    }

    return near;
}
@end

@cs metaballs3d_field_cs
@include_block marching3d_params
@include_block metaballs3d_balls
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;

layout(binding=1) buffer marching3d_samples {
    float field_values[];
};

// Each of the 64 samples of a group finds the near balls of one word for all of them.
shared uint group_near[64];

// No ball reaches the samples on the faces of the box, which closes the surface there.
void main() {
    ivec3 corner = ivec3(gl_WorkGroupID) * 4;
    int finder = int(gl_LocalInvocationIndex);
    group_near[finder] = findNear(finder, samplePlace(corner), samplePlace(corner + 3));
    barrier();

    ivec3 place = ivec3(gl_GlobalInvocationID);
    if (any(greaterThan(place, grid_cells.xyz))) {
        return;
    }

    float value = grid_levels.x;
    ivec3 inBox = grid_first.xyz + place;
    if (all(greaterThan(inBox, ivec3(0))) && all(lessThan(inBox, grid_box.xyz))) {
        vec3 position = samplePlace(place);
        for (int word = 0; word < countWords(); ++word) {
            for (uint near = group_near[word]; near != 0u; near &= near - 1u) {
                value -= pull(word * 16 + findLSB(near), position);
            }
        }
    }

    field_values[sampleIndex(place)] = value;
}
@end

@cs metaballs3d_count_cs
@include_block marching3d_count
@end

@cs metaballs3d_surface_cs
@include_block marching3d_params
@include_block metaballs3d_balls

// The balls that reach the cell of the invocation.
uint cell_near[64];

void enterCell(vec3 low, vec3 high) {
    for (int word = 0; word < countWords(); ++word) {
        cell_near[word] = findNear(word, low, high);
    }
}

vec4 findColor(vec3 position) {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int word = 0; word < countWords(); ++word) {
        for (uint near = cell_near[word]; near != 0u; near &= near - 1u) {
            int ball = word * 16 + findLSB(near);
            float weight = max(pull(ball, position), 0.0);
            sum += ball_values[ball * 3 + 1] * weight;
            total += weight;
        }
    }

    return total > 0.0 ? sum / total : vec4(1.0);
}

@include_block marching3d_surface
@end

@program metaballs3d_field metaballs3d_field_cs
@program metaballs3d_count metaballs3d_count_cs
@program metaballs3d_surface metaballs3d_surface_cs
