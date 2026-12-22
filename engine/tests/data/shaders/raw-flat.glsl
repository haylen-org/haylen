// A raw shader that reads only the positions of its mesh and draws white with the normal of each face, on the variants of the views alone.
@include haylen/3d/raw3d.glsl

@vs flat_vs
@include_block haylen_raw3d_vertex

in vec3 position;

out vec3 flat_world_position;

void main() {
    flat_world_position = (haylen_raw_model() * vec4(position, 1.0)).xyz;
    gl_Position = haylen_raw_clip(flat_world_position, flat_world_position);
}
@end

@fs flat_fs
@include_block haylen_raw3d_fragment

in vec3 flat_world_position;

void main() {
    haylen_raw_write(vec4(1.0), flat_world_position, flat_world_position);
}
@end

@program raw3d flat_vs flat_fs

@variants raw3d [mask]
