// The programs of the light maps that an app bakes while it runs. `lightmapbake3d` sends paths of light from points of the texels of a light map through the scene of their world and adds the light that they find to the sums of the texels, and `lightmapbake3d_sky` writes the table by which the paths pick directions of a bright sky.
@include haylen/screen.glsl
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/pathmaterial3d.glsl
@include haylen/3d/pathlight3d.glsl

@block lightmapbake3d_settings
// The sky and the lights of the paths of `haylen/3d/pathlight3d.glsl`, where the third number of the lights is the end of those whose direct light the texels take, the root of the tree of the world with the flags and the layers of the instance that takes the light map, the first texel of the dispatch with their count, the number of the sample and what tells the texels of one part of the light map from those of another, and the most surfaces that the light bounces off with the samples of a batch.
layout(binding=0) uniform lightmapbake3d_params {
    vec4 path_sky_turn;
    vec4 path_sky;
    ivec4 path_lights;
    ivec4 bake_surface;
    ivec4 bake_run;
    ivec4 bake_paths;
};

@include_block haylen_path_sky3d
@end

@cs lightmapbake3d_sky_cs
@include_block lightmapbake3d_settings
@include_block haylen_path_sky_fill3d
@end

@program lightmapbake3d_sky lightmapbake3d_sky_cs

@cs lightmapbake3d_cs
#define HAYLEN_LAYERS
#define HAYLEN_PATH_SURFACE
@include_block lightmapbake3d_settings
@include_block haylen_srgb
@include_block haylen_brdf3d
@include_block haylen_shadings3d
layout(local_size_x=64) in;

// The table of the sky, and after it five vectors for each texel: four points of the surface with their normals, and the normals of the flat triangles that hold them.
layout(binding=6) readonly buffer lightmapbake3d_tables {
    uvec4 bake_tables[];
};

// Two vectors for each texel: the sum of its light with the count of the paths that began inside a body, and the luminance of the batch of samples that runs with the sum of the squares of those that ended.
layout(binding=7) buffer lightmapbake3d_sums {
    vec4 bake_sums[];
};

const int kBakeTexelVectors = 5;

// The clear surfaces that a path crosses before it ends.
const int kBakeMostCrossings = 8;

// The bounces that a path takes for sure, after which one that carries little light ends at random.
const int kBakeSureBounces = 3;

// The paths take every surface as one that scatters its light evenly, so nothing reads the tables of the reflections.
vec4 haylen_ltc_lookup(int layer, vec2 place) {
    return vec4(0.0);
}

@include_block haylen_lobes3d
@include_block haylen_trace3d
@include_block haylen_path_material3d
@include_block haylen_path_lights3d
@include_block haylen_path_sky_table3d
@include_block haylen_path_matter3d

vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness) {
    return haylen_toon_steps(n_dot_l, bands, softness);
}

uint haylen_trace_root() {
    return uint(bake_surface.x);
}

// The scene holds only what the bake takes.
uint path_seen_layers() {
    return 0xFFFFFFFFu;
}

uvec4 path_surface() {
    return uvec4(0u, 0u, uint(bake_surface.y), uint(bake_surface.z));
}

float path_sky_sum(int cell) {
    return cell < 0 ? 0.0 : uintBitsToFloat(bake_tables[cell / 4][cell % 4]);
}

// The illuminance that the sky gives a point from a direction of its table, shared with the paths that leave into the sky.
vec3 bake_light_from_sky(PathPoint point, vec2 pair) {
    if (path_sky.w < 0.5) {
        return vec3(0.0);
    }
    vec3 l = path_pick_sky(pair, path_random());
    float facing = dot(point.normal, l);
    if (facing <= 0.0) {
        return vec3(0.0);
    }
    float density = path_sky_density(l);
    float weight = path_weigh(density, facing / kPathPi);
    return path_environment(l, 0.0) * path_reach(path_leave(point, l), l, kPathFar, kPathSeesOpenSky) * (path_sky.x * facing * weight / density);
}

