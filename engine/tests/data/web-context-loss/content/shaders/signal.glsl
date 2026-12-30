// Paints the shape of the draw green, so the circle of the check is green only while this shader draws it.
@include haylen/material.glsl

@fs signal_fs
@include_block haylen_fragment

void main() {
    haylen_output(vec4(0.0, 1.0, 0.0, 1.0) * haylen_base(uv).a);
}
@end

@program signal haylen_vs signal_fs
