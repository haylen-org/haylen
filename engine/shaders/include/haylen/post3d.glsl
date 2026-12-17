// The post materials of 3D views, shaders of an app or a plugin that a view runs on its image at a stage of its post chain, such as a vignette, scanlines or a palette of a screen. A source includes this file, pastes `haylen_post3d_fragment` into its fragment stage, declares its own uniform blocks from binding 2 and its own textures from binding 1, defines `vec4 haylen_post(HaylenPost p)`, which returns the color of the pixel, pastes `haylen_post3d_main` after it and declares its program with the vertex stage `haylen_post3d_vs`. The image holds colors premultiplied by their alpha: light times the exposure at the stages of the scene and the lens, linear colors of the display at the stage of the display, and the encoded colors of the destination at the stage of the output.
@include haylen/screen.glsl

@vs haylen_post3d_vs
@include_block haylen_screen_vertex
@end

@block haylen_post3d_fragment
// The size of the image in pixels in the first two numbers and 1 over it in the last two.
layout(binding=0) uniform haylen_post3d_params {
    vec4 haylen_post_size;
};
layout(binding=0) uniform texture2D haylen_post_image;
layout(binding=0) uniform sampler haylen_post_sampler;

in vec2 uv;
out vec4 frag_color;

// What the material reads of a pixel: its place on the image from 0 to 1 from the top-left corner, its place in pixels, the size of the image in pixels and the color of the image there.
struct HaylenPost {
    vec2 uv;
    vec2 pixel;
    vec2 size;
    vec4 color;
};

// The color of the image at a place from 0 to 1, filtered between its pixels, such as to read the pixels around the one the material draws.
vec4 haylen_post_read(vec2 place) {
    return textureLod(sampler2D(haylen_post_image, haylen_post_sampler), place, 0.0);
}
@end

@block haylen_post3d_main
void main() {
    HaylenPost p;
    p.uv = uv;
    p.pixel = uv * haylen_post_size.xy;
    p.size = haylen_post_size.xy;
    p.color = haylen_post_read(uv);
    frag_color = haylen_post(p);
}
@end
