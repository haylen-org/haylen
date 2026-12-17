// The copies of the colors of a 3D view whose camera runs effects of the display or the output: the encoding of the linear colors of the display into the colors of the output for the effects of the output, and the copy of the colors that the last effect returned into the area of the view in the destination, which encodes them there when no effect of the output ran.
@include haylen/screen.glsl
@include haylen/tone3d.glsl

@fs present3d_fs
// The settings: the lines that the view covers in its first two numbers, as `haylen_lines3d` reads them, and 1 in the third to encode linear colors with the curve of sRGB. The area is the rectangle that the view covers in pixels of the destination.
layout(binding=0) uniform present3d_params {
    vec4 settings;
    vec4 area;
};
layout(binding=0) uniform texture2D colors_image;
layout(binding=0) uniform sampler colors_sampler;

in vec2 uv;
out vec4 frag_color;

@include_block haylen_encode3d
@include_block haylen_lines3d

// The image holds colors premultiplied by their alpha, which take their encoding without their alpha and are premultiplied again.
void main() {
    if (haylen_skips_line(settings.xy, area, uv)) {
        discard;
    }

    vec4 color = texture(sampler2D(colors_image, colors_sampler), uv);
    if (settings.z > 0.5) {
        vec3 straight = color.a > 0.0 ? color.rgb / color.a : vec3(0.0);
        color.rgb = haylen_encode_srgb(clamp(straight, 0.0, 1.0)) * color.a;
    }
    frag_color = color;
}
@end

@program present3d screen_vs present3d_fs
