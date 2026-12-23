// The motion of the sky of a 3D view, which the G-buffer draws last and at the farthest depth, so only the pixels that no surface covers take it. The program `skymotion3d` writes the pixels that each point of the sky moved by since the frame before, as the camera and the sky turned, into the motion image that the surfaces write, and leaves the other values of both images as a pixel without a surface holds them. The variant `stereo` draws both eyes of a pass of two views.
@feature stereo HAYLEN_STEREO

@vs skymotion3d_vs
@requires multiview feature=stereo
layout(binding=1) uniform haylen_skymotion3d_params {
    // The size of the view in pixels and the farthest depth of the graphics API, then for each eye the matrix that takes a point of its view in clip space to the point where the frame before showed that point of the sky.
    vec4 pixels;
#ifdef HAYLEN_STEREO
    mat4 eye_to_previous[2];
#else
    mat4 to_previous;
#endif
};

out vec4 sky_previous;
out vec2 sky_current;
flat out vec2 sky_pixels;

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
}
@end

@fs skymotion3d_fs
in vec4 sky_previous;
in vec2 sky_current;
flat in vec2 sky_pixels;

layout(location=0) out vec4 frag_surface;
layout(location=1) out vec4 frag_motion;

void main() {
    frag_surface = vec4(0.0);
    frag_motion = vec4((sky_current - sky_previous.xy / sky_previous.w) * vec2(0.5, -0.5) * sky_pixels, 0.0, 0.0);
}
@end

@program skymotion3d skymotion3d_vs skymotion3d_fs
@variants skymotion3d [stereo]
