// A raw shader of the GPU tests that draws a sphere inside its mesh, as a field of signed distances is drawn: each pass marches the ray of its eye from the point of the mesh to the sphere whose center and radius `test_sphere` holds in the world, shows the point it reaches in `test_color` and writes its depth, and draws nothing where the ray misses the sphere.
@include haylen/3d/raw3d.glsl

@vs test_raw_sphere_vs
@include_block haylen_raw3d_vertex

in vec3 position;

out vec3 test_world_position;

void main() {
    test_world_position = (haylen_raw_model() * vec4(position, 1.0)).xyz;
    vec3 previous = (haylen_raw_previous_model() * vec4(position, 1.0)).xyz;
    gl_Position = haylen_raw_clip(test_world_position, previous);
}
@end

@fs test_raw_sphere_fs
@include_block haylen_raw3d_fragment

// The color in linear light and the sphere, its center in the world and its radius in meters.
layout(binding=6) uniform test_material {
    vec4 test_color;
    vec4 test_sphere;
};

in vec3 test_world_position;

void main() {
    vec3 ray = haylen_raw_ray(test_world_position);
    vec3 point = test_world_position;
    for (int march = 0; march < 64; ++march) {
        float gap = length(point - test_sphere.xyz) - test_sphere.w;
        if (gap < 1e-4) {
            break;
        }
        point += ray * gap;
    }

    if (length(point - test_sphere.xyz) - test_sphere.w > 1e-3) {
        discard;
    }

    haylen_raw_depth(point);
    haylen_raw_write(vec4(test_color.rgb, 1.0), point, point, normalize(point - test_sphere.xyz));
}
@end

@program raw3d test_raw_sphere_vs test_raw_sphere_fs

@variants raw3d (fragdepth)
@variants raw3d (gbuffer) [motion] (fragdepth)
@variants raw3d (caster) (fragdepth)
