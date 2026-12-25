// The rays of the compute programs that follow light through a world of 3D, over four storage buffers: one tree of boxes over the instances of the world and one over the triangles of each mesh, whose nodes share one buffer.
// A program that pastes `haylen_trace3d` defines two hooks: `haylen_trace_root` names the node that every ray starts at, the root of the tree of the world, and `haylen_trace_accept` tells whether a ray stops at a triangle, such as to let it pass the holes of a masked surface. Every distance counts in lengths of the direction of the ray in the world.
@block haylen_trace3d
// Two vectors for each node: the lowest corner of its box with the link, and the highest corner with the count of what a leaf holds, which is 0 for a node with children. The first child of a node follows it and its link names the second, while the link of a leaf names the first of its triangles, or of its instances in the tree of the world.
layout(binding=0) readonly buffer haylen_trace_nodes {
    uvec4 haylen_trace_boxes[];
};

// The three vertices of each triangle, with the place of its submesh among those of its mesh.
layout(binding=1) readonly buffer haylen_trace_triangles {
    uvec4 haylen_trace_corners[];
};

// The position of each vertex in the space of its mesh, with its normal as two signed values of 16 bits of the octahedral encoding.
layout(binding=2) readonly buffer haylen_trace_vertices {
    uvec4 haylen_trace_points[];
};

// Eight vectors for each instance: the three rows that turn the world into the space of its mesh, the root of the tree of its mesh with its first material, its flags and its layers, the three rows that turn its mesh into the world, and its tint.
layout(binding=3) readonly buffer haylen_trace_instances {
    uvec4 haylen_trace_places[];
};

// Where a ray meets a triangle: the distance along it, the places of the instance and of the triangle, and the weights of the second and the third corner.
struct HaylenTraceHit {
    float distance;
    uint instance;
    uint triangle;
    vec2 corners;
};

// The root of the tree of the world, which the program defines.
uint haylen_trace_root();

// Whether a ray along the direction in the world stops at the triangle that it meets, which the program defines.
bool haylen_trace_accept(HaylenTraceHit hit, vec3 direction);

// The most entries that wait while a ray walks the tree of the world and the one of a mesh, so the levels of both trees together stay four below it, and the bit that marks an instance among them.
const int kHaylenTraceStack = 64;
const uint kHaylenTraceInstance = 0x80000000u;

vec4 haylen_trace_row(uint instance, uint row) {
    return uintBitsToFloat(haylen_trace_places[instance * 8u + row]);
}

// A vector through the three rows of the instance from the first one given on: 0 takes the world into the space of the mesh, and 4 takes the mesh into the world.
vec3 haylen_trace_turn(uint instance, uint first, vec4 vector) {
    return vec3(dot(haylen_trace_row(instance, first), vector), dot(haylen_trace_row(instance, first + 1u), vector), dot(haylen_trace_row(instance, first + 2u), vector));
}

// One over the direction, which the test of a box multiplies by, with a tiny number in the place of a zero.
vec3 haylen_trace_inverse(vec3 direction) {
    vec3 sides = vec3(direction.x < 0.0 ? -1.0 : 1.0, direction.y < 0.0 ? -1.0 : 1.0, direction.z < 0.0 ? -1.0 : 1.0);
    return sides / max(abs(direction), vec3(1e-20));
}

// The distance at which the ray enters the box of the node, 0 from inside it, or -1 for a ray that misses it or enters it past the farthest distance.
float haylen_trace_enter(uint node, vec3 origin, vec3 inverse_direction, float farthest) {
    vec3 low = (uintBitsToFloat(haylen_trace_boxes[node * 2u].xyz) - origin) * inverse_direction;
    vec3 high = (uintBitsToFloat(haylen_trace_boxes[node * 2u + 1u].xyz) - origin) * inverse_direction;
    vec3 near = min(low, high);
    vec3 far = max(low, high);
    float enters = max(max(near.x, near.y), max(near.z, 0.0));
    float leaves = min(min(far.x, far.y), min(far.z, farthest));
    return enters <= leaves * 1.000001 ? enters : -1.0;
}

