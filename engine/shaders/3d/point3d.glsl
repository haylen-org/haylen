// The surface of the points of `graphics3d::Points3D` on the surface contract of `haylen/3d/surface3d.glsl`: each point is a quad that faces the camera, one pixel wider than the point on every side, whose fragment stage measures its distance to the edge of the point in pixels, so the edge fades over one pixel at any size, distance and density. A point smaller than a pixel keeps the size of one and fades instead.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The size of the points in meters, or in points of the screen for 1 in the second number, and the turn of every point in radians.
layout(binding=1) uniform point3d_shape {
    vec4 point_shape;
};

void haylen_vertex(inout HaylenVertex v) {
    // The first texture coordinate names the corner, and the second pair holds the share of the size and the turn of the point.
    int code = int(uv0.x + 0.5);
    vec2 corner = vec2((code & 1) != 0 ? 1.0 : -1.0, (code & 2) != 0 ? 1.0 : -1.0);
    mat4 clip = v.previous ? haylen_previous_view_projection : haylen_view_projection;
    float w = (clip * vec4(v.world_position, 1.0)).w;
    v.uv = vec2(0.0);
    v.uv1 = vec2(0.0);

    // A point behind the camera draws nothing.
    if (w <= 1e-5) {
        return;
    }

    // The rows of the matrix give the directions of the screen in the world, across the direction of the camera, which the row of `w` holds in perspective and the cross product of the other two without it. The pixels count the same along both, also in the square map of a shadow.
    vec3 row_x = vec3(clip[0].x, clip[1].x, clip[2].x);
    vec3 row_y = vec3(clip[0].y, clip[1].y, clip[2].y);
    vec3 row_w = vec3(clip[0].w, clip[1].w, clip[2].w);
    vec3 forward = normalize(dot(row_w, row_w) > 1e-12 ? row_w : cross(row_x, row_y));
    float reach_x = length(row_x - forward * dot(row_x, forward));
    float reach_y = length(row_y - forward * dot(row_y, forward));
    vec2 half_pixels = vec2(reach_y / reach_x, 1.0) * haylen_view_pixels.y * 0.5;

    // A step of one pixel in the world, which keeps its distance to the camera.
    vec3 step_x = cross(row_y, forward);
    vec3 step_y = cross(forward, row_x);
    float volume = dot(row_x, step_x);
    step_x *= w / (volume * half_pixels.x);
    step_y *= w / (volume * half_pixels.y);

    float half_size = uv1.x * point_shape.x * 0.5;
    if (point_shape.y > 0.5) {
        half_size *= haylen_view_pixels.z;
    } else {
        half_size *= haylen_instance_scale(v.model) * reach_y * half_pixels.y / w;
    }

    float angle = uv1.y + point_shape.z;
    vec2 right = vec2(cos(angle), sin(angle));
    vec2 place = corner * (max(half_size, 0.5) + 1.0);
    vec2 offset = right * place.x + vec2(-right.y, right.x) * place.y;
    vec3 toward = haylen_toward_camera(v.world_position);
    v.world_position += step_x * offset.x + step_y * offset.y;

    // The axes of the point in the world, by which a lit point shades as a ball does, with the side that a mirrored view turns them to.
    vec3 axis_x = normalize(step_x * right.x + step_y * right.y);
    vec3 axis_y = step_y * right.x - step_x * right.y;
    v.custom0 = vec4(place, half_size, dot(cross(toward, axis_x), axis_y) < 0.0 ? -1.0 : 1.0);
    v.custom1 = vec4(axis_x, 0.0);
}
@end

@block surface_fragment
// The shape of the points, 0 for round and 1 for square ones, 1 for points that show a texture, 1 for a texture that holds sRGB values that the sampler does not decode and 1 for the texture of a render target, whose colors a draw left multiplied by their alpha.
layout(binding=6) uniform point3d_style {
    vec4 point_style;
};

layout(binding=0) uniform texture2D point3d_texture;
layout(binding=0) uniform sampler point3d_sampler;

// The share of the pixel that the point covers.
float point3d_cover(HaylenFragment f) {
    vec2 place = f.custom0.xy;
    float half_size = max(f.custom0.z, 0.5);
    float edge = point_style.x < 0.5 ? length(place) - half_size : max(abs(place.x), abs(place.y)) - half_size;
    float opacity = min(f.custom0.z * 2.0, 1.0);
    return clamp(0.5 - edge, 0.0, 1.0) * opacity * opacity;
}

float haylen_coverage(HaylenFragment f) {
    return point3d_cover(f) * f.color.a > 1.0 / 255.0 ? 1.0 : 0.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb;
    s.alpha = f.color.a * point3d_cover(f);
    s.roughness = 1.0;
    float half_size = max(f.custom0.z, 0.5);
    vec4 texel = texture(sampler2D(point3d_texture, point3d_sampler), clamp(vec2(f.custom0.x, -f.custom0.y) / half_size * 0.5 + 0.5, 0.0, 1.0));
    if (point_style.y > 0.5) {
        if (point_style.w > 0.5) {
            texel.rgb /= max(texel.a, 1.0 / 255.0);
        }
        if (point_style.z > 0.5) {
            texel.rgb = haylen_decode_srgb(texel.rgb);
        }
        s.base_color *= texel.rgb;
        s.alpha *= texel.a;
    }
#ifdef HAYLEN_LIT
    // A lit point shades as a ball, and a square one as the flat side that it shows.
    if (point_style.x < 0.5) {
        vec2 turn = f.custom0.xy / half_size;
        turn /= max(length(turn), 1.0);
        vec3 axis_x = normalize(f.custom1.xyz);
        vec3 axis_y = cross(f.face_normal, axis_x) * f.custom0.w;
        s.normal = normalize(axis_x * turn.x + axis_y * turn.y + f.face_normal * sqrt(max(1.0 - dot(turn, turn), 0.0)));
    }
#endif
}
@end

// The points blend over what lies behind them, so they take the variants of the view, lit or unlit, those of `additive` in a view whose camera clears only its depth, the revealage, the mask of outlines, which a pick draws too, and the transmittance map of the shadows, and those of the views of two eyes that a pass draws at once with `stereo`.
@variants surface3d (coverage) (lit) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (coverage) (uv) (color) [logdepth]
@variants surface3d (additive) (coverage) (lit) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (additive) (coverage) (uv) (color) [logdepth]
@variants surface3d (coverage) (reveal) (uv) (color) [logdepth]
@variants surface3d (coverage) (outline) (uv) (color) [logdepth]
@variants surface3d (coverage) (caster) (transmittance) (uv) (color)
@variants surface3d (stereo) (coverage) (lit) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (stereo) (coverage) (uv) (color) [logdepth]
@variants surface3d (stereo) (additive) (coverage) (lit) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (stereo) (additive) (coverage) (uv) (color) [logdepth]
@variants surface3d (stereo) (coverage) (reveal) (uv) (color) [logdepth]
@variants surface3d (stereo) (coverage) (outline) (uv) (color) [logdepth]
