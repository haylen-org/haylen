// The surface of the lines of `graphics3d::Lines3D` on the surface contract of `haylen/3d/surface3d.glsl`. Each segment of a line is a strip of eight vertices that the vertex stage lays on the screen, a body between its ends and a part past each end for the cap or the joint, as wide as the line and one pixel wider on every side. The fragment stage measures its distance to the edge of the line in pixels, so the edge fades over one pixel at any width, distance and density, and a line thinner than a pixel keeps the width of one and fades instead.
@include haylen/3d/surface3d.glsl

@block surface_vertex
// The width of the line in meters, or in points of the screen for 1 in the second number, how far a joint may reach past its point in half widths before it is cut, and the shape of the joints, 0 for mitered, 1 for round and 2 for bevelled ones.
layout(binding=1) uniform line3d_shape {
    vec4 line_shape;
};

// The angle that stands for an end without a neighbor.
const float kLineOpenEnd = 10.0;

// The direction that two numbers fold onto an octahedron, which lie past 1 for an end without a neighbor.
vec3 line3d_unfold(vec2 folded) {
    vec3 direction = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    float back = max(-direction.z, 0.0);
    direction.x += direction.x >= 0.0 ? -back : back;
    direction.y += direction.y >= 0.0 ? -back : back;
    return normalize(direction);
}

// The angle between the segment and its neighbor at one end, seen from that end with the segment along the first axis, or the angle of an open end. The heading of a direction on the screen is the slope of its projection, so a neighbor that passes behind the camera still leaves the right way.
float line3d_joint(mat4 clip, mat4 model, vec4 end, vec2 folded, vec2 inward, vec2 across, vec2 half_pixels) {
    if (abs(folded.x) > 1.5) {
        return kLineOpenEnd;
    }

    vec4 ahead = clip * vec4(mat3(model) * line3d_unfold(folded), 0.0);
    vec2 heading = (ahead.xy * end.w - end.xy * ahead.w) * half_pixels;
    float size = length(heading);
    return size > 1e-12 ? atan(dot(heading, across) / size, dot(heading, inward) / size) : kLineOpenEnd;
}

// How far past its end a segment reaches in pixels: a sharp mitered joint within its limit as far as its tip, and every other joint and cap half a width.
float line3d_reach(float angle, float half_width) {
    float reach = half_width;
    if (line_shape.w < 0.5 && angle < kLineOpenEnd - 1.0) {
        float half_sine = abs(sin(angle * 0.5));
        reach = half_sine * line_shape.z >= 1.0 ? half_width * max(abs(cos(angle * 0.5)) / half_sine, 1.0) : half_width;
    }
    return reach + 1.0;
}

