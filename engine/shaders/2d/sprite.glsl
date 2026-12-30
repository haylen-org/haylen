// A batch draws with the variant of the smallest number of textures that holds its own, since each texture it could read costs a modest GPU in every pixel.
@feature batch2 HAYLEN_BATCH HAYLEN_BATCH_2
@feature batch4 HAYLEN_BATCH HAYLEN_BATCH_4
@feature batch8 HAYLEN_BATCH
@include haylen/material.glsl
@feature litcolors HAYLEN_LIT HAYLEN_LIT_COLORS

@fs sprite_fs
@include_block haylen_fragment
#if defined(HAYLEN_LIT) && !defined(HAYLEN_LIT_COLORS)
layout(binding=1) uniform texture2D normal_texture;
#endif

void main() {
    vec4 base = haylen_draw_sprite();
#if defined(HAYLEN_LIT) && !defined(HAYLEN_LIT_COLORS)
    // A normal-mapped draw has a shininess, and the alpha of its normal map scales its specular strength.
    if (haylen_info.z > 0.0) {
        vec2 texels = vec2(textureSize(sampler2D(normal_texture, sprite_sampler), 0));
        vec4 mapped = texture(sampler2D(normal_texture, sprite_sampler), haylen_draw_point(texels));
        haylen_output_surface(base, haylen_world_normal(mapped.xyz * 2.0 - 1.0), haylen_surface.x * mapped.a, haylen_info.z);
        return;
    }
#endif
    haylen_output(base);
}
@end

@program sprite haylen_vs sprite_fs
@variants sprite [batch2|batch4|batch8] [lit|litcolors]
@variants sprite (direct|solid)
