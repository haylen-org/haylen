// The programs of the fluids that simulate on the GPU, which `particles3d::GpuFluid3D` runs in the dispatches of the frame and which do the same with the same numbers as `particles3d::FluidSolver3D` on the CPU. A fluid of smoothed particles runs `predict`, sorts its particles into cells with `gather`, and then `density`, `solve` and `smooth`. A fluid of the material point method runs `clear`, `splat`, `press`, `slow` and `advance` for each part of a step. The programs `clear`, `cover`, `level` and `soften` write the samples of the surface around the particles of both, which `count` and `surface` turn into triangles. Places count in cells of the grid from the smallest corner of the box, and speeds in cells per second.
@include haylen/3d/marching3d.glsl
@include haylen/3d/solid3d.glsl

@block fluid3d_step
layout(binding=0) uniform fluid3d_step {
    // The cells along each axis with the count of the particles, and the size of the box in cells with the seconds of the step.
    ivec4 fluid_cells;
    vec4 fluid_size;

    // The corner of the box from the place of the solid with the meters of a cell, and the gravity with the fastest speed.
    vec4 fluid_origin;
    vec4 fluid_gravity;

    // The shares of the viscosity, the friction and the restitution, and the seconds that the surface leads the particles by.
    vec4 fluid_shares;

    // The count of the obstacles, the floats of a particle, the particles before the new ones and the entries to clear.
    ivec4 fluid_counts;

    // The obstacles: their center with the radius, and their velocity.
    vec4 fluid_obstacles[16];
    vec4 fluid_obstacle_speeds[16];
};

const float kRadius = 0.25;

bool isPast(int index) {
    return index >= fluid_cells.w;
}

ivec3 findCell(vec3 place) {
    return clamp(ivec3(place), ivec3(0), fluid_cells.xyz - 1);
}
@end

@block fluid3d_particles
layout(binding=0) buffer fluid3d_particles {
    float particle_values[];
};

vec3 readPlace(int index) {
    int at = index * fluid_counts.y;
    return vec3(particle_values[at], particle_values[at + 1], particle_values[at + 2]);
}

vec3 readSpeed(int index) {
    int at = index * fluid_counts.y + 3;
    return vec3(particle_values[at], particle_values[at + 1], particle_values[at + 2]);
}
@end

@block fluid3d_write
void writeParticle(int index, vec3 place, vec3 speed) {
    int at = index * fluid_counts.y;
    particle_values[at] = place.x;
    particle_values[at + 1] = place.y;
    particle_values[at + 2] = place.z;
    particle_values[at + 3] = speed.x;
    particle_values[at + 4] = speed.y;
    particle_values[at + 5] = speed.z;
}
@end

// The particles after a pass that reads those of its neighbors.
@block fluid3d_moved
layout(binding=1) writeonly buffer fluid3d_moved {
    float moved_values[];
};

void writeMoved(int index, vec3 place, vec3 speed) {
    int at = index * fluid_counts.y;
    moved_values[at] = place.x;
    moved_values[at + 1] = place.y;
    moved_values[at + 2] = place.z;
    moved_values[at + 3] = speed.x;
    moved_values[at + 4] = speed.y;
    moved_values[at + 5] = speed.z;
}
@end

@block fluid3d_solid
layout(binding=4) readonly buffer fluid3d_solid {
    uint solid_words[];
};

uint solid_word(int index) {
    return solid_words[index];
}

@include_block haylen_solid3d

vec4 findSolid(vec3 place) {
    return haylen_find_solid(fluid_origin.xyz + place * fluid_origin.w);
}
@end

// What keeps a particle out of the obstacles, the solid and the walls, as `FluidSolver3D::collide` does.
@block fluid3d_touch
void touch(vec3 normal, float depth, vec3 surface_speed, inout vec3 place, inout vec3 speed) {
    place += normal * depth;
    vec3 relative = speed - surface_speed;
    float into = dot(relative, normal);
    if (into < 0.0) {
        vec3 along = relative - normal * into;
        speed = surface_speed + along * (1.0 - fluid_shares.y) - normal * (into * fluid_shares.z);
    }
}

