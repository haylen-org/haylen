@include haylen/material.glsl
@feature litcolors HAYLEN_LIT HAYLEN_LIT_COLORS

@fs mesh_fs
@include_block haylen_fragment

void main() {
    haylen_output(haylen_draw_sprite());
}
@end

@program mesh haylen_vs mesh_fs
@variants mesh mesh [lit|litcolors]
@variants mesh mesh (direct|solid)
