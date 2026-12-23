// The bindings of the optional blocks of the shader library of 3D that no surface of the engine reads, such as the attributes of instances. The renderer draws nothing with this program: it compares the bindings of the library in the surface and raw shaders of an app with those of the engine, and a block of the library that binds something and that no shader of the engine pastes is pasted here.
@include haylen/3d/raw3d.glsl
@include haylen/3d/attributes3d.glsl

@vs library3d_vs
@include_block haylen_instance3d
@include_block haylen_deform3d
@include_block haylen_attributes3d

void main() {
#ifdef HAYLEN_STORAGE_BUFFERS
    haylen_read_instance();
#endif
    gl_Position = haylen_instance_attribute(0);
}
@end

@fs library3d_fs
@include_block haylen_draw_block3d
out vec4 color;

void main() {
#ifdef HAYLEN_CLIP
    color = haylen_draw_clip_planes[0] + haylen_draw_clip_sets;
#else
    color = vec4(1.0);
#endif
}
@end

@program library3d library3d_vs library3d_fs

@variants library3d [skin] [mask]