void touchWalls(vec3 axis, float low, float high, inout vec3 place, inout vec3 speed) {
    if (low > 0.0) {
        touch(axis, low, vec3(0.0), place, speed);
    } else if (high > 0.0) {
        touch(-axis, high, vec3(0.0), place, speed);
    }
}

void keepOutside(inout vec3 place, inout vec3 speed) {
    for (int obstacle = 0; obstacle < fluid_counts.x; ++obstacle) {
        vec3 offset = place - fluid_obstacles[obstacle].xyz;
        float distance = length(offset);
        float depth = fluid_obstacles[obstacle].w + kRadius - distance;
        if (depth > 0.0) {
            touch(distance > 0.0 ? offset / distance : vec3(0.0, 1.0, 0.0), depth, fluid_obstacle_speeds[obstacle].xyz, place, speed);
        }
    }

    vec4 solid = findSolid(place);
    float inside = kRadius - solid.w / fluid_origin.w;
    if (inside > 0.0) {
        touch(solid.xyz, inside, vec3(0.0), place, speed);
    }

    vec3 low = kRadius - place;
    vec3 high = place - (fluid_size.xyz - kRadius);
    touchWalls(vec3(1.0, 0.0, 0.0), low.x, high.x, place, speed);
    touchWalls(vec3(0.0, 1.0, 0.0), low.y, high.y, place, speed);
    touchWalls(vec3(0.0, 0.0, 1.0), low.z, high.z, place, speed);
}

void moveParticle(inout vec3 place, inout vec3 speed) {
    float size = length(speed);
    speed *= size > fluid_gravity.w ? fluid_gravity.w / size : 1.0;
    place += speed * fluid_size.w;
    keepOutside(place, speed);
}
@end

// The particles of the cells around a place. The ones of three cells along `x` lie side by side in the sorted order.
@block fluid3d_neighbors
layout(binding=2) readonly buffer fluid3d_starts {
    uint cell_starts[];
};

const uint kMaxRow = 96u;
const float kRestDensity = 8.0782;
const float kSlopeScale = 14.3239449;
const float kSamePlace = 1.0e-5;

// The first particle of a row of cells and the one past its last, where a row beyond the grid holds none.
uvec2 findRow(ivec3 cell, int row) {
    ivec3 at = cell + ivec3(0, row % 3 - 1, row / 3 - 1);
    if (any(lessThan(at.yz, ivec2(0))) || any(greaterThanEqual(at.yz, fluid_cells.yz))) {
        return uvec2(0u);
    }

    int first = (at.z * fluid_cells.y + at.y) * fluid_cells.x;
    uint begin = cell_starts[first + max(cell.x - 1, 0)];
    uint end = cell_starts[first + min(cell.x + 1, fluid_cells.x - 1) + 1];
    return uvec2(begin, min(end, begin + kMaxRow));
}

// The slope of the kernel of a neighbor over the rest density, as `FluidSolver3D::getSlope` gives it.
vec3 findSlope(vec3 offset, float squared, bool first) {
    float distance = sqrt(squared);
    float share = 1.0 - distance;
    vec3 direction = distance > kSamePlace ? offset / distance : vec3(0.0, first ? 1.0 : -1.0, 0.0);
    return direction * (kSlopeScale * share * share / kRestDensity);
}
@end

// Puts the new particles after the others.
@cs fluid3d_add_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_write
layout(local_size_x=128) in;

layout(binding=1) readonly buffer fluid3d_added {
    float added_values[];
};

void main() {
    int added = int(gl_GlobalInvocationID.x);
    int index = fluid_counts.z + added;
    if (isPast(index)) {
        return;
    }

    int from = added * 6;
    writeParticle(index, vec3(added_values[from], added_values[from + 1], added_values[from + 2]), vec3(added_values[from + 3], added_values[from + 4], added_values[from + 5]));
    for (int value = 6; value < fluid_counts.y; ++value) {
        particle_values[index * fluid_counts.y + value] = 0.0;
    }
}
@end

