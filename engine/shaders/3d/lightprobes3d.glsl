// The programs of the grids of light probes that follow their world. `lightprobes3d_trace` sends rays from each probe through the scene of its world and lights what they meet with the lights, with what it sends out itself and with the light that the grid gathered before, so the light goes around one more corner in every pass. `lightprobes3d_march` sends the rays of the wide levels of a grid through the volume of voxels of a view instead, whose light already went around the corners, so their price stays the same however large the world is. `lightprobes3d_fold` folds the light and the distances of the rays into the state of the probes, `lightprobes3d_move` brings the light along when a grid moves, and `lightprobes3d_light` and `lightprobes3d_sight` draw that state into the pages that every surface reads.
// A trace reads eight storage buffers, the most that a device promises. A program that needs a ninth reads the light and the distances of the grid from the pages, which hold them too, instead of the state.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/pathmaterial3d.glsl
@include haylen/3d/pathlight3d.glsl
@include haylen/3d/probegrid3d.glsl
@include haylen/3d/view3d.glsl
@include haylen/3d/voxels3d.glsl

@block lightprobes3d_grid
// The sky and the lights of the paths of `haylen/3d/pathlight3d.glsl`, where the third number of the sky is the mip level that the rays read, the three axes of the grid with the distance along the normal at which a surface reads the light, 1 over the blend distance and whether the light that the probes hold counts yet, the half of the size of its first level, its counts with the rays of a probe, the turn of the rays of the pass as a quaternion, the shares that the pass gives the light that feeds the next pass and the light that shows, and whether a jump of the light raises the second, the color behind the surfaces of a world without a sky with the distance in meters that a ray reaches, the first probe of the dispatch in the order of its level in the state with their count, the root of the tree of the world and the layers that the grid sees, the number of the pass with the level of the dispatch and the count of the levels, the middle of each level with the place in the state where its axes start as one number, and the light around the grid as the harmonics of its illuminance.
layout(binding=0) uniform lightprobes3d_params {
    vec4 path_sky_turn;
    vec4 path_sky;
    ivec4 path_lights;
    vec4 grid_right;
    vec4 grid_up;
    vec4 grid_back;
    vec4 grid_size;
    ivec4 grid_counts;
    vec4 grid_turn;
    vec4 grid_shares;
    vec4 grid_clear;
    ivec4 grid_run;
    ivec4 grid_pass;
    vec4 grid_levels[4];
    vec4 grid_irradiance[9];
};

// The vectors of the state of a probe: the light that feeds the next pass, the light that shows, the distances that it sees in 64 cells of an octahedron, each the mean and the mean of the squares as half floats, and the share of its rays that met the back of a surface with the weight of the probe and the passes that its light and its distances took since the probe came to its place, up to `kProbeGrown`.
const int kProbeVectors = 31;
const int kProbeShown = 7;
const int kProbeSeen = 14;
const int kProbeInfo = 30;
const float kProbeGrown = 64.0;

// The place in the state where the axes of a level start, from which its probes go around, so a grid that moves by whole cells only starts at another place.
ivec3 grid_start(int level) {
    int start = int(grid_levels[level].w + 0.5);
    return ivec3(start % grid_counts.x, start / (grid_counts.x * grid_counts.z), (start / grid_counts.x) % grid_counts.z);
}

// The first probe of a level in the state, whose levels follow each other.
int grid_level_probe(int level) {
    return level * grid_counts.x * grid_counts.y * grid_counts.z;
}

int grid_slot(int level, ivec3 start, ivec3 probe) {
    ivec3 turned = probe + start;
    turned -= grid_counts.xyz * ivec3(greaterThanEqual(turned, grid_counts.xyz));
    return grid_level_probe(level) + (turned.y * grid_counts.z + turned.z) * grid_counts.x + turned.x;
}

// The half of the size of a level, each of which is twice as large as the one before it.
vec3 grid_level_size(int level) {
    return grid_size.xyz * float(1u << uint(level));
}

vec3 grid_cell(int level) {
    return 2.0 * grid_level_size(level) / vec3(grid_counts.xyz - 1);
}

vec3 grid_to_world(vec3 inside) {
    return grid_right.xyz * inside.x + grid_up.xyz * inside.y + grid_back.xyz * inside.z;
}

vec3 grid_from_world(vec3 way) {
    return vec3(dot(grid_right.xyz, way), dot(grid_up.xyz, way), dot(grid_back.xyz, way));
}

// The direction of a ray of the pass along the axes of the grid: the points of a spiral of Fibonacci, which cover the sphere evenly, turned as one.
vec3 grid_ray(int ray) {
    float height = 1.0 - (2.0 * float(ray) + 1.0) / float(grid_counts.w);
    float angle = 6.28318531 * fract(float(ray) * 0.61803399);
    float across = sqrt(max(1.0 - height * height, 0.0));
    vec3 direction = vec3(cos(angle) * across, height, sin(angle) * across);
    return direction + 2.0 * cross(grid_turn.xyz, cross(grid_turn.xyz, direction) + grid_turn.w * direction);
}
@end

