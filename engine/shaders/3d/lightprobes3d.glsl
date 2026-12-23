// The programs of the grids of light probes that follow their world. `lightprobes3d_trace` sends rays from each probe through the scene of its world and lights what they meet with the lights, with what it sends out itself and with the light that the grid gathered before, so the light goes around one more corner in every pass. `lightprobes3d_fold` folds the light and the distances of the rays into the state of the probes, and `lightprobes3d_light` and `lightprobes3d_sight` draw that state into the pages that every surface reads.
// A trace reads eight storage buffers, the most that a device promises. A program that needs a ninth reads the light and the distances of the grid from the pages, which hold them too, instead of the state.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/pathmaterial3d.glsl
@include haylen/3d/pathlight3d.glsl
@include haylen/3d/probegrid3d.glsl

@block lightprobes3d_grid
// The sky and the lights of the paths of `haylen/3d/pathlight3d.glsl`, where the third number of the sky is the mip level that the rays read, the middle of the grid with the distance in meters that a ray reaches, its three axes with the distance along the normal at which a surface reads the light, 1 over the blend distance and whether the light that the probes hold counts yet, the half of its size, its counts with the rays of a probe, the turn of the rays of the pass as a quaternion, the shares that the pass gives the light that feeds the next pass and the light that shows, and whether a jump of the light raises the second, the color behind the surfaces of a world without a sky, the first probe of the dispatch with their count, the root of the tree of the world and the layers that the grid sees, the number of the pass, and the light around the grid as the harmonics of its illuminance.
layout(binding=0) uniform lightprobes3d_params {
    vec4 path_sky_turn;
    vec4 path_sky;
    ivec4 path_lights;
    vec4 grid_middle;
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
    vec4 grid_irradiance[9];
};

// The vectors of the state of a probe: the light that feeds the next pass, the light that shows, the distances that it sees in 64 cells of an octahedron, each the mean and the mean of the squares as half floats, and the share of its rays that met the back of a surface.
const int kProbeVectors = 31;
const int kProbeShown = 7;
const int kProbeSeen = 14;
const int kProbeInfo = 30;

