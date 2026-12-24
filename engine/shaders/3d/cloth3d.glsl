// The programs of the cloths that simulate on the GPU, which `particles3d::GpuCloth3D` runs in the dispatches of the frame and which do the same with the same numbers as `particles3d::ClothSolver3D` on the CPU. The program `start` lays a cloth at its pose, each step of a cloth that keeps a distance from itself finds the points that may meet with `key` and `near`, each part of a step runs `predict`, a `solve` for each pass over the links, `separate` for the points that met and `settle`, and `face` turns the normals after a step. The program `show` writes the vertices of the mesh, and `show_motion` writes how far they moved too.
@include haylen/3d/solid3d.glsl
@include haylen/3d/motion3d.glsl

@block cloth3d_step
layout(binding=0) uniform cloth3d_step {
    // The points, the vertices, the obstacles and whether the pinned points hold the cloth.
    ivec4 cloth_counts;

    // Where the attributes of a vertex lie, in floats: the floats from one vertex to the next, the position, the normal and the tangent, or -1 without one.
    ivec4 cloth_layout;

    // The pose of the pinned points, whose position has the seconds of the part.
    vec4 cloth_position;
    vec4 cloth_rotation;

    // The gravity with the fastest speed, and the air: the wind with the share of its gusts, their speeds to its side and up across it with how far they went and the push of the air, and their radians along the wind with the share of the damping.
    vec4 cloth_gravity;
    vec4 cloth_wind;
    vec4 cloth_gust_side;
    vec4 cloth_gust_up;
    vec4 cloth_gust_along;

    // The stiffness of the sides and of the folds, the friction and the thickness.
    vec4 cloth_shares;

    // The distance that the parts of the cloth keep from each other, and the count of the buckets that the points sort into, a power of two.
    vec4 cloth_self;

    // The walls, whose first corner has the seconds that the mesh leads the points by, and the place of the solid.
    vec4 cloth_low;
    vec4 cloth_high;
    vec4 cloth_solid_place;

    // The obstacles: their position with the radius, the way to their tip and their velocity.
    vec4 cloth_obstacles[16];
    vec4 cloth_obstacle_ways[16];
    vec4 cloth_obstacle_speeds[16];
};

vec3 poseOf(vec3 place) {
    vec3 across = cross(cloth_rotation.xyz, place) * 2.0;
    return cloth_position.xyz + place + across * cloth_rotation.w + cross(cloth_rotation.xyz, across);
}
@end

// The place of each point in the mesh as it was made, with 1 for a pinned one.
@block cloth3d_rests
layout(binding=0) readonly buffer cloth3d_rests {
    vec4 rests[];
};
@end

// Where each point stands, with 1 for one that a pin holds.
@block cloth3d_places
layout(binding=1) buffer cloth3d_places {
    vec4 places[];
};
@end

@block cloth3d_read_places
layout(binding=1) readonly buffer cloth3d_places {
    vec4 places[];
};
@end

// What else each point holds: where it stood before the part, its speed and its normal.
@block cloth3d_states
const int kState = 3;
const int kBefore = 0;
const int kSpeed = 1;
const int kNormal = 2;

layout(binding=2) buffer cloth3d_states {
    vec4 states[];
};
@end

// The cells that the points sort into. Each spans twice the reach within which two points may meet in a step, so eight cells hold every point within reach of one. Cells far apart share a bucket now and then, so whoever reads several of them reads each bucket once.
@block cloth3d_cells
const float kNearReach = 1.5;
const float kCellReach = 2.0;
const float kFarthestCell = 1.0e9;

ivec3 cellOf(vec3 place) {
    return ivec3(clamp(floor(place / (cloth_self.x * kNearReach * kCellReach)), -kFarthestCell, kFarthestCell));
}

uint bucketOf(ivec3 cell) {
    uint mixed = uint(cell.x) * 73856093u + uint(cell.y) * 19349663u + uint(cell.z) * 83492791u;
    return (mixed ^ (mixed >> 15u)) & (uint(cloth_self.y) - 1u);
}
@end

