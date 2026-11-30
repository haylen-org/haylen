// Draws the color image of a 3D view into its area of the destination of the frame, turning its linear light into the sRGB that the destinations of the frame hold.
@include ../screen.glsl

@fs output3d_fs
// The settings: 1 in the first number when the rows of the image run from the bottom, as on OpenGL.
layout(binding=0) uniform output3d_params {
    vec4 settings;
};
layout(binding=0) uniform texture2D view_texture;
layout(binding=0) uniform sampler view_sampler;

in vec2 uv;
out vec4 frag_color;

vec3 encode_srgb(vec3 linear) {
    vec3 low = linear * 12.92;
    vec3 high = 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055;
    return mix(high, low, vec3(lessThanEqual(linear, vec3(0.0031308))));
}

// The image holds light premultiplied by its alpha, which is encoded without its alpha and premultiplied again.
void main() {
    vec2 point = settings.x > 0.5 ? vec2(uv.x, 1.0 - uv.y) : uv;
    vec4 light = texture(sampler2D(view_texture, view_sampler), point);
    vec3 straight = light.a > 0.0 ? clamp(light.rgb / light.a, 0.0, 1.0) : vec3(0.0);
    frag_color = vec4(encode_srgb(straight) * light.a, light.a);
}
@end

@program output3d screen_vs output3d_fs
