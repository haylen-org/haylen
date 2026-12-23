// A simulation of the surface of a pool in two states that read each other: how high the water of each texel stands, and how fast it rises or falls. The water of a texel is pulled to the height of the texels around it, and a drop pushes it down.
@include haylen/screen.glsl

@block ripples_states
layout(binding=0) uniform ripples_params {
    // The texel where a drop falls, the radius of the drop in texels and how fast it pushes the water down.
    vec4 drop;
    // How hard the texels around a texel pull it, and the share of its speed that it keeps in a step.
    vec2 motion;
};

layout(binding=0) uniform texture2D height;
layout(binding=0) uniform sampler height_sampler;
layout(binding=1) uniform texture2D velocity;
layout(binding=1) uniform sampler velocity_sampler;

out vec4 frag_state;

// The height of a texel beside the one that draws, where the edge of the pool throws the waves back.
float height_at(ivec2 offset) {
    ivec2 size = textureSize(sampler2D(height, height_sampler), 0);
    return texelFetch(sampler2D(height, height_sampler), clamp(ivec2(gl_FragCoord.xy) + offset, ivec2(0), size - 1), 0).r;
}

float velocity_here() {
    return texelFetch(sampler2D(velocity, velocity_sampler), ivec2(gl_FragCoord.xy), 0).r;
}
@end

@fs ripples_velocity_fs
@include_block ripples_states

void main() {
    float around = 0.25 * (height_at(ivec2(1, 0)) + height_at(ivec2(-1, 0)) + height_at(ivec2(0, 1)) + height_at(ivec2(0, -1)));
    vec2 gap = (gl_FragCoord.xy - drop.xy) / drop.z;
    float push = drop.w * exp(-dot(gap, gap));
    frag_state = vec4((velocity_here() + (around - height_at(ivec2(0))) * motion.x) * motion.y - push, 0.0, 0.0, 1.0);
}
@end

@fs ripples_height_fs
@include_block ripples_states

void main() {
    frag_state = vec4(height_at(ivec2(0)) * 0.9995 + velocity_here(), 0.0, 0.0, 1.0);
}
@end

@program velocity screen_vs ripples_velocity_fs
@program height screen_vs ripples_height_fs
