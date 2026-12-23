// The wake of what pushes the water of 3D, which `WaterWake3D` steps in a texture that stands over a square of the water: its height over the waves, how fast it rises, and the foam that a pusher leaves behind.
@include haylen/screen.glsl

@fs waterwake3d_fs
// The seconds of a step, the share of the wake that it keeps, the seconds in which the pushers came from their places of before to those of now, and the texels along a side. The whole texels that the square moved since the step before, and how many texels the current carries the water in a step. The count of the pushers of now and of those of the step before, how many texels a meter per second of the flow map carries the water in a step, 0 without a map, and the pull of the neighbors of a texel. The scale and the offset that turn a texel into its place in the flow map. Each pusher with its place and its radius in texels and how deep the water sinks under it, first those of now and then those of before.
layout(binding=0) uniform waterwake3d_step {
    vec4 wake_step;
    vec4 wake_shift;
    vec4 wake_counts;
    vec4 wake_flow_place;
    vec4 wake_pushers[16];
};

layout(binding=0) uniform texture2D wake;
layout(binding=0) uniform sampler wake_sampler;
layout(binding=1) uniform texture2D wake_flow;
layout(binding=1) uniform sampler wake_flow_sampler;

out vec4 frag_state;

// The water outside the square stands still.
vec4 wake_read(vec2 place) {
    vec2 inside = step(vec2(0.0), place) * step(place, vec2(wake_step.w));
    return textureLod(sampler2D(wake, wake_sampler), place / wake_step.w, 0.0) * inside.x * inside.y;
}

// How far a pusher moves the water at a place, the same shape that the water surface draws.
float wake_shape(vec2 place, vec4 pusher) {
    float reach = length(place - pusher.xy) / pusher.z;
    float past = (reach - 1.4) * 3.0;
    return pusher.w * (0.5 * exp(-past * past) - exp(-2.0 * reach * reach));
}

// The surface draws the water under a pusher sunk at once, while the water itself takes its time, so a pusher that comes, moves or leaves gives the wake the difference, which then runs away as waves. The water settles as soon as a pusher stands still.
void main() {
    vec2 place = floor(gl_FragCoord.xy) + 0.5;
    vec2 carried = wake_shift.zw;
    if (wake_counts.z > 0.0) {
        carried += textureLod(sampler2D(wake_flow, wake_flow_sampler), clamp(place * wake_flow_place.xy + wake_flow_place.zw, vec2(0.0), vec2(1.0)), 0.0).xy * wake_counts.z;
    }

    vec2 from = place + wake_shift.xy - carried;
    vec4 state = wake_read(from);
    float left = wake_read(from - vec2(1.0, 0.0)).x;
    float right = wake_read(from + vec2(1.0, 0.0)).x;
    float below = wake_read(from - vec2(0.0, 1.0)).x;
    float above = wake_read(from + vec2(0.0, 1.0)).x;

    float pushed = 0.0;
    int now = int(wake_counts.x + 0.5);
    int before = int(wake_counts.y + 0.5);
    for (int index = 0; index < now; ++index) {
        pushed += wake_shape(place, wake_pushers[index]);
    }
    for (int index = 0; index < before; ++index) {
        pushed -= wake_shape(place, wake_pushers[8 + index]);
    }

    // The waves die away along the edges of the square instead of coming back.
    vec2 border = min(place, wake_step.w - place) / (wake_step.w * 0.08);
    float inner = clamp(min(border.x, border.y), 0.0, 1.0);
    float keep = wake_step.y * (1.0 - 0.15 * (1.0 - inner) * (1.0 - inner));
    float speed = (state.y + (left + right + below + above - 4.0 * state.x) * wake_counts.w) * keep;
    float height = (state.x + speed * wake_step.x) * keep - pushed;
    float foam = max(state.z * wake_step.y, smoothstep(0.15, 1.0, abs(pushed) / wake_step.z));
    frag_state = vec4(height, speed, foam * inner, 0.0);
}
@end

@program wake screen_vs waterwake3d_fs