@cs fluid3d_predict_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_write
@include_block fluid3d_solid
@include_block fluid3d_touch
layout(local_size_x=128) in;

layout(binding=1) writeonly buffer fluid3d_keys {
    uint particle_keys[];
};

layout(binding=2) writeonly buffer fluid3d_order {
    uint particle_order[];
};

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    vec3 speed = readSpeed(index) + fluid_gravity.xyz * fluid_size.w;
    moveParticle(place, speed);
    writeParticle(index, place, speed);

    ivec3 cell = findCell(place);
    particle_keys[index] = uint((cell.z * fluid_cells.y + cell.y) * fluid_cells.x + cell.x);
    particle_order[index] = uint(index);
}
@end

@cs fluid3d_gather_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_moved
layout(local_size_x=128) in;

layout(binding=2) readonly buffer fluid3d_order {
    uint particle_order[];
};

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    int from = int(particle_order[index]);
    writeMoved(index, readPlace(from), readSpeed(from));
}
@end

@cs fluid3d_density_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_neighbors
layout(local_size_x=128) in;

layout(binding=3) writeonly buffer fluid3d_pressures {
    float pressure_values[];
};

const float kDensityScale = 1.5666815;
const float kSoftness = 0.5;

// The density that fluid behind the walls would give a place, in shares of the one at rest.
float findWallShare(vec3 place) {
    vec3 low = max(1.0 - place, vec3(0.0));
    vec3 high = max(1.0 - (fluid_size.xyz - place), vec3(0.0));
    return 0.5 * (dot(low * low, low) + dot(high * high, high));
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    ivec3 cell = findCell(place);
    float density = 0.0;
    float squares = 0.0;
    vec3 sum = vec3(0.0);
    for (int row = 0; row < 9; ++row) {
        uvec2 range = findRow(cell, row);
        for (uint neighbor = range.x; neighbor < range.y; ++neighbor) {
            vec3 offset = place - readPlace(int(neighbor));
            float squared = dot(offset, offset);
            if (squared < 1.0) {
                float share = 1.0 - squared;
                density += kDensityScale * share * share * share;
                if (int(neighbor) != index) {
                    vec3 slope = findSlope(offset, squared, index < int(neighbor));
                    sum += slope;
                    squares += dot(slope, slope);
                }
            }
        }
    }

    float pressed = density / kRestDensity + findWallShare(place) - 1.0;
    pressure_values[index] = pressed > 0.0 ? pressed / (squares + dot(sum, sum) + kSoftness) : 0.0;
}
@end

@cs fluid3d_solve_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_moved
@include_block fluid3d_neighbors
@include_block fluid3d_solid
@include_block fluid3d_touch
layout(local_size_x=128) in;

layout(binding=3) readonly buffer fluid3d_pressures {
    float pressure_values[];
};

const float kMaxPush = 0.125;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    vec3 speed = readSpeed(index);
    float pressure = pressure_values[index];
    ivec3 cell = findCell(place);
    vec3 push = vec3(0.0);
    for (int row = 0; row < 9; ++row) {
        uvec2 range = findRow(cell, row);
        for (uint neighbor = range.x; neighbor < range.y; ++neighbor) {
            vec3 offset = place - readPlace(int(neighbor));
            float squared = dot(offset, offset);
            if (int(neighbor) != index && squared < 1.0) {
                push += findSlope(offset, squared, index < int(neighbor)) * (pressure + pressure_values[neighbor]);
            }
        }
    }

    float size = length(push);
    push *= size > kMaxPush ? kMaxPush / size : 1.0;
    place += push;
    speed += push / fluid_size.w;
    keepOutside(place, speed);
    writeMoved(index, place, speed);
}
@end