// The points near each point: their count and then their numbers.
@block cloth3d_near_words
const int kMaxNear = 32;
const int kNearWords = kMaxNear + 1;
@end

// Lays the points at rest at the pose.
@cs cloth3d_start_cs
@include_block cloth3d_step
@include_block cloth3d_rests
@include_block cloth3d_places
@include_block cloth3d_states
layout(local_size_x=128) in;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    vec4 place = vec4(poseOf(rests[index].xyz), rests[index].w);
    places[index] = place;
    states[index * kState + kBefore] = place;
    states[index * kState + kSpeed] = vec4(0.0);
    states[index * kState + kNormal] = vec4(0.0);
}
@end

// Names the bucket of each point, by which they sort.
@cs cloth3d_key_cs
@include_block cloth3d_step
@include_block cloth3d_read_places
@include_block cloth3d_cells
layout(local_size_x=128) in;

layout(binding=0) writeonly buffer cloth3d_keys {
    uint keys[];
};

layout(binding=2) writeonly buffer cloth3d_order {
    uint order[];
};

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index < cloth_counts.x) {
        keys[index] = bucketOf(cellOf(places[index].xyz));
        order[index] = uint(index);
    }
}
@end

// Lists the points that may meet each point in the parts of the step. Points close in the mesh never push each other, so a cloth at rest keeps its shape.
@cs cloth3d_near_cs
@include_block cloth3d_step
@include_block cloth3d_rests
@include_block cloth3d_read_places
@include_block cloth3d_cells
@include_block cloth3d_near_words
layout(local_size_x=128) in;

layout(binding=2) readonly buffer cloth3d_order {
    uint order[];
};

layout(binding=3) readonly buffer cloth3d_starts {
    uint starts[];
};

layout(binding=4) writeonly buffer cloth3d_near {
    uint near_words[];
};

const float kRestReach = 1.5;

// The bucket of one of the eight cells that the reach around a point covers.
uint cornerOf(ivec3 first, int corner) {
    return bucketOf(first + ivec3(corner & 1, (corner >> 1) & 1, corner >> 2));
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    float reach = cloth_self.x * kNearReach;
    float apart = cloth_self.x * kRestReach;
    vec3 place = places[index].xyz;
    vec3 rest = rests[index].xyz;
    ivec3 first = cellOf(place - vec3(reach));
    int words = index * kNearWords;
    int count = 0;
    for (int cell = 0; cell < 8; ++cell) {
        uint bucket = cornerOf(first, cell);
        bool again = false;
        for (int before = 0; before < cell; ++before) {
            again = again || cornerOf(first, before) == bucket;
        }

        if (again) {
            continue;
        }

        int end = int(starts[int(bucket) + 1]);
        for (int slot = int(starts[int(bucket)]); slot < end && count < kMaxNear; ++slot) {
            int other = int(order[slot]);
            vec3 offset = places[other].xyz - place;
            vec3 laid = rests[other].xyz - rest;
            if (dot(offset, offset) < reach * reach && dot(laid, laid) >= apart * apart) {
                ++count;
                near_words[words + count] = uint(other);
            }
        }
    }

    near_words[words] = uint(count);
}
@end

// Moves the points by the gravity and the air.
@cs cloth3d_predict_cs
@include_block cloth3d_step
@include_block cloth3d_rests
@include_block cloth3d_places
@include_block cloth3d_states
layout(local_size_x=128) in;

const float kSideWave = 1.0;
const float kUpWave = 1.7;
const float kAlongWave = 0.6;