@block lightprobes3d_ray
// The ray of an invocation, as the level and the number of its probe there and its number among the rays of the probe, and the place where it starts.
vec3 probe_find_ray(int index, out int level, out int probe, out int ray) {
    level = grid_pass.y;
    probe = grid_run.x + index / grid_counts.w;
    ray = index % grid_counts.w;
    ivec3 place = ivec3(probe % grid_counts.x, probe / (grid_counts.x * grid_counts.z), (probe / grid_counts.x) % grid_counts.z) - grid_start(level);
    place += grid_counts.xyz * ivec3(lessThan(place, ivec3(0)));
    return grid_levels[level].xyz + grid_to_world(vec3(place) * grid_cell(level) - grid_level_size(level));
}

// The light that comes back along a ray, or none for a number past the range of floats, which would stay in the light of the grid for good.
vec4 probe_check(vec4 found) {
    uvec4 exponents = floatBitsToUint(found) & uvec4(0x7F800000u);
    if (any(equal(exponents, uvec4(0x7F800000u)))) {
        return vec4(0.0, 0.0, 0.0, grid_clear.w);
    }
    return vec4(min(found.rgb, vec3(65504.0)), found.a);
}
@end

@cs lightprobes3d_trace_cs
#define HAYLEN_LAYERS
@include_block lightprobes3d_grid
@include_block lightprobes3d_ray
@include_block haylen_srgb
@include_block haylen_brdf3d
@include_block haylen_shadings3d
layout(local_size_x=64) in;

layout(binding=6) readonly buffer lightprobes3d_held {
    uvec4 probe_held[];
};

// The light that comes back along each ray, with the distance to what it met, below 0 for the back of a surface.
layout(binding=7) buffer lightprobes3d_rays {
    vec4 probe_rays[];
};

// A probe takes every surface as one that scatters its light evenly, so nothing reads the tables of the reflections.
vec4 haylen_ltc_lookup(int layer, vec2 place) {
    return vec4(0.0);
}

@include_block haylen_lobes3d
@include_block haylen_trace3d
@include_block haylen_path_material3d
@include_block haylen_path_sky3d
@include_block haylen_path_lights3d
@include_block haylen_path_matter3d
@include_block haylen_probe_octahedron3d
@include_block haylen_probe_harmonics3d
@include_block haylen_probe_sight3d

vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness) {
    return haylen_toon_steps(n_dot_l, bands, softness);
}

uint haylen_trace_root() {
    return uint(grid_run.z);
}

uint path_seen_layers() {
    return uint(grid_run.w);
}

// A bounce sends at most this share of the light on, so the light of a closed white room settles at ten times the light of its lamps.
const float kProbeMostReflected = 0.9;

PathMatter probe_find_matter(PathPoint point) {
    PathMatter matter = path_find_matter(point);
    vec3 both = matter.scattered + matter.passed;
    float most = max(both.r, max(both.g, both.b));
    if (most > kProbeMostReflected) {
        matter.scattered *= kProbeMostReflected / most;
        matter.passed *= kProbeMostReflected / most;
    }
    return matter;
}

// The light around the grid, which the surfaces outside its box take: the sky, and the ambient and hemisphere lights that reach the instance.
void probe_add_surroundings(uint instance, vec3 normal, float share, inout vec3 front, inout vec3 back) {
    vec3 even = grid_irradiance[0].rgb * 0.282095 + grid_irradiance[4].rgb * (1.092548 * normal.x * normal.y) + grid_irradiance[5].rgb * (1.092548 * normal.y * normal.z) + grid_irradiance[6].rgb * (0.315392 * (3.0 * normal.z * normal.z - 1.0));
    even += grid_irradiance[7].rgb * (1.092548 * normal.x * normal.z) + grid_irradiance[8].rgb * (0.546274 * (normal.x * normal.x - normal.y * normal.y));
    vec3 odd = 0.488603 * (grid_irradiance[1].rgb * normal.y + grid_irradiance[2].rgb * normal.z + grid_irradiance[3].rgb * normal.x);
    front += max(even + odd, vec3(0.0)) * share;
    back += max(even - odd, vec3(0.0)) * share;
    for (int index = 0; index < path_lights.w; ++index) {
        if (path_light_reaches(index, instance)) {
            vec3 above = path_light(index, 2).rgb;
            vec3 below = path_light(index, 3).rgb;
            float facing = 0.5 - 0.5 * dot(normal, path_light(index, 1).xyz);
            front += mix(below, above, facing) * share;
            back += mix(above, below, facing) * share;
        }
    }
}