@cs fluid3d_smooth_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_moved
@include_block fluid3d_neighbors
layout(local_size_x=128) in;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    vec3 speed = readSpeed(index);
    ivec3 cell = findCell(place);

    // The particle itself counts in full, also where its row holds more particles than a pass reads.
    vec3 sum = speed;
    float weights = 1.0;
    for (int row = 0; row < 9; ++row) {
        uvec2 range = findRow(cell, row);
        for (uint neighbor = range.x; neighbor < range.y; ++neighbor) {
            vec3 offset = place - readPlace(int(neighbor));
            float squared = dot(offset, offset);
            if (int(neighbor) != index && squared < 1.0) {
                float share = 1.0 - squared;
                float weight = share * share * share;
                sum += readSpeed(int(neighbor)) * weight;
                weights += weight;
            }
        }
    }

    writeMoved(index, place, mix(speed, sum / weights, fluid_shares.x));
}
@end

// The nodes of the material point method, one in the middle of each cell and one past each end of the box: four words each, a mass and a momentum in cells for a step, which many particles add to at once and which therefore count in whole parts, and then the speed as floats.
@block fluid3d_nodes
layout(binding=1) buffer fluid3d_nodes {
    int node_words[];
};

const float kNodeParts = 262144.0;

int nodeIndex(ivec3 cell, int step) {
    ivec3 at = cell + ivec3(step % 3, step / 3 % 3, step / 9);
    return ((at.z * (fluid_cells.y + 2) + at.y) * (fluid_cells.x + 2) + at.x) * 4;
}

vec3 stepOffset(vec3 inside, int step) {
    return vec3(float(step % 3 - 1), float(step / 3 % 3 - 1), float(step / 9 - 1)) - inside;
}

// The shares of the nodes a step of -1, 0 and 1 cells away along an axis, for a place that counts from the middle of its cell.
vec3 axisShares(float place) {
    float low = 0.5 - place;
    float high = 0.5 + place;
    return vec3(0.5 * low * low, 0.75 - place * place, 0.5 * high * high);
}

float stepShare(vec3 x, vec3 y, vec3 z, int step) {
    return x[step % 3] * y[step / 3 % 3] * z[step / 9];
}

int toParts(float value) {
    return int(floor(value * kNodeParts + 0.5));
}
@end

@block fluid3d_shear
// The turning and stretching of the speeds around a particle, whose three rows follow its speed.
vec3 readShear(int index, int row) {
    int at = index * fluid_counts.y + 6 + row * 3;
    return vec3(particle_values[at], particle_values[at + 1], particle_values[at + 2]);
}
@end

// Clears four words for each entry of the nodes or of the sums at the samples.
@cs fluid3d_clear_cs
@include_block fluid3d_step
layout(local_size_x=128) in;

layout(binding=0) writeonly buffer fluid3d_cleared {
    int cleared_words[];
};

void main() {
    int entry = int(gl_GlobalInvocationID.x);
    if (entry < fluid_counts.w) {
        for (int word = 0; word < 4; ++word) {
            cleared_words[entry * 4 + word] = 0;
        }
    }
}
@end

@cs fluid3d_splat_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_nodes
@include_block fluid3d_shear
layout(local_size_x=128) in;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    vec3 speed = readSpeed(index);
    ivec3 cell = findCell(place);
    vec3 inside = place - vec3(cell) - 0.5;
    vec3 x = axisShares(inside.x);
    vec3 y = axisShares(inside.y);
    vec3 z = axisShares(inside.z);

    // The viscosity takes its share of the stretching and leaves the turning.
    vec3 row_x = readShear(index, 0);
    vec3 row_y = readShear(index, 1);
    vec3 row_z = readShear(index, 2);
    float half_share = 0.5 * fluid_shares.x;
    vec3 carried_x = row_x - (row_x + vec3(row_x.x, row_y.x, row_z.x)) * half_share;
    vec3 carried_y = row_y - (row_y + vec3(row_x.y, row_y.y, row_z.y)) * half_share;
    vec3 carried_z = row_z - (row_z + vec3(row_x.z, row_y.z, row_z.z)) * half_share;
    for (int step = 0; step < 27; ++step) {
        float share = stepShare(x, y, z, step);
        vec3 offset = stepOffset(inside, step);
        vec3 momentum = (speed + vec3(dot(carried_x, offset), dot(carried_y, offset), dot(carried_z, offset))) * (share * fluid_size.w);
        int node = nodeIndex(cell, step);
        atomicAdd(node_words[node], toParts(share));
        atomicAdd(node_words[node + 1], toParts(momentum.x));
        atomicAdd(node_words[node + 2], toParts(momentum.y));
        atomicAdd(node_words[node + 3], toParts(momentum.z));
    }
}
@end

