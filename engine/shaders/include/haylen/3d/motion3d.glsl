// The motion of the vertices of a mesh that a compute program writes, in the image of `Mesh3D::beginMotion` that `haylen/3d/deform3d.glsl` reads. A program defines `HAYLEN_MOTION_BINDING` as the binding of the image, pastes the block in with `@include_block haylen_motion3d`, names the image `haylen_motion` in its dispatch and writes every vertex of the mesh with `haylen_write_motion`.
@block haylen_motion3d
layout(binding=HAYLEN_MOTION_BINDING, rgba32f) uniform writeonly image2D haylen_motion;

void haylen_write_motion_texel(uint texel, vec4 value) {
    imageStore(haylen_motion, ivec2(int(texel % 1024u), int(texel / 1024u)), value);
}

// Writes the way back of the vertex, from where the program puts it in this frame to where it stood in the frame before, in the space of the mesh. The first vertex writes the header of the image too.
void haylen_write_motion(uint vertex, uint vertices, vec3 back) {
    haylen_write_motion_texel(2u + vertex, vec4(float(vertex), 1.0, 0.0, 0.0));
    haylen_write_motion_texel(2u + vertices + vertex, vec4(back, 0.0));
    if (vertex == 0u) {
        haylen_write_motion_texel(0u, vec4(0.0, 2.0, float(2u + vertices), 0.0));
        haylen_write_motion_texel(1u, vec4(0.0));
    }
}
@end