void haylen_vertex(inout HaylenVertex v) {
    // The first texture coordinate gives the corner in bits: the end, the side and whether it lies past the end. The position is the end of the vertex and the normal the other one.
    int corner = int(uv0.x + 0.5);
    bool last = (corner & 1) != 0;
    float side = (corner & 2) != 0 ? 1.0 : -1.0;
    bool past = (corner & 4) != 0;
    mat4 clip = v.previous ? haylen_previous_view_projection : haylen_view_projection;
    vec3 start = (v.model * vec4(last ? normal : position, 1.0)).xyz;
    vec3 stop = (v.model * vec4(last ? position : normal, 1.0)).xyz;
    vec4 start_clip = clip * vec4(start, 1.0);
    vec4 stop_clip = clip * vec4(stop, 1.0);

    // An end behind the camera moves along the segment to just in front of it, and a segment wholly behind it draws nothing.
    float farthest = max(start_clip.w, stop_clip.w);
    v.custom0 = vec4(0.0, 0.0, 1.0, 0.0);
    v.world_position = start;
    v.world_normal = vec3(0.0, 1.0, 0.0);
    v.world_tangent = vec4(1.0, 0.0, 0.0, 1.0);
    if (farthest <= 1e-5) {
        return;
    }
    float nearest = max(farthest * 1e-3, 1e-5);
    float start_cut = start_clip.w < nearest ? (nearest - start_clip.w) / (stop_clip.w - start_clip.w) : 0.0;
    float stop_cut = stop_clip.w < nearest ? (nearest - stop_clip.w) / (start_clip.w - stop_clip.w) : 0.0;
    vec3 from = mix(start, stop, start_cut);
    vec3 to = mix(stop, start, stop_cut);
    vec4 from_clip = mix(start_clip, stop_clip, start_cut);
    vec4 to_clip = mix(stop_clip, start_clip, stop_cut);

    // The rows of the matrix give the directions of the screen in the world, across the direction of the camera, which the row of `w` holds in perspective and the cross product of the other two without it. The pixels count the same along both, also in the square map of a shadow.
    vec3 row_x = vec3(clip[0].x, clip[1].x, clip[2].x);
    vec3 row_y = vec3(clip[0].y, clip[1].y, clip[2].y);
    vec3 row_w = vec3(clip[0].w, clip[1].w, clip[2].w);
    vec3 forward = normalize(dot(row_w, row_w) > 1e-12 ? row_w : cross(row_x, row_y));
    float reach_x = length(row_x - forward * dot(row_x, forward));
    float reach_y = length(row_y - forward * dot(row_y, forward));
    vec2 half_pixels = vec2(reach_y / reach_x, 1.0) * haylen_view_pixels.y * 0.5;
    float meter_pixels = reach_y * half_pixels.y;

    // The frame of the segment on the screen in pixels.
    vec2 span = (to_clip.xy / to_clip.w - from_clip.xy / from_clip.w) * half_pixels;
    float size = length(span);
    vec2 along = size > 1e-4 ? span / size : vec2(1.0, 0.0);
    vec2 across = vec2(-along.y, along.x);

    // A step of one pixel in the world at a distance of one along each direction of the screen, which keeps its distance to the camera.
    vec3 step_x = cross(row_y, forward);
    vec3 step_y = cross(forward, row_x);
    float volume = dot(row_x, step_x);
    step_x /= volume * half_pixels.x;
    step_y /= volume * half_pixels.y;

    // A width in meters covers the pixels that a meter across the view covers at the distance of each end.
    float scale = haylen_instance_scale(v.model);
    vec2 widths = mix(uv1, uv1.yx, vec2(start_cut, stop_cut)) * line_shape.x * 0.5;
    if (line_shape.y > 0.5) {
        widths *= haylen_view_pixels.z;
    } else {
        widths *= scale * meter_pixels / vec2(from_clip.w, to_clip.w);
    }

    float from_angle = kLineOpenEnd;
    float to_angle = kLineOpenEnd;
    if (size > 1e-4) {
        from_angle = start_cut > 0.0 ? kLineOpenEnd : line3d_joint(clip, v.model, from_clip, tangent.xy, along, across, half_pixels);
        to_angle = stop_cut > 0.0 ? kLineOpenEnd : line3d_joint(clip, v.model, to_clip, tangent.zw, -along, across, half_pixels);
    }

    // The vertex lies at its end, or past it as far as the cap or the joint reaches, on its side of the line.
    float own_width = max(last ? widths.y : widths.x, 0.5);
    float own_w = last ? to_clip.w : from_clip.w;
    float reach = past ? line3d_reach(last ? to_angle : from_angle, own_width) : 0.0;
    vec2 place = vec2(last ? size + reach : -reach, side * (own_width + 1.0));
    vec2 offset = along * (last ? reach : -reach) + across * place.y;
    v.world_position = (last ? to : from) + (step_x * offset.x + step_y * offset.y) * own_w;

    // The side of the line and the way its middle faces in the world, by which a lit line shades as a tube does.
    vec3 sideways = normalize(step_x * across.x + step_y * across.y);
    vec3 facing = cross(sideways, stop - start);
    vec3 toward = haylen_toward_camera(v.world_position);
    float facing_size = length(facing);
    facing = facing_size > 1e-12 ? facing / facing_size : normalize(toward);
    v.world_tangent = vec4(sideways, 1.0);
    v.world_normal = dot(facing, toward) < 0.0 ? -facing : facing;

    // The place in the frame of the segment runs straight over the screen, so it reaches the fragment stage times the distance of its end.
    v.custom0 = vec4(place * own_w, own_w, 0.0);
    v.custom1 = vec4(size, widths, 0.0);
    v.uv1 = vec2(from_angle, to_angle);

    // The dashes follow the distance along the line, in meters, or in points of the screen as the middle of the lines sees them, which the custom data of the instance gives with the offset of the dashes.
    float unit = scale;
    if (line_shape.y > 0.5) {
        vec4 middle = clip * (v.model * vec4(v.custom_data.xyz, 1.0));
        unit *= meter_pixels / (max(abs(middle.w), 1e-5) * haylen_view_pixels.z);
    }
    float moved = length(normal - position) * (last ? -stop_cut : start_cut);
    v.uv = vec2((uv0.y + moved) * unit + v.custom_data.w, 0.0);
}
@end

@block surface_fragment
// The shape of the joints as the vertex stage takes it, the limit of a mitered one, the shape of the caps, 0 for butt, 1 for round and 2 for square ones, and the length after which the dashes repeat, 0 for a line without dashes. Up to four dashes start and end at their distances from the start of the pattern, where two equal ones are none.
layout(binding=6) uniform line3d_style {
    vec4 line_style;
    vec4 line_dash_starts;
    vec4 line_dash_ends;
};

// The distance in pixels from the edge of the line around one of its ends, below 0 inside, at a place whose first number runs from the end into the segment. The strip is the distance from the sides of the segment. The two segments of a joint share it along the line that halves their angle, so no pixel of a translucent line blends twice.
float line3d_end(vec2 place, float angle, float half_width, float strip, out bool shared_away) {
    shared_away = false;
    float round_end = place.x < 0.0 ? length(place) - half_width : strip;
    if (angle > 9.0) {
        return abs(line_style.z - 1.0) < 0.5 ? round_end : max(strip, -place.x - (line_style.z > 1.5 ? half_width : 0.0));
    }

    vec2 neighbor = vec2(cos(angle), sin(angle));
    shared_away = place.x * (1.0 - neighbor.x) - place.y * neighbor.y < -0.01;
    if (abs(line_style.x - 1.0) < 0.5) {
        return round_end;
    }

    bool straight = neighbor.x < -0.9999;
    bool mitered = line_style.x < 0.5 && abs(sin(angle * 0.5)) * line_style.y >= 1.0;
    if (straight || mitered) {
        return strip;
    }

    vec2 outward = -normalize(neighbor + vec2(1.0, 0.0));
    return max(strip, dot(place, outward) - half_width * abs(outward.y));
}

