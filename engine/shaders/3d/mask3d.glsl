// The mix of an effect of the post chain of a 3D camera that a mask limits: the light or the colors that the effect returned where the mask covers the pixel, the ones it read everywhere else, and a share of each at the smoothed edges of the mask.
@include haylen/screen.glsl

@fs mask3d_fs
// The settings: 1 in the first number to change the pixels that the mask leaves out instead of those it covers.
layout(binding=0) uniform mask3d_params {
    vec4 settings;
};
layout(binding=0) uniform texture2D input_image;
layout(binding=0) uniform sampler input_sampler;
layout(binding=1) uniform texture2D effect_image;
layout(binding=1) uniform sampler effect_sampler;
layout(binding=2) uniform texture2D mask_image;
layout(binding=2) uniform sampler mask_sampler;

in vec2 uv;
out vec4 frag_color;

// The green channel of the mask holds the share of the pixel that the surfaces of the mask cover in sight.
void main() {
    float covered = texture(sampler2D(mask_image, mask_sampler), uv).g;
    float share = settings.x > 0.5 ? 1.0 - covered : covered;
    vec4 before = texture(sampler2D(input_image, input_sampler), uv);
    vec4 after = texture(sampler2D(effect_image, effect_sampler), uv);
    frag_color = mix(before, after, share);
}
@end

@program mask3d screen_vs mask3d_fs
