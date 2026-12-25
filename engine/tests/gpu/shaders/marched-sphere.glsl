// A surface shader of the GPU tests that draws a sphere inside its mesh, as a field of signed distances is drawn: each pass marches the ray of its eye from the point of the mesh to the sphere whose center and radius `test_sphere` holds in the world, shows the point it reaches in `test_color` and writes its depth, and draws nothing where the ray misses the sphere.
@include haylen/3d/surface3d.glsl
@include haylen/3d/distance3d.glsl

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

@include_block haylen_distance3d

float haylen_distance(vec3 point) {
    return haylen_sdf_sphere(point - test_sphere.xyz, test_sphere.w);
}

@include_block haylen_march3d

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    HaylenMarch march = haylen_march(f.world_position, f.ray_direction, 100.0);
    if (!march.hit) {
        discard;
    }

    s.position = march.point;
    s.normal = normalize(march.point - test_sphere.xyz);
    s.base_color = test_color.rgb;
    s.roughness = 1.0;
}
@end

@variants surface3d [normal] [worldeffects] (fragdepth)
@variants surface3d (lit) [normal] [shadows] [worldeffects] (fragdepth)
@variants surface3d (gbuffer) [normal] [motion] (fragdepth)
@variants surface3d (caster) [normal] (fragdepth)
