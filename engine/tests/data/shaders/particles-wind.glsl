// The kernel of a particle module of the tests, which blows every particle of an emitter that simulates on the GPU to the right at the speed of its option.
@include haylen/particles2d.glsl

@cs particles_wind_cs
@include_block particles2d_module
@include_block particles2d_options
layout(local_size_x = 128) in;

void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= particles2d_count()) {
        return;
    }

    Particle2D particle = particles2d_load(index);
    particle.velocity.x = particles2d_option(0).x;
    particles2d_store(index, particle);
}
@end

@program particles_wind particles_wind_cs
