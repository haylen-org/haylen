// The sky shaders of 3D, which an environment whose sky is `shader` draws around everything. A source includes this file and writes the block `sky_fragment`, which declares its own uniform blocks from binding 2 and its own textures from binding 0 and defines `vec3 haylen_sky(HaylenSky s)`, the linear light that comes from a direction of the sky. The library declares the program `sky3d` with its variants: the sky behind the surfaces of a view, the same with `stereo` for both eyes of a pass of two views, with `bake` a face of the cube that lights the surfaces and that they reflect, and with `motion` how far each point of a sky that moves by itself went on the image since the frame before. A source draws the motion once it defines `vec3 haylen_sky_before(HaylenSky s, float time)`, the direction that showed at another time what the direction of `s` shows now, and adds the line `@variants sky3d (motion) [stereo]`.
@include haylen/3d/tone3d.glsl
@include haylen/3d/cubeface3d.glsl

@feature stereo HAYLEN_STEREO
@feature bake HAYLEN_SKY_BAKE
@feature motion HAYLEN_SKY_MOTION

@vs haylen_sky3d_vs
@requires multiview feature=stereo
layout(binding=1) uniform haylen_sky3d_vs_params {
    // The farthest depth of the graphics API in its first number, and for a view of two eyes the matrix of each eye that the fragment stage of one eye reads as `haylen_sky_to_world`.
    vec4 haylen_sky_far;
#ifdef HAYLEN_STEREO
    mat4 haylen_sky_eye_to_world[2];
#endif
#ifdef HAYLEN_SKY_MOTION
    // The size of the view in pixels, then for each eye the matrix that takes a direction of the sky to the point in clip space where the frame before showed it.
    vec4 haylen_sky_pixels;
#ifdef HAYLEN_STEREO
    mat4 haylen_sky_eye_to_previous[2];
#else
    mat4 haylen_sky_to_previous;
#endif
#endif
};

#ifdef HAYLEN_STEREO
// The point of the world on the near plane of the eye that each corner of the triangle shows, before the division by its w, which reaches each pixel exact, since the triangle lies at a w of 1.
out vec4 haylen_sky_near;
#endif

#ifdef HAYLEN_SKY_MOTION
out vec2 haylen_sky_point;
flat out vec2 haylen_sky_size;
flat out mat4 haylen_sky_previous;
#endif

// A single triangle covers the image at the farthest depth.
void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, haylen_sky_far.x, 1.0);
#ifdef HAYLEN_STEREO
    haylen_sky_near = haylen_sky_eye_to_world[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
#endif
#ifdef HAYLEN_SKY_MOTION
    haylen_sky_point = gl_Position.xy;
    haylen_sky_size = haylen_sky_pixels.xy;
#ifdef HAYLEN_STEREO
    haylen_sky_previous = haylen_sky_eye_to_previous[gl_ViewIndex];
#else
    haylen_sky_previous = haylen_sky_to_previous;
#endif
#endif
}
@end

@fs haylen_sky3d_fs
layout(binding=0) uniform haylen_sky3d_params {
    // The matrix that takes a point of the image of the view in clip space, on the near plane, to the point of the world of a camera that stands at the origin and turns as the view turns.
    mat4 haylen_sky_to_world;

    // The scale and the offset that take a pixel of the view to that point.
    vec4 haylen_sky_place;

    // The inverse of the rotation of the sky as a quaternion, which takes a direction of the world to one of the sky.
    vec4 haylen_sky_turn;

    // The factor of the light, 1 for a view of 8 bits, which keeps its light compressed, 1 for a view whose format holds no light below 0, and for a bake the face that the pass draws in the order +X, -X, +Y, -Y, +Z and -Z.
    vec4 haylen_sky_settings;

    // The direction toward the sun and the moon in the space of the sky with the angle from the middle of their disk to its edge in radians, and their light in linear red, green and blue, which is 0 for a world without them.
    vec4 haylen_sky_sun_toward;
    vec4 haylen_sky_sun_light;
    vec4 haylen_sky_moon_toward;
    vec4 haylen_sky_moon_light;

    // The time of the world in seconds, 1 where the picture lights surfaces, the side of the face of a bake in pixels, and the time of the world in the frame before.
    float haylen_sky_time;
    float haylen_sky_lights;
    float haylen_sky_side;
    float haylen_sky_time_before;
};