float probe_weigh(vec3 cell, ivec3 probe, int first, vec3 place, vec3 normal) {
    vec3 near = clamp(1.0 - abs(place / cell - vec3(probe)), 0.0, 1.0);
    vec3 way = place - vec3(probe) * cell;
    ivec2 corner = min(ivec2(haylen_probe_place(way) * 8.0), ivec2(7));
    int seen = corner.y * 8 + corner.x;
    vec2 distances = unpackHalf2x16(probe_held[first + kProbeSeen + seen / 4][seen % 4]);
    return near.x * near.y * near.z * haylen_probe_sight(distances, length(way) / haylen_probe_reach(cell)) * haylen_probe_facing(way, normal);
}

// The light that a level of the grid holds for a surface at a point, as the surfaces of the views read it, with the share of the level. A grid of several levels fades each one over its last cells, and any other grid fades outside its box.
float probe_gather_level(int level, vec3 position, vec3 surface_normal, vec3 normal, out vec3 front, out vec3 back) {
    front = vec3(0.0);
    back = vec3(0.0);
    vec3 size = grid_level_size(level);
    vec3 cell = grid_cell(level);
    vec3 inside = grid_from_world(position - grid_levels[level].xyz);
    float share = max(1.0 - distance(inside, clamp(inside, -size, size)) * grid_up.w, 0.0);
    if (grid_pass.z > 1) {
        vec3 edge = (size - abs(inside)) / cell;
        share = clamp(min(edge.x, min(edge.y, edge.z)), 0.0, 1.0);
    }
    if (share <= 0.0 || grid_back.w < 0.5) {
        return share;
    }

    vec3 facing = grid_from_world(surface_normal);
    vec3 place = clamp(inside + facing * grid_right.w, -size, size) + size;
    ivec3 low = clamp(ivec3(place / cell), ivec3(0), grid_counts.xyz - 2);
    ivec3 start = grid_start(level);
    vec4 held[7];
    for (int vector = 0; vector < 7; ++vector) {
        held[vector] = vec4(0.0);
    }
    for (int corner = 0; corner < 8; ++corner) {
        ivec3 probe = low + ivec3(corner % 2, corner / 4, (corner / 2) % 2);
        int first = grid_slot(level, start, probe) * kProbeVectors;
        float alive = uintBitsToFloat(probe_held[first + kProbeInfo].y);
        float weight = probe_weigh(cell, probe, first, place, facing) * alive;
        if (weight > 0.0) {
            for (int vector = 0; vector < 7; ++vector) {
                held[vector] += uintBitsToFloat(probe_held[first + vector]) * weight;
            }
        }
    }

    if (held[6].a < 1e-6) {
        return 0.0;
    }
    haylen_probe_light(held, grid_from_world(normal), front, back);
    front /= held[6].a;
    back /= held[6].a;
    return share;
}

// The light that the grid holds for a surface, with the share that it takes of the light around the surface. Each level takes its share of what the smaller ones left.
float probe_gather(vec3 position, vec3 surface_normal, vec3 normal, out vec3 front, out vec3 back) {
    front = vec3(0.0);
    back = vec3(0.0);
    float left = 1.0;
    for (int level = 0; level < grid_pass.z && left > 0.004; ++level) {
        vec3 level_front;
        vec3 level_back;
        float share = probe_gather_level(level, position, surface_normal, normal, level_front, level_back);
        front += level_front * (share * left);
        back += level_back * (share * left);
        left *= 1.0 - share;
    }
    return 1.0 - left;
}

// The light that comes back along a ray, with the distance to the first surface that lets no light through straight.
vec4 probe_follow(vec3 origin, vec3 direction) {
    vec3 through = vec3(1.0);
    float travelled = 0.0;
    for (int crossing = 0; crossing < 5; ++crossing) {
        HaylenTraceHit hit;
        path_ray = kPathSeesProbe;
        bool found = haylen_trace(origin, direction, grid_clear.w - travelled, false, hit);
        path_ray = kPathSees;
        if (!found) {
            vec3 behind = path_sky.w > 0.5 ? path_environment(direction, path_sky.z) * path_sky.x : grid_clear.rgb;
            return vec4(through * behind, grid_clear.w);
        }

        PathPoint point = path_find_point(hit, origin, direction, path_random());
        travelled += hit.distance;
        uint kind = path_records[point.material + kPathKind].x;
        if (!point.front && (kind & (kPathDoubleSided | kPathVolume)) == 0u) {
            return vec4(0.0, 0.0, 0.0, -travelled);
        }
        if ((kind & kPathUnlit) != 0u) {
            return vec4(through * path_base_color(point).rgb, travelled);
        }

        // A clear body takes its share of each color on the way through it, and the probes see it as if it bent nothing.
        PathMatter matter = probe_find_matter(point);
        bool inside = (kind & kPathVolume) != 0u && !point.front;
        float clear = dot(matter.straight, kPathLuminance);
        if (clear > 0.0) {
            vec4 volume = path_material(point.material, 5u);
            float attenuation = path_material(point.material, 4u).w;
            if (inside && attenuation > 0.0) {
                through *= path_attenuate(volume.rgb, hit.distance * attenuation);
            }
            float share = inside ? 1.0 : clear / (clear + dot(matter.scattered + matter.passed + matter.emission, kPathLuminance));
            if (path_random() < share) {
                through *= inside ? vec3(1.0) : matter.straight / share;
                origin = path_leave(point, direction);
                continue;
            }
            through /= 1.0 - share;
        }

        vec3 front;
        vec3 back;
        float share = probe_gather(point.position, point.face_normal, point.normal, front, back);
        if (share < 1.0) {
            probe_add_surroundings(point.instance, point.normal, 1.0 - share, front, back);
        }
        path_add_lamp(path_lights.y, point, dot(matter.passed, vec3(1.0)) > 0.0, front, back);
        return vec4(through * (matter.emission + (matter.scattered * front + matter.passed * back) / kPathPi), travelled);
    }
    return vec4(0.0, 0.0, 0.0, travelled);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= grid_run.y * grid_counts.w) {
        return;
    }

    int level;
    int probe;
    int ray;
    vec3 origin = probe_find_ray(index, level, probe, ray);
    path_random_state = uint(grid_level_probe(level) + probe) * 1973u + uint(ray) * 9277u + uint(grid_pass.x) * 26699u + 1u;
    path_step_random();
    path_random_state ^= path_random_state >> 16u;
    path_step_random();
    probe_rays[index] = probe_check(probe_follow(origin, grid_to_world(grid_ray(ray))));
}
@end