@cs fluid3d_press_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_nodes
layout(local_size_x=128) in;

const float kRestCount = 8.0;
const float kSoundCells = 0.3;
const float kMaxRatio = 2.0;

// The share of the nodes around a place that a full box of fluid fills along one axis, since no particle stands behind a wall.
float findFilled(float place, float size) {
    float inside = clamp(min(place, size - place), 0.0, 2.0);
    if (inside >= 1.0) {
        float reach = 2.0 - inside;
        return 1.0 - 0.5 * reach * reach / 6.0;
    }

    vec3 shares = axisShares(inside - 0.5);
    return 1.0 - shares.y / 6.0 - shares.x * 5.0 / 6.0;
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    ivec3 cell = findCell(place);
    vec3 inside = place - vec3(cell) - 0.5;
    vec3 x = axisShares(inside.x);
    vec3 y = axisShares(inside.y);
    vec3 z = axisShares(inside.z);
    float density = 0.0;
    for (int step = 0; step < 27; ++step) {
        density += float(node_words[nodeIndex(cell, step)]) / kNodeParts * stepShare(x, y, z, step);
    }

    float filled = findFilled(place.x, fluid_size.x) * findFilled(place.y, fluid_size.y) * findFilled(place.z, fluid_size.z);
    float ratio = min(density / (filled * kRestCount), kMaxRatio);
    if (ratio <= 1.0) {
        return;
    }

    float squared = ratio * ratio;
    float push = 4.0 * kSoundCells * kSoundCells / 7.0 * (squared * squared * squared * ratio - 1.0) / ratio;
    for (int step = 0; step < 27; ++step) {
        vec3 momentum = stepOffset(inside, step) * (push * stepShare(x, y, z, step));
        int node = nodeIndex(cell, step);
        atomicAdd(node_words[node + 1], toParts(momentum.x));
        atomicAdd(node_words[node + 2], toParts(momentum.y));
        atomicAdd(node_words[node + 3], toParts(momentum.z));
    }
}
@end

// Turns the momentum of each node into its speed after the gravity, which leads into no wall, solid or obstacle.
@cs fluid3d_slow_cs
@include_block fluid3d_step
@include_block fluid3d_nodes
@include_block fluid3d_solid
layout(local_size_x=128) in;

vec3 keepOut(vec3 speed, vec3 normal, vec3 surface_speed) {
    return speed - normal * min(dot(speed - surface_speed, normal), 0.0);
}

float keepInside(float near, float far, float speed) {
    return speed * clamp(speed < 0.0 ? near : far, 0.0, 1.0);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    ivec3 counts = fluid_cells.xyz + 2;
    if (index >= counts.x * counts.y * counts.z) {
        return;
    }

    int node = index * 4;
    float mass = float(node_words[node]);
    if (mass <= 0.0) {
        return;
    }

    vec3 speed = vec3(float(node_words[node + 1]), float(node_words[node + 2]), float(node_words[node + 3])) / (mass * fluid_size.w) + fluid_gravity.xyz * fluid_size.w;
    vec3 place = vec3(float(index % counts.x), float(index / counts.x % counts.y), float(index / (counts.x * counts.y))) - 0.5;
    for (int obstacle = 0; obstacle < fluid_counts.x; ++obstacle) {
        vec3 offset = place - fluid_obstacles[obstacle].xyz;
        float distance = length(offset);
        if (distance > 0.0 && distance < fluid_obstacles[obstacle].w) {
            speed = keepOut(speed, offset / distance, fluid_obstacle_speeds[obstacle].xyz);
        }
    }

    vec4 solid = findSolid(place);
    if (solid.w < 0.0) {
        speed = keepOut(speed, solid.xyz, vec3(0.0));
    }

    vec3 far = fluid_size.xyz - place;
    speed = vec3(keepInside(place.x, far.x, speed.x), keepInside(place.y, far.y, speed.y), keepInside(place.z, far.z, speed.z));
    float size = length(speed);
    speed *= size > fluid_gravity.w ? fluid_gravity.w / size : 1.0;
    node_words[node + 1] = floatBitsToInt(speed.x);
    node_words[node + 2] = floatBitsToInt(speed.y);
    node_words[node + 3] = floatBitsToInt(speed.z);
}
@end

