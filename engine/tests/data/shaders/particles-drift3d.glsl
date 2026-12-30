// The kernel of a particle module of the tests, which carries every particle of 3D along `x` at the speed of its option and never lets it grow older than half its life.
@include haylen/3d/particlekernel3d.glsl

@cs particles_drift_cs
@include_block particles3d_module
@include_block particles3d_options
layout(local_size_x = 128) in;

void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= particles3d_count()) {
        return;
    }

    Particle3D particle = particles3d_load(index);
    particle.velocity = vec3(particles3d_option(0).x, 0.0, 0.0);
    particle.age = min(particle.age, particle.lifetime * 0.5);
    particles3d_store(index, particle);
}
@end

@program particles_drift particles_drift_cs
