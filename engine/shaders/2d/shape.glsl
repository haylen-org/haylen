@include haylen/material.glsl
@feature litcolors HAYLEN_LIT HAYLEN_LIT_COLORS

@fs shape_fs
@include_block haylen_fragment

void main() {
    haylen_output(haylen_draw_sprite());
}
@end

@program shape haylen_vs shape_fs
@variants shape shape [lit|litcolors]
@variants shape shape (direct|solid)