// The wind at a place, whose gusts are three waves that travel with it: one that sways to each side of it, one across it and one that makes it stronger and weaker.
vec3 findWind(vec3 place) {
    float phase = dot(place, cloth_gust_along.xyz) - cloth_gust_side.w;
    return cloth_wind.xyz * (1.0 + cloth_wind.w * sin(phase * kAlongWave)) + cloth_gust_side.xyz * sin(phase * kSideWave) + cloth_gust_up.xyz * sin(phase * kUpWave);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    int state = index * kState;
    vec3 place = places[index].xyz;
    states[state + kBefore] = vec4(place, 0.0);
    if (rests[index].w > 0.5 && cloth_counts.w != 0) {
        places[index] = vec4(poseOf(rests[index].xyz), 1.0);
        return;
    }

    float seconds = cloth_position.w;
    vec3 speed = states[state + kSpeed].xyz;
    vec3 normal = states[state + kNormal].xyz;
    float into = dot(findWind(place) - speed, normal);
    speed += normal * (into * min(cloth_gust_up.w * abs(into) * seconds, 1.0));
    speed += cloth_gravity.xyz * seconds;
    speed *= 1.0 - cloth_gust_along.w;
    float size = length(speed);
    speed *= size > cloth_gravity.w ? cloth_gravity.w / size : 1.0;
    states[state + kSpeed] = vec4(speed, 0.0);
    places[index] = vec4(place + speed * seconds, 0.0);
}
@end

// Moves each point by what its links ask for where the pass before left the others. The sides and the folds each move it by their mean, and the tethers then keep it within the length of the cloth.
@cs cloth3d_solve_cs
@include_block cloth3d_step
@include_block cloth3d_read_places
layout(local_size_x=128) in;

layout(binding=0) writeonly buffer cloth3d_moved {
    vec4 moved[];
};

// Where the links of each point start and one start more, and then two words for each link: the other point with the kind of the link in the two highest bits, and its length.
layout(binding=2) readonly buffer cloth3d_links {
    uint link_words[];
};

const uint kSide = 0u;
const uint kFold = 1u;
const uint kTether = 2u;
const float kRelaxation = 1.6;
const float kSamePlace = 1.0e-6;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    vec4 point = places[index];
    if (point.w > 0.5) {
        moved[index] = point;
        return;
    }

    int items = cloth_counts.x + 1;
    int first = int(link_words[index]);
    int end = int(link_words[index + 1]);
    vec3 sides = vec3(0.0);
    vec3 folds = vec3(0.0);
    float side_count = 0.0;
    float fold_count = 0.0;
    for (int link = first; link < end; ++link) {
        uint word = link_words[items + link * 2];
        uint kind = word >> 30u;
        if (kind == kTether) {
            continue;
        }

        vec4 other = places[int(word & 0x3fffffffu)];
        vec3 offset = other.xyz - point.xyz;
        float size = length(offset);
        float share = size > kSamePlace ? (1.0 - uintBitsToFloat(link_words[items + link * 2 + 1]) / size) * (other.w > 0.5 ? 1.0 : 0.5) : 0.0;
        if (kind == kSide) {
            sides += offset * share;
            side_count += 1.0;
        } else {
            folds += offset * share;
            fold_count += 1.0;
        }
    }

    vec3 place = point.xyz + sides * (cloth_shares.x * kRelaxation / max(side_count, 1.0)) + folds * (cloth_shares.y / max(fold_count, 1.0));
    for (int link = first; link < end; ++link) {
        uint word = link_words[items + link * 2];
        if (word >> 30u != kTether) {
            continue;
        }

        vec4 pin = places[int(word & 0x3fffffffu)];
        vec3 offset = place - pin.xyz;
        float size = length(offset);
        float longest = uintBitsToFloat(link_words[items + link * 2 + 1]);
        if (pin.w > 0.5 && size > longest) {
            place = pin.xyz + offset * (longest / size);
        }
    }

    moved[index] = vec4(place, 0.0);
}
@end

// Moves each point by the mean of what the points that came too close ask for, each of them half of the way, or the whole of it from one that a pin holds.
@cs cloth3d_separate_cs
@include_block cloth3d_step
@include_block cloth3d_read_places
@include_block cloth3d_near_words
layout(local_size_x=128) in;

layout(binding=0) writeonly buffer cloth3d_moved {
    vec4 moved[];
};

layout(binding=2) readonly buffer cloth3d_near {
    uint near_words[];
};