@cs fluid3d_advance_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_write
@include_block fluid3d_nodes
@include_block fluid3d_solid
@include_block fluid3d_touch
layout(local_size_x=128) in;

void writeShear(int index, int row, vec3 value) {
    int at = index * fluid_counts.y + 6 + row * 3;
    particle_values[at] = value.x;
    particle_values[at + 1] = value.y;
    particle_values[at + 2] = value.z;
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = readPlace(index);
    ivec3 cell = findCell(place);
    vec3 inside = place - vec3(cell) - 0.5;
    vec3 x = axisShares(inside.x);
    vec3 y = axisShares(inside.y);
    vec3 z = axisShares(inside.z);
    vec3 speed = vec3(0.0);
    vec3 shear_x = vec3(0.0);
    vec3 shear_y = vec3(0.0);
    vec3 shear_z = vec3(0.0);
    for (int step = 0; step < 27; ++step) {
        int node = nodeIndex(cell, step);
        vec3 part = intBitsToFloat(ivec3(node_words[node + 1], node_words[node + 2], node_words[node + 3])) * stepShare(x, y, z, step);
        vec3 offset = stepOffset(inside, step) * 4.0;
        speed += part;
        shear_x += offset * part.x;
        shear_y += offset * part.y;
        shear_z += offset * part.z;
    }

    moveParticle(place, speed);
    writeParticle(index, place, speed);
    writeShear(index, 0, shear_x);
    writeShear(index, 1, shear_y);
    writeShear(index, 2, shear_z);
}
@end

// The samples of the surface stand two in each cell, one past each end of the box and one that ends the last cell. The sums of a sample take four words, the offsets to the particles near it and their weights.
@block fluid3d_splats
layout(binding=1) buffer fluid3d_splats {
    int splat_words[];
};

const float kSplatParts = 262144.0;

ivec3 sampleCounts() {
    return fluid_cells.xyz * 2 + 3;
}

int sampleIndex(ivec3 place) {
    ivec3 counts = sampleCounts();
    return (place.z * counts.y + place.y) * counts.x + place.x;
}
@end

@cs fluid3d_cover_cs
@include_block fluid3d_step
@include_block fluid3d_particles
@include_block fluid3d_splats
layout(local_size_x=128) in;

const float kReachSquared = 2.25;

int toParts(float value) {
    return int(floor(value * kSplatParts + 0.5));
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (isPast(index)) {
        return;
    }

    vec3 place = clamp(readPlace(index) + readSpeed(index) * fluid_shares.w, vec3(0.0), fluid_size.xyz) * 2.0 + 1.0;
    ivec3 nearest = ivec3(place + 0.5);
    for (int step = 0; step < 27; ++step) {
        ivec3 at = nearest + ivec3(step % 3, step / 3 % 3, step / 9) - 1;
        vec3 offset = place - vec3(at);
        float share = max(1.0 - dot(offset, offset) / kReachSquared, 0.0);
        float weight = share * share * share;
        if (weight > 0.0) {
            int splat = sampleIndex(at) * 4;
            atomicAdd(splat_words[splat], toParts(offset.x * weight));
            atomicAdd(splat_words[splat + 1], toParts(offset.y * weight));
            atomicAdd(splat_words[splat + 2], toParts(offset.z * weight));
            atomicAdd(splat_words[splat + 3], toParts(weight));
        }
    }
}
@end

// Writes how far each sample lies from the surface around the particles near it, in half cells.
@cs fluid3d_level_cs
@include_block fluid3d_step
@include_block fluid3d_splats
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;