vec3 grid_cell() {
    return 2.0 * grid_size.xyz / vec3(grid_counts.xyz - 1);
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

@cs lightprobes3d_trace_cs
#define HAYLEN_LAYERS
@include_block lightprobes3d_grid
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

// What a surface does with light that falls on it, in shares of each color: what it scatters back and what it scatters through to its other side, with the light that it sends out itself and the share of the light that it lets through straight.
struct ProbeMatter {
    vec3 scattered;
    vec3 passed;
    vec3 emission;
    vec3 straight;
};

ProbeMatter probe_find_matter(PathPoint point) {
    uint material = point.material;
    vec3 base = path_base_color(point).rgb;
    float metallic = path_material(material, 2u).x * path_texture(point, 1u, vec4(1.0)).b;
    float transmission = path_material(material, 4u).x * path_map(point, 19u, vec4(1.0)).r * (1.0 - metallic);
    vec4 through = path_material(material, kPathLayerValues + 5u);
    float diffuse_transmission = through.w * path_map(point, 10u, vec4(1.0)).a;
    vec4 specular = path_material(material, kPathLayerValues + 2u);
    float mirrored = 0.04 * specular.w * path_map(point, 5u, vec4(1.0)).a;

    // The body under the surface takes the light that the surface does not mirror, and a metal mirrors all that it does not take, in its color.
    vec3 body = base * (1.0 - metallic) * (1.0 - transmission) * (1.0 - mirrored);
    ProbeMatter matter;
    matter.scattered = body * (1.0 - diffuse_transmission) + mix(vec3(mirrored), base, metallic);
    matter.passed = body * diffuse_transmission * through.rgb * haylen_decode_srgb(path_map(point, 11u, vec4(1.0)).rgb);
    vec3 both = matter.scattered + matter.passed;
    float most = max(both.r, max(both.g, both.b));
    if (most > kProbeMostReflected) {
        matter.scattered *= kProbeMostReflected / most;
        matter.passed *= kProbeMostReflected / most;
    }

    matter.emission = path_material(material, 3u).rgb * haylen_decode_srgb(path_texture(point, 4u, vec4(1.0)).rgb);
    matter.straight = base * transmission;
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

float probe_weigh(vec3 cell, ivec3 probe, vec3 place, vec3 normal) {
    vec3 near = clamp(1.0 - abs(place / cell - vec3(probe)), 0.0, 1.0);
    vec3 way = place - vec3(probe) * cell;
    ivec2 corner = min(ivec2(haylen_probe_place(way) * 8.0), ivec2(7));
    int seen = corner.y * 8 + corner.x;
    int first = ((probe.y * grid_counts.z + probe.z) * grid_counts.x + probe.x) * kProbeVectors;
    vec2 distances = unpackHalf2x16(probe_held[first + kProbeSeen + seen / 4][seen % 4]);
    return near.x * near.y * near.z * haylen_probe_sight(distances, length(way) / haylen_probe_reach(cell)) * haylen_probe_facing(way, normal);
}

// The light that the grid holds for a surface at a point, as the surfaces of the views read it, with the share of the grid.
float probe_gather(vec3 position, vec3 surface_normal, vec3 normal, out vec3 front, out vec3 back) {
    front = vec3(0.0);
    back = vec3(0.0);
    vec3 inside = grid_from_world(position - grid_middle.xyz);
    float share = max(1.0 - distance(inside, clamp(inside, -grid_size.xyz, grid_size.xyz)) * grid_up.w, 0.0);
    if (share <= 0.0 || grid_back.w < 0.5) {
        return share;
    }

    vec3 cell = grid_cell();
    vec3 facing = grid_from_world(surface_normal);
    vec3 place = clamp(inside + facing * grid_right.w, -grid_size.xyz, grid_size.xyz) + grid_size.xyz;
    ivec3 first = clamp(ivec3(place / cell), ivec3(0), grid_counts.xyz - 2);
    vec4 held[7];
    for (int vector = 0; vector < 7; ++vector) {
        held[vector] = vec4(0.0);
    }
    for (int corner = 0; corner < 8; ++corner) {
        ivec3 probe = first + ivec3(corner % 2, corner / 4, (corner / 2) % 2);
        int start = ((probe.y * grid_counts.z + probe.z) * grid_counts.x + probe.x) * kProbeVectors;
        float alive = uintBitsToFloat(probe_held[start + kProbeInfo].y);
        float weight = probe_weigh(cell, probe, place, facing) * alive;
        if (weight > 0.0) {
            for (int vector = 0; vector < 7; ++vector) {
                held[vector] += uintBitsToFloat(probe_held[start + vector]) * weight;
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

// The illuminance that one of the lamps and the areas of light, picked by its guess, gives the two sides of a surface.
void probe_add_lamp(PathPoint point, bool passes, inout vec3 front, inout vec3 back) {
    float taken;
    float total;
    int picked = path_pick_light(point.instance, point.position, point.normal, passes, taken, total);
    if (picked < 0) {
        return;
    }

    vec2 pair = path_random_pair();
    vec3 direction;
    vec3 light;
    if (path_is_area(picked)) {
        PathAim aim = path_aim_at_area(picked, point.position, pair);
        if (aim.density <= 0.0) {
            return;
        }
        direction = aim.direction;
        light = path_light(picked, 2).rgb * path_reach(path_leave(point, direction), direction, aim.distance * 0.9999, kPathSeesSky) * (path_area_window(picked, point.position) / aim.density);
    } else {
        PathLamp lamp = path_find_lamp(picked, point.position);
        direction = lamp.direction;
        light = lamp.light * path_reach_lamp(point, lamp, path_light(picked, 4).x, pair);
    }

    float facing = dot(point.normal, direction);
    front += light * (max(facing, 0.0) * total / taken);
    back += light * (max(-facing, 0.0) * total / taken);
}

// The light that comes back along a ray, with the distance to the first surface that lets no light through straight.
vec4 probe_follow(vec3 origin, vec3 direction) {
    vec3 through = vec3(1.0);
    float travelled = 0.0;
    for (int crossing = 0; crossing < 5; ++crossing) {
        HaylenTraceHit hit;
        path_ray = kPathSeesProbe;
        bool found = haylen_trace(origin, direction, grid_middle.w - travelled, false, hit);
        path_ray = kPathSees;
        if (!found) {
            vec3 behind = path_sky.w > 0.5 ? path_environment(direction, path_sky.z) * path_sky.x : grid_clear.rgb;
            return vec4(through * behind, grid_middle.w);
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
        ProbeMatter matter = probe_find_matter(point);
        bool inside = (kind & kPathVolume) != 0u && !point.front;
        float clear = dot(matter.straight, kPathLuminance);
        if (clear > 0.0) {
            vec4 volume = path_material(point.material, 5u);
            float attenuation = path_material(point.material, 4u).w;
            if (inside && attenuation > 0.0) {
                through *= pow(volume.rgb, vec3(hit.distance * attenuation));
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
        front *= share;
        back *= share;
        if (share < 1.0) {
            probe_add_surroundings(point.instance, point.normal, 1.0 - share, front, back);
        }
        probe_add_lamp(point, dot(matter.passed, vec3(1.0)) > 0.0, front, back);
        return vec4(through * (matter.emission + (matter.scattered * front + matter.passed * back) / kPathPi), travelled);
    }
    return vec4(0.0, 0.0, 0.0, travelled);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= grid_run.y * grid_counts.w) {
        return;
    }

    int probe = grid_run.x + index / grid_counts.w;
    int ray = index % grid_counts.w;
    ivec3 place = ivec3(probe % grid_counts.x, probe / (grid_counts.x * grid_counts.z), (probe / grid_counts.x) % grid_counts.z);
    vec3 origin = grid_middle.xyz + grid_to_world(vec3(place) * grid_cell() - grid_size.xyz);
    path_random_state = uint(probe) * 1973u + uint(ray) * 9277u + uint(grid_pass.x) * 26699u + 1u;
    path_step_random();
    path_random_state ^= path_random_state >> 16u;
    path_step_random();
    vec4 found = probe_follow(origin, grid_to_world(grid_ray(ray)));

    // A number past the range of floats would stay in the light of the grid for good.
    uvec4 exponents = floatBitsToUint(found) & uvec4(0x7F800000u);
    if (any(equal(exponents, uvec4(0x7F800000u)))) {
        found = vec4(0.0, 0.0, 0.0, grid_middle.w);
    }
    probe_rays[index] = vec4(min(found.rgb, vec3(65504.0)), found.a);
}
@end

@program lightprobes3d_trace lightprobes3d_trace_cs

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

// Every invocation of a probe takes four of its cells and one vector of its light, and the first one then folds the light, since a jump of it changes the share of all of them.
void main() {
    int index = int(gl_WorkGroupID.x);
    int part = int(gl_LocalInvocationIndex);
    int first = (grid_run.x + index) * kProbeVectors;
    int rays = grid_counts.w;
    float reach = haylen_probe_reach(grid_cell());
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
        distances[cell] = packHalf2x16(grid_shares.w > 0.5 ? seen : mix(unpackHalf2x16(distances[cell]), seen, grid_shares.y));
    }
    probe_state[first + kProbeSeen + part] = distances;
    if (part > 0) {
        return;
    }

    bool fresh = grid_shares.w > 0.5;
    fold_light[6].a = 1.0;
    vec3 base = fresh ? fold_light[0].rgb : mix(fold_read(first).rgb, fold_light[0].rgb, grid_shares.x);
    float now = dot(base, kFoldLuminance);
    float before = fresh ? now : dot(fold_read(first + kProbeShown).rgb, kFoldLuminance);
    float jump = abs(now - before) / max(max(now, before), 1e-6);
    float share = mix(grid_shares.y, max(grid_shares.y, 0.5), smoothstep(0.3, 0.8, jump) * grid_shares.z);
    for (int vector = 0; vector < 7; ++vector) {
        vec4 found = fold_light[vector];
        probe_state[first + vector] = floatBitsToUint(fresh ? found : mix(fold_read(first + vector), found, grid_shares.x));
        probe_state[first + kProbeShown + vector] = floatBitsToUint(fresh ? found : mix(fold_read(first + kProbeShown + vector), found, share));
    }

    // A probe inside a wall sees the backs of its surfaces, and its light counts for nothing.
    float inside = fresh ? fold_backs : mix(fold_read(first + kProbeInfo).x, fold_backs, grid_shares.y);
    probe_state[first + kProbeInfo] = floatBitsToUint(vec4(inside, 1.0 - smoothstep(0.2, 0.3, inside), 0.0, 0.0));
}
@end

@program lightprobes3d_fold lightprobes3d_fold_cs

@block lightprobes3d_page
// The corner of the block in its page, the heights in a column of the light or the maps of a row, and the counts of the probes.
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
    int probe = (height * page_counts.z + pixel.y % page_counts.z) * across + pixel.x % across;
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

    vec2 place = (vec2(pixel % 10) - 0.5) / 8.0;
    ivec2 cell = min(ivec2(haylen_probe_place(haylen_probe_direction(place)) * 8.0), ivec2(7));
    int seen = cell.y * 8 + cell.x;
    frag_light = vec4(unpackHalf2x16(page_read(probe, 14 + seen / 4)[seen % 4]), 0.0, 1.0);
}
@end

@program lightprobes3d_light screen_vs lightprobes3d_light_fs
@program lightprobes3d_sight screen_vs lightprobes3d_sight_fs