@program lightprobes3d_trace lightprobes3d_trace_cs

@cs lightprobes3d_march_cs
@include_block lightprobes3d_grid
@include_block lightprobes3d_ray
@include_block haylen_path_sky3d
@include_block haylen_view3d
#define HAYLEN_VOXELS_SMALLER
@include_block haylen_voxels3d
layout(local_size_x=64) in;

layout(binding=7) buffer lightprobes3d_rays {
    vec4 probe_rays[];
};

// The surface closest to each voxel of the levels of the volume and its normal, as `voxels3d.glsl` packs them.
layout(binding=8) uniform texture3D probe_surfaces0;
layout(binding=9) uniform texture3D probe_surfaces1;
layout(binding=10) uniform texture3D probe_surfaces2;
layout(binding=11) uniform texture3D probe_surfaces3;
layout(binding=12) uniform texture3D probe_normals0;
layout(binding=13) uniform texture3D probe_normals1;
layout(binding=14) uniform texture3D probe_normals2;
layout(binding=15) uniform texture3D probe_normals3;

// The most steps of a ray, its length over the size of the voxels that it reads at most, and the shortest step and the height above a surface at which it meets it, in voxels.
const int kMarchSteps = 128;
const float kMarchDetail = 32.0;
const float kMarchStep = 0.25;

// The distance to a surface that a voxel tells at most, in voxels, and half of the diagonal of a voxel.
const float kMarchReach = 4.0;
const float kMarchCorner = 0.8661;

float probe_read_surface(int level, ivec3 texel) {
    if (level == 0) {
        return texelFetch(sampler3D(probe_surfaces0, haylen_voxel_sampler), texel, 0).a;
    }
    if (level == 1) {
        return texelFetch(sampler3D(probe_surfaces1, haylen_voxel_sampler), texel, 0).a;
    }
    if (level == 2) {
        return texelFetch(sampler3D(probe_surfaces2, haylen_voxel_sampler), texel, 0).a;
    }
    return texelFetch(sampler3D(probe_surfaces3, haylen_voxel_sampler), texel, 0).a;
}

vec2 probe_read_normal(int level, ivec3 texel) {
    if (level == 0) {
        return texelFetch(sampler3D(probe_normals0, haylen_voxel_sampler), texel, 0).rg;
    }
    if (level == 1) {
        return texelFetch(sampler3D(probe_normals1, haylen_voxel_sampler), texel, 0).rg;
    }
    if (level == 2) {
        return texelFetch(sampler3D(probe_normals2, haylen_voxel_sampler), texel, 0).rg;
    }
    return texelFetch(sampler3D(probe_normals3, haylen_voxel_sampler), texel, 0).rg;
}

// The smallest level that holds a point and whose voxels are not too small for the way that the ray came, or the count of the levels where none does.
int probe_find_level(vec3 position, float travelled) {
    int count = int(haylen_voxel_counts.w);
    for (int level = 0; level < count; ++level) {
        float size = haylen_voxel_lowest[level].w;
        if ((size * kMarchDetail >= travelled || level + 1 == count) && haylen_voxel_holds(level, position, size) > 0.0) {
            return level;
        }
    }
    return count;
}

