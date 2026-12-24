// A sky for the tests of sky shaders: one color for each face of a cube around the camera, times a brightness, and white over a small cap around the sun where the picture lights no surfaces. The cube turns around the up axis by the radians of a second that `spin` names. With `bars` above 0, only the first quarter of each of that many parts around the axis keeps its color, and the rest is black.
@include haylen/3d/sky3d.glsl

@block sky_fragment
layout(binding=2) uniform sky_faces {
    vec4 face_colors[6];
    vec4 brightness;
    float spin;
    float bars;
};

vec3 turned(vec3 direction, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    return vec3(c * direction.x + s * direction.z, direction.y, c * direction.z - s * direction.x);
}

vec3 haylen_sky(HaylenSky s) {
    vec3 seen = turned(s.direction, -spin * s.time);
    vec3 size = abs(seen);
    int face = size.x >= size.y && size.x >= size.z ? (seen.x > 0.0 ? 0 : 1) : (size.y >= size.z ? (seen.y > 0.0 ? 2 : 3) : (seen.z > 0.0 ? 4 : 5));
    vec3 light = face_colors[face].rgb * brightness.x;
    if (bars > 0.0 && fract(atan(seen.x, seen.z) * bars / 6.2831853) >= 0.25) {
        light = vec3(0.0);
    }
    bool disk = !s.lights && dot(s.sun_light, vec3(1.0)) > 0.0 && dot(s.direction, s.sun_direction) > cos(s.sun_radius);
    return disk ? vec3(1.0) : light;
}

vec3 haylen_sky_before(HaylenSky s, float time) {
    return turned(s.direction, spin * (time - s.time));
}
@end

@variants sky3d (motion) [stereo]
