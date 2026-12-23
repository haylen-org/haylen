// Follows the rays of a list through a traced scene of 3D for the benchmark that counts the rays that a GPU follows in a second: to the nearest surface that each one meets, or to the first surface that the walk finds, as the ray of a shadow does.
@include haylen/3d/trace3d.glsl

@block benchmark_rays
layout(local_size_x=64) in;

// The origin of each ray with the farthest distance that it goes, in lengths of its direction, and its direction.
layout(binding=6) readonly buffer benchmark_rays_list {
    vec4 rays[];
};

// The distance at which each ray stops, or -1 for a ray that meets nothing.
layout(binding=7) buffer benchmark_rays_stops {
    float stops[];
};

@include_block haylen_trace3d

// The scene of the benchmark follows no world that moves, so its tree stands at the start of the buffers.
uint haylen_trace_root() {
    return 0u;
}

bool haylen_trace_accept(HaylenTraceHit hit, vec3 direction) {
    return true;
}

void follow(bool any_hit) {
    uint index = gl_GlobalInvocationID.x;
    vec4 origin = rays[index * 2u];
    HaylenTraceHit hit;
    bool stopped = haylen_trace(origin.xyz, rays[index * 2u + 1u].xyz, origin.w, any_hit, hit);
    stops[index] = stopped ? hit.distance : -1.0;
}
@end

@cs benchmark_rays_nearest_cs
@include_block benchmark_rays
void main() {
    follow(false);
}
@end

@cs benchmark_rays_any_cs
@include_block benchmark_rays
void main() {
    follow(true);
}
@end

@program benchmark_rays_nearest benchmark_rays_nearest_cs
@program benchmark_rays_any benchmark_rays_any_cs
