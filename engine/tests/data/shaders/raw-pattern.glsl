// A raw shader of the tests, which the GPU tests embed and the other tests compile through `haylen app shaders`: its vertices move along x by the first number of `test_push` in meters, and its color is `test_tint` times its texture in linear light, drawn with the normal of the mesh.
@include haylen/raw3d.glsl

@vs test_raw_pattern_vs
@include_block haylen_raw3d_vertex

// The meters that every vertex moves along x.
layout(binding=1) uniform test_vertex {
    vec4 test_push;
};

in vec3 position;
in vec3 normal;
in vec2 uv0;

out vec3 test_world_position;
out vec3 test_object_position;
out vec3 test_world_normal;
out vec2 test_uv;

void main() {
    mat4 model = haylen_raw_model();
    vec3 moved = position;
    vec3 turned = normal;
    vec3 tangent = vec3(0.0);
    haylen_deform(false, moved, turned, tangent);
    vec3 push = vec3(test_push.x, 0.0, 0.0);
    test_world_position = (model * vec4(moved, 1.0)).xyz + push;
    test_object_position = position;
    test_world_normal = normalize(haylen_normal_matrix(model) * turned);
    test_uv = uv0;
    vec3 previous = (haylen_raw_previous_model() * vec4(moved, 1.0)).xyz + push;
    gl_Position = haylen_raw_clip(test_world_position, previous);
}
@end

@fs test_raw_pattern_fs
@include_block haylen_raw3d_fragment

// The color in linear light that multiplies the texture.
layout(binding=6) uniform test_material {
    vec4 test_tint;
};

layout(binding=0) uniform texture2D test_texture;
layout(binding=0) uniform sampler test_sampler;

in vec3 test_world_position;
in vec3 test_object_position;
in vec3 test_world_normal;
in vec2 test_uv;

void main() {
    vec4 color = test_tint * texture(sampler2D(test_texture, test_sampler), test_uv);
    haylen_raw_write(color, test_world_position, test_object_position, test_world_normal);
}
@end

@program raw3d test_raw_pattern_vs test_raw_pattern_fs
