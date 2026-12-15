// A surface shader of the GPU tests that draws a sphere inside its mesh, as a field of signed distances is drawn: each pass marches the ray of its eye from the point of the mesh to the sphere whose center and radius `test_sphere` holds in the world, shows the point it reaches in `test_color` and writes its depth, and draws nothing where the ray misses the sphere.
@include haylen/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
// The color in linear light and the sphere, its center in the world and its radius in meters.
layout(binding=6) uniform test_material {
    vec4 test_color;
    vec4 test_sphere;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec3 point = f.world_position;
    for (int march = 0; march < 64; ++march) {
        float gap = length(point - test_sphere.xyz) - test_sphere.w;
        if (gap < 1e-4) {
            break;
        }
        point += f.ray_direction * gap;
    }

    if (length(point - test_sphere.xyz) - test_sphere.w > 1e-3) {
        discard;
    }

    s.position = point;
    s.normal = normalize(point - test_sphere.xyz);
    s.base_color = test_color.rgb;
    s.roughness = 1.0;
}
@end

@variants surface3d [normal] (fragdepth)
@variants surface3d (lit) [normal] [shadows] (fragdepth)
@variants surface3d (gbuffer) [normal] [motion] (fragdepth)
@variants surface3d (caster) [normal] (fragdepth)