// What a sky shader reads of the point that it draws. The direction is of length 1 in the space of the sky, with y up, before the rotation of the environment, and the sun and the moon of the world lie in the same space: the direction toward each, the angle from the middle of its disk to its edge in radians and the light that it gives a surface that faces it, 0 for a world without it. The time is the time of the world in seconds. The picture lights surfaces, `lights`, where it draws into the light of an environment, a reflection probe or a captured sky, so a shader leaves the disks of its sun and its moon out there, whose light the surfaces take from their lights already.
struct HaylenSky {
    vec3 direction;
    float time;
    bool lights;
    vec3 sun_direction;
    float sun_radius;
    vec3 sun_light;
    vec3 moon_direction;
    float moon_radius;
    vec3 moon_light;
};

@include_block haylen_gamut3d
@include_block haylen_cube_face3d
@include_block sky_fragment

#ifdef HAYLEN_STEREO
in vec4 haylen_sky_near;
#endif

#ifdef HAYLEN_SKY_MOTION
in vec2 haylen_sky_point;
flat in vec2 haylen_sky_size;
flat in mat4 haylen_sky_previous;

layout(location=0) out vec4 haylen_frag_surface;
layout(location=1) out vec4 haylen_frag_motion;
#else
out vec4 haylen_frag_light;
#endif

HaylenSky haylen_sky_at(vec3 direction) {
    HaylenSky s;
    s.direction = direction;
    s.time = haylen_sky_time;
    s.lights = haylen_sky_lights > 0.5;
    s.sun_direction = haylen_sky_sun_toward.xyz;
    s.sun_radius = haylen_sky_sun_toward.w;
    s.sun_light = haylen_sky_sun_light.rgb;
    s.moon_direction = haylen_sky_moon_toward.xyz;
    s.moon_radius = haylen_sky_moon_toward.w;
    s.moon_light = haylen_sky_moon_light.rgb;
    return s;
}

// The direction of the sky that a pixel of a view shows. The camera of the matrix stands at the origin, so the point on the near plane gives the direction of the pixel.
vec3 haylen_sky_seen() {
#ifdef HAYLEN_STEREO
    vec4 near = haylen_sky_near;
#else
    vec2 point = gl_FragCoord.xy * haylen_sky_place.xy + haylen_sky_place.zw;
    vec4 near = haylen_sky_to_world * vec4(point, 1.0, 1.0);
#endif
    vec3 toward = normalize(near.xyz / near.w);
    vec4 turn = haylen_sky_turn;
    return toward + 2.0 * cross(turn.xyz, cross(turn.xyz, toward) + turn.w * toward);
}

void main() {
#if defined(HAYLEN_SKY_BAKE)
    // The cubes of an environment hold the sky without its rotation.
    vec3 direction = haylen_cube_face_direction(int(haylen_sky_settings.w), gl_FragCoord.xy, haylen_sky_side);
    haylen_frag_light = vec4(min(haylen_sky(haylen_sky_at(direction)) * haylen_sky_settings.x, vec3(kHaylenBrightestLight)), 1.0);
#elif defined(HAYLEN_SKY_MOTION)
    vec3 before = haylen_sky_before(haylen_sky_at(haylen_sky_seen()), haylen_sky_time_before);
    vec4 previous = haylen_sky_previous * vec4(before, 1.0);
    haylen_frag_surface = vec4(0.0);
    haylen_frag_motion = vec4((haylen_sky_point - previous.xy / previous.w) * vec2(0.5, -0.5) * haylen_sky_size, 0.0, 0.0);
#else
    vec3 light = min(haylen_sky(haylen_sky_at(haylen_sky_seen())) * haylen_sky_settings.x, vec3(kHaylenBrightestLight));
    if (haylen_sky_settings.z > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (haylen_sky_settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    haylen_frag_light = vec4(light, 1.0);
#endif
}
@end

@program sky3d haylen_sky3d_vs haylen_sky3d_fs
@variants sky3d [stereo]
@variants sky3d (bake)
