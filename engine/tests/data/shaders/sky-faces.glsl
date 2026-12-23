// A sky for the tests of sky shaders: one color for each face of a cube around the camera, times a brightness, and white over a small cap around the sun where the picture lights no surfaces.
@include haylen/3d/sky3d.glsl

@block sky_fragment
layout(binding=2) uniform sky_faces {
    vec4 face_colors[6];
    vec4 brightness;
};

vec3 haylen_sky(HaylenSky s) {
    vec3 size = abs(s.direction);
    int face = size.x >= size.y && size.x >= size.z ? (s.direction.x > 0.0 ? 0 : 1) : (size.y >= size.z ? (s.direction.y > 0.0 ? 2 : 3) : (s.direction.z > 0.0 ? 4 : 5));
    vec3 light = face_colors[face].rgb * brightness.x;
    bool disk = !s.lights && dot(s.sun_light, vec3(1.0)) > 0.0 && dot(s.direction, s.sun_direction) > cos(s.sun_radius);
    return disk ? vec3(1.0) : light;
}
@end