// Follows a ray from the origin along the direction to the nearest triangle that the hook accepts before the farthest distance, or to the first one that it finds with `any_hit`, as the ray of a shadow does.
bool haylen_trace(vec3 origin, vec3 direction, float farthest, bool any_hit, out HaylenTraceHit hit) {
    hit.distance = farthest;
    hit.instance = 0u;
    hit.triangle = 0u;
    hit.corners = vec2(0.0);

    uint waiting[kHaylenTraceStack];
    float entries[kHaylenTraceStack];
    vec3 world_inverse = haylen_trace_inverse(direction);
    waiting[0] = haylen_trace_root();
    entries[0] = haylen_trace_enter(waiting[0], origin, world_inverse, farthest);
    int top = entries[0] >= 0.0 ? 1 : 0;

    vec3 ray_origin = origin;
    vec3 ray_direction = direction;
    vec3 ray_inverse = world_inverse;
    bool found = false;
    bool inside = false;
    int outside = 0;
    uint instance = 0u;
    // The compiler of HLSL drops the writes to the stacks of a walk whose turns end early with "continue", which then never ends, so each turn picks one of its cases instead.
    while (top > 0) {
        // The nodes of a mesh wait above the entries of the world, so the walk is back in the world once none of them is left.
        if (inside && top == outside) {
            inside = false;
            ray_origin = origin;
            ray_direction = direction;
            ray_inverse = world_inverse;
        }

        --top;
        uint entry = waiting[top];
        bool reaches = entries[top] <= hit.distance;
        bool placed = (entry & kHaylenTraceInstance) != 0u;
        uint link = 0u;
        uint count = 0u;
        if (reaches && !placed) {
            link = haylen_trace_boxes[entry * 2u].w;
            count = haylen_trace_boxes[entry * 2u + 1u].w;
        }

        if (reaches && placed) {
            instance = entry & ~kHaylenTraceInstance;
            inside = true;
            outside = top;
            ray_origin = haylen_trace_turn(instance, 0u, vec4(origin, 1.0));
            ray_direction = haylen_trace_turn(instance, 0u, vec4(direction, 0.0));
            ray_inverse = haylen_trace_inverse(ray_direction);
            entry = haylen_trace_places[instance * 8u + 3u].x;
            entries[top] = haylen_trace_enter(entry, ray_origin, ray_inverse, hit.distance);
            waiting[top] = entry;
            top += entries[top] >= 0.0 ? 1 : 0;
        } else if (reaches && count == 0u) {
            // The child that the ray enters first goes on the stack last, so the walk takes it first.
            uint child = entry + 1u;
            float first = haylen_trace_enter(child, ray_origin, ray_inverse, hit.distance);
            float second = haylen_trace_enter(link, ray_origin, ray_inverse, hit.distance);
            bool swapped = second >= 0.0 && (first < 0.0 || second < first);
            float later = swapped ? first : second;
            if (later >= 0.0) {
                waiting[top] = swapped ? child : link;
                entries[top] = later;
                ++top;
            }

            float sooner = swapped ? second : first;
            if (sooner >= 0.0) {
                waiting[top] = swapped ? link : child;
                entries[top] = sooner;
                ++top;
            }
        } else if (reaches && !inside) {
            for (uint place = 0u; place < count; ++place) {
                waiting[top] = (link + place) | kHaylenTraceInstance;
                entries[top] = 0.0;
                ++top;
            }
        } else if (reaches) {
            for (uint place = 0u; place < count; ++place) {
                uvec4 corners = haylen_trace_corners[link + place];
                vec3 corner = uintBitsToFloat(haylen_trace_points[corners.x].xyz);
                vec3 across = uintBitsToFloat(haylen_trace_points[corners.y].xyz) - corner;
                vec3 along = uintBitsToFloat(haylen_trace_points[corners.z].xyz) - corner;
                vec3 turned = cross(ray_direction, along);
                float volume = dot(across, turned);
                if (volume == 0.0) {
                    continue;
                }

                vec3 from = (ray_origin - corner) / volume;
                vec3 side = cross(from, across);
                HaylenTraceHit met;
                met.distance = dot(along, side);
                met.instance = instance;
                met.triangle = link + place;
                met.corners = vec2(dot(from, turned), dot(ray_direction, side));
                bool crosses = met.corners.x >= 0.0 && met.corners.y >= 0.0 && met.corners.x + met.corners.y <= 1.0;
                if (crosses && met.distance > 0.0 && met.distance < hit.distance && haylen_trace_accept(met, direction)) {
                    hit = met;
                    found = true;
                    if (any_hit) {
                        return true;
                    }
                }
            }
        }
    }
    return found;
}
@end

// The direction that two signed values of 16 bits of the octahedral encoding hold, such as the normal of a vertex of `haylen_trace3d`, which holds the lowest value twice without one.
@block haylen_trace_directions
vec3 haylen_trace_unpack_direction(uint packed) {
    ivec2 halves = ivec2(int(packed << 16u) >> 16, int(packed) >> 16);
    vec2 folded = clamp(vec2(halves) / 32767.0, vec2(-1.0), vec2(1.0));
    vec3 direction = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    float under = max(-direction.z, 0.0);
    direction.x += direction.x >= 0.0 ? -under : under;
    direction.y += direction.y >= 0.0 ? -under : under;
    return normalize(direction);
}
@end