// The light that comes back along a ray, with the distance to the first surface, below 0 for the back of one. A step never goes farther than the closest surface, and near one the ray follows the plane that the voxel holds of it.
vec4 probe_march(vec3 origin, vec3 direction) {
    float travelled = 0.0;
    bool left = false;
    for (int count = 0; count < kMarchSteps && travelled < grid_clear.w; ++count) {
        vec3 position = origin + direction * travelled;
        int level = probe_find_level(position, travelled);
        left = level >= int(haylen_voxel_counts.w);
        if (left) {
            break;
        }

        float size = haylen_voxel_lowest[level].w;
        vec3 place = position * haylen_voxel_places[level].w + haylen_voxel_places[level].xyz;
        vec3 voxel = floor(place);
        ivec3 texel = ivec3(voxel - haylen_voxel_counts.xyz * floor(voxel / haylen_voxel_counts.xyz));
        float held = floor(probe_read_surface(level, texel) * 255.0 + 0.5);
        bool behind = held > 127.5;
        float reach = (held - (behind ? 128.0 : 0.0)) / 127.0 * kMarchReach;
        if (reach >= 1.0) {
            travelled += max(reach - kMarchCorner, kMarchStep) * size;
            continue;
        }

        vec3 normal = haylen_unfold_normal(probe_read_normal(level, texel));
        float height = dot(normal, place - voxel - 0.5) + (behind ? -reach : reach);
        float along = dot(normal, direction);
        if (along < 0.0 && height <= kMarchStep && height > -2.0 * kMarchStep) {
            vec4 light = haylen_voxel_read(level, position + normal * size, 1.0);
            return vec4(light.a > 0.001 ? light.rgb / light.a : vec3(0.0), travelled + clamp(height / -along, 0.0, 1.0) * size);
        }
        if (along > 0.0 && height < 0.0 && height >= -kMarchStep) {
            return vec4(0.0, 0.0, 0.0, -max(travelled, 0.001));
        }
        travelled += max(abs(height) * 0.5, kMarchStep) * size;
    }

    // A ray that creeps along a surface until its last step sees nothing, and one that leaves the volume sees the sky.
    if (!left && travelled < grid_clear.w) {
        return vec4(0.0, 0.0, 0.0, travelled);
    }
    vec3 beyond = path_sky.w > 0.5 ? path_environment(direction, path_sky.z) * path_sky.x : grid_clear.rgb;
    return vec4(beyond, grid_clear.w);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= grid_run.y * grid_counts.w) {
        return;
    }

    int level;
    int probe;
    int ray;
    vec3 origin = probe_find_ray(index, level, probe, ray);
    probe_rays[index] = probe_check(probe_march(origin, grid_to_world(grid_ray(ray))));
}
@end

@program lightprobes3d_march lightprobes3d_march_cs

@cs lightprobes3d_fold_cs
@include_block lightprobes3d_grid
layout(local_size_x=16) in;

layout(binding=0) readonly buffer lightprobes3d_found {
    vec4 probe_found[];
};

layout(binding=1) buffer lightprobes3d_state {
    uvec4 probe_state[];
};

@include_block haylen_probe_octahedron3d
@include_block haylen_probe_harmonics3d
@include_block haylen_probe_sight3d

shared vec4 fold_light[7];
shared float fold_backs;

const vec3 kFoldLuminance = vec3(0.2126, 0.7152, 0.0722);

vec4 fold_read(int vector) {
    return uintBitsToFloat(probe_state[vector]);
}

// The share that a pass gives a probe of so many passes, whose first ones count as their mean, so its first pass counts whole.
float fold_share(float grown, float share) {
    return grown < kProbeGrown ? max(share, 2.0 / (grown + 2.0)) : share;
}

