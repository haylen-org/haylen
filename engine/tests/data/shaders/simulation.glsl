// A simulation of the tests: bodies on springs around the origin, whose positions and velocities are two states that read each other, with one body in each texel.
@include haylen/screen.glsl

@block simulation_states
// The seconds of a step and the pull of the springs.
layout(binding=0) uniform simulation_params {
    vec4 spring;
};

@sample_type position unfilterable_float
layout(binding=0) uniform texture2D position;
@sampler_type position_sampler nonfiltering
layout(binding=0) uniform sampler position_sampler;
@sample_type velocity unfilterable_float
layout(binding=1) uniform texture2D velocity;
@sampler_type velocity_sampler nonfiltering
layout(binding=1) uniform sampler velocity_sampler;

out vec4 frag_state;

vec4 read_position() {
    return texelFetch(sampler2D(position, position_sampler), ivec2(gl_FragCoord.xy), 0);
}

vec4 read_velocity() {
    return texelFetch(sampler2D(velocity, velocity_sampler), ivec2(gl_FragCoord.xy), 0);
}
@end

@fs position_fs
@include_block simulation_states

void main() {
    frag_state = read_position() + read_velocity() * spring.x;
}
@end

@fs velocity_fs
@include_block simulation_states

void main() {
    frag_state = read_velocity() - read_position() * spring.y * spring.x;
}
@end

// Stops the bodies where they are.
@fs halt_fs
@include_block simulation_states

void main() {
    frag_state = vec4(0.0);
}
@end

@program position screen_vs position_fs
@program velocity screen_vs velocity_fs
@program halt screen_vs halt_fs