const float kSamePlace = 1.0e-6;

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    vec4 point = places[index];
    if (point.w > 0.5) {
        moved[index] = point;
        return;
    }

    int words = index * kNearWords;
    int end = words + int(near_words[words]);
    vec3 sum = vec3(0.0);
    float count = 0.0;
    for (int word = words + 1; word <= end; ++word) {
        vec4 other = places[int(near_words[word])];
        vec3 offset = point.xyz - other.xyz;
        float size = max(length(offset), kSamePlace);
        sum += offset * (max(cloth_self.x / size - 1.0, 0.0) * (other.w > 0.5 ? 1.0 : 0.5));
        count += size < cloth_self.x ? 1.0 : 0.0;
    }

    moved[index] = vec4(point.xyz + sum / max(count, 1.0), 0.0);
}
@end

// Keeps the points out of what they touch and takes their speed from the way they went.
@cs cloth3d_settle_cs
@include_block cloth3d_step
@include_block cloth3d_places
@include_block cloth3d_states
layout(local_size_x=128) in;

layout(binding=3) readonly buffer cloth3d_solid {
    uint solid_words[];
};

uint solid_word(int index) {
    return solid_words[index];
}

@include_block haylen_solid3d

// Lifts a place out of a surface and holds it back along it by the friction for the depth that pressed it in, which stops a slow point whole.
vec3 touch(vec3 normal, float depth, vec3 surface_speed, vec3 before, vec3 place) {
    vec3 lifted = place + normal * depth;
    vec3 way = lifted - before - surface_speed * cloth_position.w;
    vec3 slide = way - normal * dot(way, normal);
    float size = length(slide);
    return size > 0.0 ? lifted - slide * min(cloth_shares.z * depth / size, 1.0) : lifted;
}

vec3 touchWalls(vec3 axis, float low, float high, vec3 before, vec3 place) {
    if (low > 0.0) {
        return touch(axis, low, vec3(0.0), before, place);
    }

    return high > 0.0 ? touch(-axis, high, vec3(0.0), before, place) : place;
}

vec3 keepOutside(vec3 before, vec3 start) {
    vec3 place = start;
    for (int obstacle = 0; obstacle < cloth_counts.z; ++obstacle) {
        vec3 center = cloth_obstacles[obstacle].xyz;
        vec3 along = cloth_obstacle_ways[obstacle].xyz;
        float squared = dot(along, along);
        float share = squared > 0.0 ? clamp(dot(place - center, along) / squared, 0.0, 1.0) : 0.0;
        vec3 offset = place - (center + along * share);
        float distance = length(offset);
        float depth = cloth_obstacles[obstacle].w + cloth_shares.w - distance;
        if (depth > 0.0) {
            place = touch(distance > 0.0 ? offset / distance : vec3(0.0, 1.0, 0.0), depth, cloth_obstacle_speeds[obstacle].xyz, before, place);
        }
    }

    vec4 solid = haylen_find_solid(place - cloth_solid_place.xyz);
    if (solid.w < cloth_shares.w) {
        place = touch(solid.xyz, cloth_shares.w - solid.w, vec3(0.0), before, place);
    }

    vec3 low = cloth_low.xyz - place;
    vec3 high = place - cloth_high.xyz;
    place = touchWalls(vec3(1.0, 0.0, 0.0), low.x, high.x, before, place);
    place = touchWalls(vec3(0.0, 1.0, 0.0), low.y, high.y, before, place);
    return touchWalls(vec3(0.0, 0.0, 1.0), low.z, high.z, before, place);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    vec4 point = places[index];
    vec3 before = states[index * kState + kBefore].xyz;
    if (point.w < 0.5) {
        point.xyz = keepOutside(before, point.xyz);
        places[index] = point;
    }

    states[index * kState + kSpeed] = vec4((point.xyz - before) / cloth_position.w, 0.0);
}
@end

// Turns the normal of each point to the triangles around it.
@cs cloth3d_face_cs
@include_block cloth3d_step
@include_block cloth3d_read_places
@include_block cloth3d_states
layout(local_size_x=128) in;

