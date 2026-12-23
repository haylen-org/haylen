// Shows the first number of each texel of a state of a simulation as a color: orange below zero, dark at zero and blue above it.
@include haylen/material.glsl

@fs signed_state_fs
@include_block haylen_fragment
layout(binding=1) uniform signed_state_params {
    // What multiplies the numbers of the state, whose colors are full at 1.
    float gain;
};

void main() {
    float value = clamp(haylen_texture(uv).r * gain, -1.0, 1.0);
    vec3 rest = vec3(0.09, 0.11, 0.19);
    vec3 full = value < 0.0 ? vec3(1.0, 0.60, 0.24) : vec3(0.36, 0.78, 1.0);
    haylen_output(vec4(mix(rest, full, sqrt(abs(value))), 1.0));
}
@end

@program signed_state haylen_vs signed_state_fs
