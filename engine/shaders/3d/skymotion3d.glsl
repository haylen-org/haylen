// The motion of the sky of a 3D view, which the G-buffer draws last and at the farthest depth, so only the pixels that no surface covers take it. The program `skymotion3d` writes the pixels that each point of the sky moved by since the frame before, as the camera and the sky turned, into the motion image that the surfaces write, and leaves the other values of both images as a pixel without a surface holds them. The program `skymotion3d_ground` does the same for a sky whose lower half lies on a ground, which passes under a camera that moves. The variant `clouds` gives the side of the sky that a layer of clouds lies on the motion of the clouds, and the variant `stereo` draws both eyes of a pass of two views.
@include haylen/3d/skyground3d.glsl

@feature stereo HAYLEN_STEREO
@feature clouds HAYLEN_CLOUDS

@vs skymotion3d_vs
@requires multiview feature=stereo
layout(binding=1) uniform haylen_skymotion3d_params {
    // The size of the view in pixels and the farthest depth of the graphics API, then for each eye the matrix that takes a point of its view in clip space to the point where the frame before showed that point of the sky. A sky with clouds adds for each eye the same matrix for its clouds, and the row that tells how far such a point lies toward their side of the eye.
    vec4 pixels;
#ifdef HAYLEN_STEREO
    mat4 eye_to_previous[2];
#else
    mat4 to_previous;
#endif
#ifdef HAYLEN_CLOUDS
#ifdef HAYLEN_STEREO
    mat4 eye_clouds_to_previous[2];
    vec4 eye_clouds_side[2];
#else
    mat4 clouds_to_previous;
    vec4 clouds_side;
#endif
#endif
};

out vec4 sky_previous;
out vec2 sky_current;
flat out vec2 sky_pixels;
#ifdef HAYLEN_CLOUDS
out vec4 clouds_previous;
out float clouds_toward;
#endif

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, pixels.z, 1.0);
    sky_current = gl_Position.xy;
    sky_pixels = pixels.xy;
#ifdef HAYLEN_STEREO
    sky_previous = eye_to_previous[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
#else
    sky_previous = to_previous * vec4(gl_Position.xy, 1.0, 1.0);
#endif
#ifdef HAYLEN_CLOUDS
#ifdef HAYLEN_STEREO
    clouds_previous = eye_clouds_to_previous[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
    clouds_toward = dot(eye_clouds_side[gl_ViewIndex], vec4(gl_Position.xy, 1.0, 1.0));
#else
    clouds_previous = clouds_to_previous * vec4(gl_Position.xy, 1.0, 1.0);
    clouds_toward = dot(clouds_side, vec4(gl_Position.xy, 1.0, 1.0));
#endif
#endif
}
@end

@fs skymotion3d_fs
in vec4 sky_previous;
in vec2 sky_current;
flat in vec2 sky_pixels;
#ifdef HAYLEN_CLOUDS
in vec4 clouds_previous;
in float clouds_toward;
#endif

layout(location=0) out vec4 frag_surface;
layout(location=1) out vec4 frag_motion;

void main() {
    vec4 before = sky_previous;
#ifdef HAYLEN_CLOUDS
    before = clouds_toward > 0.0 ? clouds_previous : sky_previous;
#endif
    frag_surface = vec4(0.0);
    frag_motion = vec4((sky_current - before.xy / before.w) * vec2(0.5, -0.5) * sky_pixels, 0.0, 0.0);
}
@end

@vs skymotion3d_ground_vs
@requires multiview feature=stereo
layout(binding=1) uniform haylen_skymotion3d_ground_params {
    // The size of the view in pixels and the farthest depth of the graphics API, the radius of the dome over the ground and the height over it that the sky was seen from, then for each eye the matrix that takes a point of its view in clip space, whose depth it sets to the near plane, to the point of the world of a camera that stands at the origin, the matrix that takes a point of the picture to the point where the frame before showed it, and the place of the eye from the middle of the ground.
    vec4 pixels;
    vec4 ground;
#ifdef HAYLEN_STEREO
    mat4 eye_to_world[2];
    mat4 eye_to_previous[2];
    vec4 eye[2];
#else
    mat4 to_world;
    mat4 to_previous;
    vec4 eye;
#endif
};

out vec4 sky_near;
out vec2 sky_current;
flat out vec4 sky_ground;
flat out vec3 sky_eye;
flat out mat4 sky_to_previous;

void main() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, pixels.z, 1.0);
    sky_current = gl_Position.xy;
    sky_ground = vec4(pixels.xy, ground.xy);
#ifdef HAYLEN_STEREO
    sky_near = eye_to_world[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
    sky_eye = eye[gl_ViewIndex].xyz;
    sky_to_previous = eye_to_previous[gl_ViewIndex];
#else
    sky_near = to_world * vec4(gl_Position.xy, 1.0, 1.0);
    sky_eye = eye.xyz;
    sky_to_previous = to_previous;
#endif
}
@end

@fs skymotion3d_ground_fs
in vec4 sky_near;
in vec2 sky_current;
flat in vec4 sky_ground;
flat in vec3 sky_eye;
flat in mat4 sky_to_previous;

layout(location=0) out vec4 frag_surface;
layout(location=1) out vec4 frag_motion;

@include_block haylen_sky_ground3d

void main() {
    vec3 met = haylen_sky_ground(sky_eye, normalize(sky_near.xyz / sky_near.w), sky_ground.zw);
    vec4 sky_previous = sky_to_previous * vec4(met, 1.0);
    frag_surface = vec4(0.0);
    frag_motion = vec4((sky_current - sky_previous.xy / sky_previous.w) * vec2(0.5, -0.5) * sky_ground.xy, 0.0, 0.0);
}
@end

@program skymotion3d skymotion3d_vs skymotion3d_fs
@program skymotion3d_ground skymotion3d_ground_vs skymotion3d_ground_fs
@variants skymotion3d [stereo] [clouds]
@variants skymotion3d_ground [stereo]