// The length that the dashes cover from the start of the pattern to a distance along the line.
float line3d_dashed(float distance) {
    float turns = floor(distance / line_style.w);
    vec4 reached = clamp(vec4(distance - turns * line_style.w), line_dash_starts, line_dash_ends) - line_dash_starts;
    return turns * dot(line_dash_ends - line_dash_starts, vec4(1.0)) + dot(reached, vec4(1.0));
}

// The share of the pixel that the dashes cover along the line, whose edges so fade over one pixel and which turns into their share of the line where they get too short for the pixels to tell them apart.
float line3d_dashes(float distance) {
    if (line_style.w <= 0.0) {
        return 1.0;
    }

    float rate = max(length(vec2(dFdx(distance), dFdy(distance))), line_style.w * 1e-4);
    float middle = mod(distance, line_style.w);
    return clamp((line3d_dashed(middle + rate * 0.5) - line3d_dashed(middle - rate * 0.5)) / rate, 0.0, 1.0);
}

float line3d_alpha(HaylenFragment f) {
    vec2 place = f.custom0.xy / f.custom0.z;
    float size = f.custom1.x;
    float half_width = mix(f.custom1.y, f.custom1.z, clamp(place.x / max(size, 1e-4), 0.0, 1.0));
    float opacity = min(half_width * 2.0, 1.0);
    half_width = max(half_width, 0.5);
    float slope = (f.custom1.z - f.custom1.y) / max(size, 1.0);
    float strip = (abs(place.y) - half_width) * inversesqrt(1.0 + slope * slope);

    bool before_start;
    bool after_stop;
    float start = line3d_end(place, f.uv1.x, half_width, strip, before_start);
    float stop = line3d_end(vec2(size - place.x, place.y), f.uv1.y, half_width, strip, after_stop);
    float covered = clamp(0.5 - max(start, stop), 0.0, 1.0) * line3d_dashes(f.uv.x);
    return before_start || after_stop ? 0.0 : covered * opacity * f.color.a;
}

float haylen_coverage(HaylenFragment f) {
    return line3d_alpha(f) > 1.0 / 255.0 ? 1.0 : 0.0;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = f.color.rgb;
    s.alpha = line3d_alpha(f);
    s.roughness = 1.0;
#ifdef HAYLEN_LIT
    // A lit line shades as a tube, whose normal turns from one side over its middle to the other.
    float half_width = mix(f.custom1.y, f.custom1.z, clamp(f.custom0.x / f.custom0.z / max(f.custom1.x, 1e-4), 0.0, 1.0));
    float turn = clamp(f.custom0.y / f.custom0.z / max(half_width, 0.5), -1.0, 1.0);
    vec3 toward = dot(f.face_normal, f.view_direction) < 0.0 ? -f.face_normal : f.face_normal;
    s.normal = normalize(normalize(f.world_tangent.xyz) * turn + toward * sqrt(max(1.0 - turn * turn, 0.0)));
#endif
}
@end

// The lines blend over what lies behind them, so they take the variants of the view, lit or unlit, those of `additive` in a view whose camera clears only its depth, the revealage, the mask of outlines, which a pick draws too, and the transmittance map of the shadows, and those of the views of two eyes that a pass draws at once with `stereo`.
@variants surface3d (coverage) (lit) (normal) (tangent) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (coverage) (lit) (normal) (tangent) (uv) (color) (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d (coverage) (normal) (tangent) (uv) (color) [logdepth] [worldeffects]
@variants surface3d (additive) (coverage) (lit) (normal) (tangent) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (additive) (coverage) (normal) (tangent) (uv) (color) [logdepth]
@variants surface3d (coverage) (reveal) (normal) (tangent) (uv) (color) [logdepth]
@variants surface3d (coverage) (outline) (normal) (tangent) (uv) (color) [logdepth]
@variants surface3d (coverage) (caster) (transmittance) (normal) (tangent) (uv) (color)
@variants surface3d (stereo) (coverage) (lit) (normal) (tangent) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (stereo) (coverage) (lit) (normal) (tangent) (uv) (color) (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d (stereo) (coverage) (normal) (tangent) (uv) (color) [logdepth] [worldeffects]
@variants surface3d (stereo) (additive) (coverage) (lit) (normal) (tangent) (uv) (color) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (stereo) (additive) (coverage) (normal) (tangent) (uv) (color) [logdepth]
@variants surface3d (stereo) (coverage) (reveal) (normal) (tangent) (uv) (color) [logdepth]
@variants surface3d (stereo) (coverage) (outline) (normal) (tangent) (uv) (color) [logdepth]