// Every invocation of a probe takes four of its cells and one vector of its light, and the first one then folds the light, since a jump of it changes the share of all of them.
void main() {
    int index = int(gl_WorkGroupID.x);
    int part = int(gl_LocalInvocationIndex);
    int first = (grid_level_probe(grid_pass.y) + grid_run.x + index) * kProbeVectors;
    int rays = grid_counts.w;
    float reach = haylen_probe_reach(grid_cell(grid_pass.y));
    vec4 info = fold_read(first + kProbeInfo);
    float seen_share = fold_share(info.w, grid_shares.y);
    vec3 cells[4];
    vec2 sums[4];
    float weights[4];
    for (int cell = 0; cell < 4; ++cell) {
        int place = part * 4 + cell;
        cells[cell] = haylen_probe_direction((vec2(float(place % 8), float(place / 8)) + 0.5) / 8.0);
        sums[cell] = vec2(0.0);
        weights[cell] = 0.0;
    }

    vec4 light = vec4(0.0);
    float backs = 0.0;
    for (int ray = 0; ray < rays; ++ray) {
        vec4 found = probe_found[index * rays + ray];
        vec3 direction = grid_ray(ray);
        float harmonics[9];
        haylen_probe_harmonics(direction, harmonics);
        light += haylen_probe_share(min(part, 6), found.rgb, harmonics);
        backs += found.a < 0.0 ? 1.0 : 0.0;

        // The rays close to the middle of a cell tell what it sees, and the others count only where none came close.
        float seen = min(abs(found.a) / reach, 1.0);
        for (int cell = 0; cell < 4; ++cell) {
            float facing = max(dot(direction, cells[cell]), 0.0);
            float weight = pow(facing, 32.0) + 1e-6 * facing;
            sums[cell] += vec2(seen, seen * seen) * weight;
            weights[cell] += weight;
        }
    }

    if (part < 7) {
        fold_light[part] = light * (12.5663706 / float(rays));
    }
    if (part == 7) {
        fold_backs = backs / float(rays);
    }
    barrier();

    // The distances change with the place of things alone, so they take the slow share.
    uvec4 distances = probe_state[first + kProbeSeen + part];
    for (int cell = 0; cell < 4; ++cell) {
        vec2 seen = sums[cell] / max(weights[cell], 1e-12);
        distances[cell] = packHalf2x16(mix(unpackHalf2x16(distances[cell]), seen, seen_share));
    }
    probe_state[first + kProbeSeen + part] = distances;
    if (part > 0) {
        return;
    }

    bool fresh = info.z < 0.5;
    float shown = fold_share(info.z, grid_shares.y);
    fold_light[6].a = 1.0;
    vec3 base = fresh ? fold_light[0].rgb : mix(fold_read(first).rgb, fold_light[0].rgb, grid_shares.x);
    float now = dot(base, kFoldLuminance);
    float before = fresh ? now : dot(fold_read(first + kProbeShown).rgb, kFoldLuminance);
    float jump = abs(now - before) / max(max(now, before), 1e-6);
    float share = mix(shown, max(shown, 0.5), smoothstep(0.3, 0.8, jump) * grid_shares.z);
    for (int vector = 0; vector < 7; ++vector) {
        vec4 found = fold_light[vector];
        probe_state[first + vector] = floatBitsToUint(fresh ? found : mix(fold_read(first + vector), found, grid_shares.x));
        probe_state[first + kProbeShown + vector] = floatBitsToUint(fresh ? found : mix(fold_read(first + kProbeShown + vector), found, share));
    }

    // A probe inside a wall sees the backs of its surfaces, and its light counts for nothing.
    float inside = mix(info.x, fold_backs, seen_share);
    probe_state[first + kProbeInfo] = floatBitsToUint(vec4(inside, 1.0 - smoothstep(0.2, 0.3, inside), min(info.zw + 1.0, vec2(kProbeGrown))));
}
@end

@program lightprobes3d_fold lightprobes3d_fold_cs

@cs lightprobes3d_move_cs
layout(local_size_x=16) in;

// The box of the grid now and the one that its light stands in, each as its three axes, the half of its size, its counts and the place in the state where each axis starts. The counts of the old box hold whether its light lies in the state that the program writes. The way leads from the middle of the old box to that of the new one, with how many cells past the old box its edge still lights a probe, and the cells are those that the grid moved by, with whether only the probes that enter change. The light around the grid comes last, as the harmonics of its illuminance along the axes of the world.
layout(binding=0) uniform lightprobes3d_move_params {
    vec4 move_right;
    vec4 move_up;
    vec4 move_back;
    vec4 move_size;
    ivec4 move_counts;
    ivec4 move_start;
    vec4 move_old_right;
    vec4 move_old_up;
    vec4 move_old_back;
    vec4 move_old_size;
    ivec4 move_old_counts;
    ivec4 move_old_start;
    vec4 move_way;
    ivec4 move_cells;
    vec4 move_around[9];
};

layout(binding=0) readonly buffer lightprobes3d_before {
    uvec4 probe_before[];
};

layout(binding=1) buffer lightprobes3d_moved {
    uvec4 probe_moved[];
};

@include_block haylen_probe_octahedron3d
@include_block haylen_probe_harmonics3d
@include_block haylen_probe_sight3d

const int kMoveVectors = 31;
const int kMoveSeen = 14;
const int kMoveInfo = 30;

int move_slot(ivec3 probe, ivec4 start, ivec3 counts) {
    ivec3 turned = probe + start.xyz;
    turned -= counts * ivec3(greaterThanEqual(turned, counts));
    return (start.w + (turned.y * counts.z + turned.z) * counts.x + turned.x) * kMoveVectors;
}

uvec4 move_read(int vector) {
    return move_old_counts.w == 1 ? probe_moved[vector] : probe_before[vector];
}

vec3 move_to_world(vec3 inside) {
    return move_right.xyz * inside.x + move_up.xyz * inside.y + move_back.xyz * inside.z;
}

vec3 move_to_old(vec3 way) {
    return vec3(dot(move_old_right.xyz, way), dot(move_old_up.xyz, way), dot(move_old_back.xyz, way));
}