// The illuminance that one path finds for a point, with 1 for a path whose first ray meets the back of a wall. The light that a surface scatters toward the point before it is its illuminance times its color over pi, and the density of a direction is its cosine over pi, so the illuminance at each surface of the path only takes the colors of those between.
vec4 bake_follow(PathPoint point) {
    vec3 light = vec3(0.0);
    vec3 through = vec3(1.0);
    for (int bounce = 0; bounce <= bake_paths.x; ++bounce) {
        bool first = bounce == 0;
        vec3 front = vec3(0.0);
        vec3 back = vec3(0.0);
        path_add_lamp(first ? path_lights.z : path_lights.y, point, false, front, back);
        light += through * (front + bake_light_from_sky(point, first ? path_spread.zw : path_random_pair()));

        vec2 pair = first ? path_spread.xy : path_random_pair();
        float radius = sqrt(pair.x);
        float angle = 2.0 * kPathPi * pair.y;
        vec3 direction = path_axes(point.normal) * vec3(radius * cos(angle), radius * sin(angle), sqrt(max(1.0 - pair.x, 1e-6)));
        if (dot(direction, point.face_normal) <= 0.0) {
            break;
        }

        // The ray goes on straight through clear bodies until it meets a surface that scatters it.
        vec3 origin = path_leave(point, direction);
        uint left = point.instance;
        float density = dot(point.normal, direction) / kPathPi;
        bool met = false;
        PathMatter matter;
        for (int crossing = 0; crossing < kBakeMostCrossings && !met; ++crossing) {
            HaylenTraceHit hit;
            path_ray = kPathSeesProbe;
            bool found = haylen_trace(origin, direction, kPathFar, false, hit);
            path_ray = kPathSees;
            if (!found) {
                // A sky behind glass reaches the point by the paths alone.
                float weight = crossing > 0 || path_sky.w < 0.5 ? 1.0 : path_weigh(density, path_sky_density(direction));
                vec3 environment = path_environment(direction, 0.0) * path_sky.x;
                light += through * (path_find_sky(direction, left).diffuse - environment * (1.0 - weight)) * kPathPi;
                return vec4(light, 0.0);
            }

            point = path_find_point(hit, origin, direction, path_random());
            uint kind = path_records[point.material + kPathKind].x;
            if (!point.front && (kind & (kPathDoubleSided | kPathVolume)) == 0u) {
                return vec4(light, first && crossing == 0 ? 1.0 : 0.0);
            }
            if ((kind & kPathUnlit) != 0u) {
                return vec4(light + through * path_base_color(point).rgb * kPathPi, 0.0);
            }

            matter = path_find_matter(point);
            met = true;
            float clear = dot(matter.straight, kPathLuminance);
            if (clear <= 0.0) {
                continue;
            }

            bool inside = (kind & kPathVolume) != 0u && !point.front;
            float attenuation = path_material(point.material, 4u).w;
            if (inside && attenuation > 0.0) {
                through *= path_attenuate(path_material(point.material, 5u).rgb, hit.distance * attenuation);
            }
            float share = inside ? 1.0 : clear / (clear + dot(matter.scattered + matter.passed + matter.emission, kPathLuminance));
            if (path_random() < share) {
                through *= inside ? vec3(1.0) : matter.straight / share;
                origin = path_leave(point, direction);
                met = false;
            } else {
                through /= 1.0 - share;
            }
        }
        if (!met) {
            break;
        }

        // The path goes on to the side that it met or to the other one, by the light that the surface sends to each.
        light += through * matter.emission * kPathPi;
        float scattered = dot(matter.scattered, kPathLuminance);
        float passed = dot(matter.passed, kPathLuminance);
        if (scattered + passed <= 0.0) {
            break;
        }
        float stays = scattered / (scattered + passed);
        if (path_random() < stays) {
            through *= matter.scattered / stays;
        } else {
            through *= matter.passed / (1.0 - stays);
            point.normal = -point.normal;
            point.face_normal = -point.face_normal;
        }

        if (bounce >= kBakeSureBounces) {
            float goes = clamp(max(through.r, max(through.g, through.b)), 0.05, 0.95);
            if (path_random() >= goes) {
                break;
            }
            through /= goes;
        }
    }
    return vec4(light, 0.0);
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    if (index >= bake_run.y) {
        return;
    }

    int texel = bake_run.x + index;
    int number = bake_run.z;
    int first = kPathSkyCells / 4 + texel * kBakeTexelVectors;
    uvec4 held = bake_tables[first + number % 4];
    PathPoint point;
    point.position = uintBitsToFloat(held.xyz);
    point.normal = haylen_trace_unpack_direction(held.w);
    point.face_normal = haylen_trace_unpack_direction(bake_tables[first + 4][number % 4]);
    point.instance = kPathSurface;
    path_seed(uvec2(texel, bake_run.w), uint(number));
    vec4 light = bake_follow(point);

    // A number past the range of floats, which its bits tell on every device, would stay in the sum of the texel for good.
    uvec4 exponents = floatBitsToUint(light) & uvec4(0x7F800000u);
    if (any(equal(exponents, uvec4(0x7F800000u)))) {
        light = vec4(0.0);
    }

    vec4 sum = number == 0 ? vec4(0.0) : bake_sums[texel * 2];
    vec2 spread = number == 0 ? vec2(0.0) : bake_sums[texel * 2 + 1].xy;
    spread.x += dot(light.rgb, kPathLuminance);
    if ((number + 1) % bake_paths.y == 0) {
        spread = vec2(0.0, spread.y + spread.x * spread.x);
    }
    bake_sums[texel * 2] = sum + light;
    bake_sums[texel * 2 + 1] = vec4(spread, 0.0, 0.0);
}
@end

@program lightmapbake3d lightmapbake3d_cs
