// Follows the rays of a list through a traced scene of 3D and writes where each one stops, for the tests that compare them with a search through every triangle.
@include haylen/tone.glsl
@include haylen/3d/brdf3d.glsl
@include haylen/3d/lobes3d.glsl
@include haylen/3d/trace3d.glsl
@include haylen/3d/pathmaterial3d.glsl

@cs traced_rays_cs
#define HAYLEN_LAYERS
@include_block haylen_srgb
@include_block haylen_brdf3d
@include_block haylen_shadings3d
layout(local_size_x=64) in;

// The node that every ray starts at.
layout(binding=0) uniform traced_rays_params {
    ivec4 traced_rays_root;
};

// The origin and the direction of each ray.
layout(binding=6) readonly buffer traced_rays_list {
    vec4 rays[];
};

// The color of the surface that each ray meets, its material times the tint of its instance, with the distance to it, or -1 for a ray that meets nothing.
layout(binding=7) buffer traced_rays_results {
    vec4 results[];
};

// The rays read the color and the alpha of the materials alone, so nothing reads the tables of their reflection.
vec4 haylen_ltc_lookup(int layer, vec2 place) {
    return vec4(0.0);
}

@include_block haylen_lobes3d
@include_block haylen_trace3d
@include_block haylen_path_material3d

vec3 haylen_toon_ramp(float n_dot_l, float bands, float softness) {
    return haylen_toon_steps(n_dot_l, bands, softness);
}

vec4 find_color(HaylenTraceHit hit) {
    PathPoint point;
    point.instance = hit.instance;
    point.material = path_find_material(hit.instance, hit.triangle);
    point.coordinates = path_find_coordinates(hit);
    point.color = path_find_color(hit);
    return path_base_color(point);
}

uint haylen_trace_root() {
    return uint(traced_rays_root.x);
}

bool haylen_trace_accept(HaylenTraceHit hit, vec3 direction) {
    uint material = path_find_material(hit.instance, hit.triangle);
    return path_material(material, kPathKind).w < 0.5 || find_color(hit).a >= path_material(material, 1u).x;
}

void main() {
    uint index = gl_GlobalInvocationID.x;
    vec3 origin = rays[index * 2u].xyz;
    vec3 direction = rays[index * 2u + 1u].xyz;
    HaylenTraceHit hit;
    if (!haylen_trace(origin, direction, 1e6, false, hit)) {
        results[index] = vec4(0.0, 0.0, 0.0, -1.0);
        return;
    }

    // A ray that looks for any surface finds this one and none before it, whatever order it walks in.
    HaylenTraceHit any;
    bool reached = haylen_trace(origin, direction, hit.distance * 1.001, true, any);
    bool blocked = haylen_trace(origin, direction, hit.distance * 0.999, true, any);
    results[index] = vec4(find_color(hit).rgb, reached && !blocked ? hit.distance : -2.0);
}
@end

@program traced_rays traced_rays_cs
