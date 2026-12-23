// The steps of a pixel in the world, by which a surface shader of `haylen/3d/surface3d.glsl` builds quads that face the camera with an edge of a known width in pixels, such as the points of a chart or of a scan. It pastes the block `haylen_pixel_step3d` into its vertex block and calls `haylen_pixel_steps` from its hook.
@block haylen_pixel_step3d
// Gives the steps of one pixel to the right and up in the world at the depth of a point, which keep the distance to the camera, and the pixels that a meter covers there. Returns false for a point behind the camera.
bool haylen_pixel_steps(vec3 world_position, bool previous, out vec3 step_x, out vec3 step_y, out float meter_pixels) {
    mat4 clip = previous ? haylen_previous_view_projection : haylen_view_projection;
    float w = (clip * vec4(world_position, 1.0)).w;
    step_x = vec3(0.0);
    step_y = vec3(0.0);
    meter_pixels = 0.0;
    if (w <= 1e-5) {
        return false;
    }

    // The rows of the matrix give the directions of the screen in the world, across the direction of the camera, which the row of `w` holds in perspective and the cross product of the other two without it. The pixels count the same along both, also in the square map of a shadow.
    vec3 row_x = vec3(clip[0].x, clip[1].x, clip[2].x);
    vec3 row_y = vec3(clip[0].y, clip[1].y, clip[2].y);
    vec3 row_w = vec3(clip[0].w, clip[1].w, clip[2].w);
    vec3 forward = normalize(dot(row_w, row_w) > 1e-12 ? row_w : cross(row_x, row_y));
    float reach_x = length(row_x - forward * dot(row_x, forward));
    float reach_y = length(row_y - forward * dot(row_y, forward));
    vec2 half_pixels = vec2(reach_y / reach_x, 1.0) * haylen_view_pixels.y * 0.5;

    step_x = cross(row_y, forward);
    step_y = cross(forward, row_x);
    float volume = dot(row_x, step_x);
    step_x *= w / (volume * half_pixels.x);
    step_y *= w / (volume * half_pixels.y);
    meter_pixels = reach_y * half_pixels.y / w;
    return true;
}
@end