// Where the corners of each point start and one start more, and then the two other corners of each triangle around it.
layout(binding=0) readonly buffer cloth3d_corners {
    uint corner_words[];
};

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.x) {
        return;
    }

    int items = cloth_counts.x + 1;
    int end = int(corner_words[index + 1]);
    vec3 place = places[index].xyz;
    vec3 sum = vec3(0.0);
    for (int corner = int(corner_words[index]); corner < end; ++corner) {
        vec3 next = places[int(corner_words[items + corner * 2])].xyz;
        vec3 last = places[int(corner_words[items + corner * 2 + 1])].xyz;
        sum += cross(next - place, last - place);
    }

    float size = length(sum);
    states[index * kState + kNormal] = vec4(size > 0.0 ? sum / size : vec3(0.0), 0.0);
}
@end

// Writes the vertices where the points stand after they went on at their speeds, and the held ones at the pose.
@block cloth3d_shown
layout(local_size_x=128) in;

// The point of each vertex, then the two points that its tangent goes toward and the share of the way to each.
layout(binding=3) readonly buffer cloth3d_vertices {
    uint vertex_words[];
};

layout(binding=4) buffer cloth3d_mesh {
    float mesh_values[];
};

const int kVertexWords = 5;

vec3 placeAt(uint point) {
    int index = int(point);
    return places[index].w > 0.5 ? poseOf(rests[index].xyz) : places[index].xyz + states[index * kState + kSpeed].xyz * cloth_low.w;
}

void writeValue(int at, vec3 value) {
    mesh_values[at] = value.x;
    mesh_values[at + 1] = value.y;
    mesh_values[at + 2] = value.z;
}

void showVertex(int index) {
    int words = index * kVertexWords;
    int target = index * cloth_layout.x;
    uint point = vertex_words[words];
    vec3 place = placeAt(point);
    vec3 normal = states[int(point) * kState + kNormal].xyz;
    writeValue(target + cloth_layout.y, place);
    writeValue(target + cloth_layout.z, normal);
    if (cloth_layout.w < 0) {
        return;
    }

    vec2 shares = uintBitsToFloat(uvec2(vertex_words[words + 3], vertex_words[words + 4]));
    vec3 tangent = (placeAt(vertex_words[words + 1]) - place) * shares.x + (placeAt(vertex_words[words + 2]) - place) * shares.y;
    tangent -= normal * dot(tangent, normal);
    float size = length(tangent);
    if (size > 0.0) {
        writeValue(target + cloth_layout.w, tangent / size);
    }
}
@end

@cs cloth3d_show_cs
@include_block cloth3d_step
@include_block cloth3d_rests
@include_block cloth3d_read_places
@include_block cloth3d_states
@include_block cloth3d_shown

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index < cloth_counts.y) {
        showVertex(index);
    }
}
@end

@cs cloth3d_show_motion_cs
#define HAYLEN_MOTION_BINDING 0
@include_block haylen_motion3d
@include_block cloth3d_step
@include_block cloth3d_rests
@include_block cloth3d_read_places
@include_block cloth3d_states
@include_block cloth3d_shown

vec3 readPlace(int index) {
    int at = index * cloth_layout.x + cloth_layout.y;
    return vec3(mesh_values[at], mesh_values[at + 1], mesh_values[at + 2]);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= cloth_counts.y) {
        return;
    }

    vec3 before = readPlace(index);
    showVertex(index);
    haylen_write_motion(uint(index), uint(cloth_counts.y), before - readPlace(index));
}
@end

@program cloth3d_start cloth3d_start_cs
@program cloth3d_key cloth3d_key_cs
@program cloth3d_near cloth3d_near_cs
@program cloth3d_predict cloth3d_predict_cs
@program cloth3d_solve cloth3d_solve_cs
@program cloth3d_separate cloth3d_separate_cs
@program cloth3d_settle cloth3d_settle_cs
@program cloth3d_face cloth3d_face_cs
@program cloth3d_show cloth3d_show_cs
@program cloth3d_show_motion cloth3d_show_motion_cs