// The nine harmonics along a direction without the scale of the illuminance, in the order of `haylen_probe_harmonics`.
void move_harmonics(vec3 direction, out float harmonics[9]) {
    haylen_probe_harmonics(direction, harmonics);
    for (int index = 0; index < 9; ++index) {
        harmonics[index] /= index == 0 ? 3.14159265 : index < 4 ? 2.09439510 : 0.78539816;
    }
}

// The corners of an icosahedron, over which the mean of a product of two harmonics is the one over the whole sphere.
vec3 move_corner(int index) {
    vec3 corner = vec3(0.0, index % 2 == 0 ? 0.52573111 : -0.52573111, (index / 2) % 2 == 0 ? 0.85065081 : -0.85065081);
    return index < 4 ? corner : index < 8 ? corner.zxy : corner.yzx;
}

// Writes the light of nine harmonics along the axes of the old box, or of the world, as seven vectors along the axes of the grid.
void move_write_light(int first, vec3 colors[9], bool around) {
    vec4 turned[7];
    for (int vector = 0; vector < 7; ++vector) {
        turned[vector] = vec4(0.0);
    }
    for (int index = 0; index < 12; ++index) {
        vec3 corner = move_corner(index);
        vec3 world = move_to_world(corner);
        float harmonics[9];
        move_harmonics(around ? world : move_to_old(world), harmonics);
        vec3 light = vec3(0.0);
        for (int harmonic = 0; harmonic < 9; ++harmonic) {
            light += colors[harmonic] * harmonics[harmonic];
        }
        move_harmonics(corner, harmonics);
        for (int vector = 0; vector < 7; ++vector) {
            turned[vector] += haylen_probe_share(vector, light, harmonics) * (12.5663706 / 12.0);
        }
    }
    turned[6].a = 1.0;
    for (int vector = 0; vector < 7; ++vector) {
        probe_moved[first + vector] = floatBitsToUint(turned[vector]);
    }
}

// A probe takes the light of the old box at its place. One that stands past the edge of that box takes the light around the grid until its first rays come back, so it is never black. One whose neighbors there all stand inside walls counts for nothing until then, as they do. What a probe sees belongs to its place, so one that enters sees everything until then.
void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= move_counts.x * move_counts.y * move_counts.z) {
        return;
    }

    ivec3 probe = ivec3(index % move_counts.x, index / (move_counts.x * move_counts.z), (index / move_counts.x) % move_counts.z);
    bool enters = move_cells.w == 1;
    ivec3 left = probe + move_cells.xyz;
    if (enters && all(greaterThanEqual(left, ivec3(0))) && all(lessThan(left, move_counts.xyz))) {
        return;
    }

    vec3 cell = 2.0 * move_size.xyz / vec3(move_counts.xyz - 1);
    vec3 old_cell = 2.0 * move_old_size.xyz / vec3(move_old_counts.xyz - 1);
    vec3 place = move_to_old(move_to_world(vec3(probe) * cell - move_size.xyz) + move_way.xyz);
    vec3 past = (abs(place) - move_old_size.xyz) / old_cell;
    vec4 held[14];
    for (int vector = 0; vector < 14; ++vector) {
        held[vector] = vec4(0.0);
    }

    // The weights of a move by whole cells are 0 or 1 but for the rounding, which must not reach a probe that this move writes.
    int nearest = 0;
    bool reaches = max(past.x, max(past.y, past.z)) <= move_way.w;
    if (reaches) {
        vec3 inside = (clamp(place, -move_old_size.xyz, move_old_size.xyz) + move_old_size.xyz) / old_cell;
        ivec3 low = clamp(ivec3(inside), ivec3(0), move_old_counts.xyz - 2);
        float most = 0.0;
        for (int corner = 0; corner < 8; ++corner) {
            ivec3 other = low + ivec3(corner % 2, corner / 4, (corner / 2) % 2);
            vec3 near = clamp(1.0 - abs(inside - vec3(other)), 0.0, 1.0);
            float weight = near.x * near.y * near.z;
            if (weight > 1e-3) {
                int start = move_slot(other, move_old_start, move_old_counts.xyz);
                nearest = weight > most ? start : nearest;
                most = max(most, weight);
                weight *= uintBitsToFloat(move_read(start + kMoveInfo).y);
                for (int vector = 0; vector < 14; ++vector) {
                    held[vector] += uintBitsToFloat(move_read(start + vector)) * weight;
                }
            }
        }
    }

    int first = move_slot(probe, move_start, move_counts.xyz);
    bool found = held[6].a > 1e-3;
    for (int part = 0; part < 14; part += 7) {
        vec3 colors[9];
        for (int harmonic = 0; harmonic < 9; ++harmonic) {
            colors[harmonic] = move_around[harmonic].rgb;
        }
        if (found) {
            for (int vector = 0; vector < 7; ++vector) {
                colors[vector] = held[part + vector].rgb / held[6].a;
            }
            colors[7] = vec3(held[part].a, held[part + 1].a, held[part + 2].a) / held[6].a;
            colors[8] = vec3(held[part + 3].a, held[part + 4].a, held[part + 5].a) / held[6].a;
        }
        move_write_light(first + part, colors, !found);
    }

    // The light of the old box counts as a few passes, which the next ones soon outweigh.
    bool sees = found && !enters;
    vec4 before = uintBitsToFloat(move_read(nearest + kMoveInfo));
    vec4 info = vec4(0.0, reaches && !found ? 0.0 : 1.0, found ? 2.0 : 0.0, 0.0);
    if (sees) {
        info = vec4(before.x, 1.0, min(before.z, 8.0), min(before.w, 2.0));
    }
    probe_moved[first + kMoveInfo] = floatBitsToUint(info);

    float scale = haylen_probe_reach(old_cell) / haylen_probe_reach(cell);
    for (int part = 0; part < 16; ++part) {
        uvec4 distances = uvec4(packHalf2x16(vec2(1.0)));
        for (int entry = 0; entry < 4 && sees; ++entry) {
            int target = part * 4 + entry;
            vec3 way = haylen_probe_direction((vec2(float(target % 8), float(target / 8)) + 0.5) / 8.0);
            ivec2 corner = min(ivec2(haylen_probe_place(move_to_old(move_to_world(way))) * 8.0), ivec2(7));
            int seen = corner.y * 8 + corner.x;
            vec2 kept = unpackHalf2x16(move_read(nearest + kMoveSeen + seen / 4)[seen % 4]);
            distances[entry] = packHalf2x16(min(kept * vec2(scale, scale * scale), vec2(1.0)));
        }
        probe_moved[first + kMoveSeen + part] = distances;
    }
}
@end