layout(binding=2) writeonly buffer fluid3d_levels {
    float level_values[];
};

const float kSurfaceRadius = 0.9;
const float kOutside = 0.6;

// The weight of one particle at the radius of its surface, and the slope that meets the one of its distance there.
const float kLoneWeight = 0.262144;
const float kLoneSlope = 0.267;

// The weight under which the middle of the particles fades out, since the whole numbers of the sums no longer tell it.
const float kFaintWeight = 0.001;

void main() {
    ivec3 place = ivec3(gl_GlobalInvocationID);
    if (any(greaterThanEqual(place, sampleCounts()))) {
        return;
    }

    int index = sampleIndex(place);
    int splat = index * 4;
    float weight = float(splat_words[splat + 3]) / kSplatParts;
    vec3 offset = vec3(float(splat_words[splat]), float(splat_words[splat + 1]), float(splat_words[splat + 2])) / kSplatParts;

    // Particles on two sides of a sample share a middle close to it, so a sample with less weight than a particle at the surface gives stays outside.
    float level = kOutside;
    if (weight > 0.0) {
        level = max(length(offset) / weight - kSurfaceRadius, kLoneSlope * (1.0 - weight / kLoneWeight));
        level = mix(kOutside, level, min(weight / kFaintWeight, 1.0));
    }

    level_values[index] = level;
}
@end

// Blends each sample with the ones around it where particles lie close, which hides the single particles in the surface, and ends the surface at the walls.
@cs fluid3d_soften_cs
@include_block fluid3d_step
@include_block fluid3d_splats
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;

layout(binding=2) readonly buffer fluid3d_levels {
    float level_values[];
};

layout(binding=3) writeonly buffer marching3d_samples {
    float field_values[];
};

const float kSoftWeight = 1.5;

void main() {
    ivec3 place = ivec3(gl_GlobalInvocationID);
    ivec3 counts = sampleCounts();
    if (any(greaterThanEqual(place, counts))) {
        return;
    }

    int index = sampleIndex(place);
    float level = level_values[index];
    float softness = min(float(splat_words[index * 4 + 3]) / (kSplatParts * kSoftWeight), 1.0);
    if (softness > 0.0) {
        float sum = 0.0;
        for (int step = 0; step < 27; ++step) {
            ivec3 beside = ivec3(step % 3, step / 3 % 3, step / 9) - 1;
            ivec3 away = abs(beside);
            sum += level_values[sampleIndex(clamp(place + beside, ivec3(0), counts - 1))] * float(8u >> uint(away.x + away.y + away.z));
        }

        level = mix(level, sum / 64.0, softness);
    }

    vec3 low = vec3(1 - place);
    vec3 high = -low - fluid_size.xyz * 2.0;
    field_values[index] = max(level, max(max(max(low.x, low.y), low.z), max(max(high.x, high.y), high.z)));
}
@end

@cs fluid3d_count_cs
@include_block marching3d_count
@end

@cs fluid3d_surface_cs
@include_block marching3d_params

void enterCell(vec3 low, vec3 high) {}

vec4 findColor(vec3 position) {
    return vec4(1.0);
}

@include_block marching3d_surface
@end

@program fluid3d_add fluid3d_add_cs
@program fluid3d_predict fluid3d_predict_cs
@program fluid3d_gather fluid3d_gather_cs
@program fluid3d_density fluid3d_density_cs
@program fluid3d_solve fluid3d_solve_cs
@program fluid3d_smooth fluid3d_smooth_cs
@program fluid3d_clear fluid3d_clear_cs
@program fluid3d_splat fluid3d_splat_cs
@program fluid3d_press fluid3d_press_cs
@program fluid3d_slow fluid3d_slow_cs
@program fluid3d_advance fluid3d_advance_cs
@program fluid3d_cover fluid3d_cover_cs
@program fluid3d_level fluid3d_level_cs
@program fluid3d_soften fluid3d_soften_cs
@program fluid3d_count fluid3d_count_cs
@program fluid3d_surface fluid3d_surface_cs
