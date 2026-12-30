// Copies, shrinks and blurs images over the whole viewport. The program compiles once for each of them, since a modest GPU pays for the reads that a branch guards even where the branch does not run: `filter` copies an image as it is, `filter_display_p3` takes its colors to Display P3, `filter_shrink` halves its size and `filter_shrink_half` does so with one read for an image of exactly twice the size, and `filter_blur` blurs it along one axis with five reads, `filter_blur_near` with three and `filter_blur_wide` with nine.
@feature display_p3 HAYLEN_FILTER_DISPLAY_P3
@feature shrink HAYLEN_FILTER_SHRINK
@feature half HAYLEN_FILTER_HALF
@feature blur HAYLEN_FILTER_BLUR
@feature near HAYLEN_FILTER_NEAR
@feature wide HAYLEN_FILTER_WIDE
@include haylen/screen.glsl
@include haylen/tone.glsl

@fs filter_fs
@include_block haylen_srgb
@include_block haylen_encode
layout(binding=0) uniform texture2D source_texture;
layout(binding=0) uniform sampler filter_sampler;

in vec2 uv;
out vec4 frag_color;

#if defined(HAYLEN_FILTER_SHRINK) || defined(HAYLEN_FILTER_BLUR)
layout(binding=0) uniform filter_fs_params {
    // Half a texel of the image that shrinks in xy and the threshold of the shrink in z, which is negative when it keeps every color. A blur holds the way to its first read on one side in xy and to its second one in zw, and nine taps hold their step in xy and the weight of the last one in z.
    vec4 taps;
    // The weights of the reads of a blur from the middle one out.
    vec4 weights;
};
#endif

vec4 read_source(vec2 point) {
    return texture(sampler2D(source_texture, filter_sampler), point);
}

#if defined(HAYLEN_FILTER_SHRINK)
// Averages the four texels around each point and keeps only what passes the threshold.
void main() {
#ifdef HAYLEN_FILTER_HALF
    // The point lies on the corner that the four texels share, where the filter of the sampler averages them itself.
    vec4 average = read_source(uv);
#else
    vec4 sum = read_source(uv - taps.xy) + read_source(uv + vec2(taps.x, -taps.y)) + read_source(uv + vec2(-taps.x, taps.y)) + read_source(uv + taps.xy);
    vec4 average = sum * 0.25;
#endif
    if (taps.z >= 0.0) {
        float brightness = max(average.r, max(average.g, average.b));
        average *= max(brightness - taps.z, 0.0) / max(brightness, 0.0001);
    }
    frag_color = average;
}
#elif defined(HAYLEN_FILTER_BLUR)
// Weighs taps of a Gaussian curve, each read between two texels weighing both of them.
void main() {
    vec4 sum = read_source(uv) * weights.x + (read_source(uv + taps.xy) + read_source(uv - taps.xy)) * weights.y;
#if defined(HAYLEN_FILTER_WIDE)
    sum += (read_source(uv + taps.xy * 2.0) + read_source(uv - taps.xy * 2.0)) * weights.z;
    sum += (read_source(uv + taps.xy * 3.0) + read_source(uv - taps.xy * 3.0)) * weights.w;
    sum += (read_source(uv + taps.xy * 4.0) + read_source(uv - taps.xy * 4.0)) * taps.z;
#elif !defined(HAYLEN_FILTER_NEAR)
    sum += (read_source(uv + taps.zw) + read_source(uv - taps.zw)) * weights.z;
#endif
    frag_color = sum;
}
#elif defined(HAYLEN_FILTER_DISPLAY_P3)
// Takes encoded colors of sRGB, whose curve continues below 0 and above 1 for the colors beyond sRGB, to the encoded colors of Display P3 that a swapchain of that space shows, through the primaries of both spaces in linear light. The columns of the matrix are the primaries of sRGB seen in Display P3.
vec3 to_display_p3(vec3 encoded) {
    mat3 srgb_to_display_p3 = mat3(0.8224620, 0.0331942, 0.0170826, 0.1775379, 0.9668059, 0.0723974, 0.0, 0.0, 0.9105199);
    return haylen_encode_srgb(clamp(srgb_to_display_p3 * haylen_decode_srgb(encoded), 0.0, 1.0));
}

// The colors are premultiplied, so they convert without their alpha.
void main() {
    vec4 color = read_source(uv);
    vec3 straight = color.a > 0.0 ? color.rgb / color.a : vec3(0.0);
    frag_color = vec4(to_display_p3(straight) * color.a, color.a);
}
#else
// A color of 8 bits or of a half float keeps its value in the medium precision that a modest GPU computes twice as fast.
void main() {
    mediump vec4 color = read_source(uv);
    frag_color = color;
}
#endif
@end

@program filter screen_vs filter_fs
@variants filter [display_p3|shrink|shrink half|blur|blur near|blur wide]