@program lightprobes3d_move lightprobes3d_move_cs

@block lightprobes3d_page
// The corner of the block in its page, the heights in a column of the light or the maps of a row, the first probe of the level in the state, and the counts of the probes with the place there where the level starts.
layout(binding=0) uniform lightprobes3d_page_params {
    ivec4 page_corner;
    ivec4 page_counts;
};

#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=0) readonly buffer lightprobes3d_shown {
    uvec4 page_state[];
};

uvec4 page_read(int probe, int vector) {
    return page_state[probe * 31 + vector];
}
#else
// A device without storage buffers traces no rays, so nothing draws these programs there.
uvec4 page_read(int probe, int vector) {
    return uvec4(0u);
}
#endif

// The place of a probe in the state, whose axes each go around.
int page_slot(ivec3 probe) {
    ivec3 start = ivec3(page_counts.w % page_counts.x, page_counts.w / (page_counts.x * page_counts.z), (page_counts.w / page_counts.x) % page_counts.z);
    ivec3 turned = (probe + start) % page_counts.xyz;
    return page_corner.w + (turned.y * page_counts.z + turned.z) * page_counts.x + turned.x;
}

out vec4 frag_light;
@end

@fs lightprobes3d_light_fs
@include_block lightprobes3d_page

// The light that shows of the probes of each height, a rectangle of the x axis across and the z axis down for each of the seven vectors side by side, times the weight of the probe.
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy) - page_corner.xy;
    int across = page_counts.x;
    int height = pixel.x / (7 * across) * page_corner.z + pixel.y / page_counts.z;
    if (height >= page_counts.y) {
        frag_light = vec4(0.0);
        return;
    }

    int vector = (pixel.x / across) % 7;
    int probe = page_slot(ivec3(pixel.x % across, height, pixel.y % page_counts.z));
    vec4 light = uintBitsToFloat(page_read(probe, 7 + vector)) * uintBitsToFloat(page_read(probe, 30).y);
    frag_light = clamp(light, vec4(-65504.0), vec4(65504.0));
}
@end

@fs lightprobes3d_sight_fs
@include_block lightprobes3d_page
@include_block haylen_probe_octahedron3d

// The distances that each probe sees, eight cells on a side with a border of one texel that holds what lies past the edges of the octahedron.
void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy) - page_corner.xy;
    int probe = pixel.y / 10 * page_corner.z + pixel.x / 10;
    if (probe >= page_counts.x * page_counts.y * page_counts.z) {
        frag_light = vec4(1.0);
        return;
    }
    probe = page_slot(ivec3(probe % page_counts.x, probe / (page_counts.x * page_counts.z), (probe / page_counts.x) % page_counts.z));

    vec2 place = (vec2(pixel % 10) - 0.5) / 8.0;
    ivec2 cell = min(ivec2(haylen_probe_place(haylen_probe_direction(place)) * 8.0), ivec2(7));
    int seen = cell.y * 8 + cell.x;
    frag_light = vec4(unpackHalf2x16(page_read(probe, 14 + seen / 4)[seen % 4]), 0.0, 1.0);
}
@end

@program lightprobes3d_light screen_vs lightprobes3d_light_fs
@program lightprobes3d_sight screen_vs lightprobes3d_sight_fs
