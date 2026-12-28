// The surface of the plinth of the 3D stage of the test project: a checkerboard of squares of a meter in two shades of its color with darker lines every 5 meters, which tell scale and motion, and a darker side, on the surface contract of the engine.
@include haylen/3d/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=1) uniform ground_values {
    vec4 ground_color;
};

// How much darker every other square and the lines of 5 meters are than the color, how wide the lines are in meters, and how much darker the sides are.
const float ground_square = 0.12;
const float ground_line = 0.2;
const float ground_width = 0.03;
const float ground_side = 0.55;

// The share of the lines every `spacing` meters of the world, counted from the `start` where its origin stands, that covers the point, fading over one pixel at their edges and fading out where they would come closer than a few pixels apart.
float ground_lines(vec2 point, vec2 start, float spacing) {
    vec2 cell = point / spacing + fract(start / spacing);
    vec2 pixel = max(fwidth(cell), vec2(1.0e-5));
    vec2 distance = abs(fract(cell - 0.5) - 0.5) / pixel;
    vec2 half_width = vec2(ground_width / spacing) / pixel * 0.5;
    vec2 cover = clamp(half_width + 0.5 - distance, 0.0, 1.0);
    float line = max(cover.x, cover.y);
    float crowd = max(pixel.x, pixel.y) * 8.0;
    return line * clamp(1.0 - crowd, 0.0, 1.0);
}

// The share of the dark squares in the pixel, from the area that they cover in it, so the board turns into its mean color far away and never shimmers.
float ground_board(vec2 point, vec2 start) {
    vec2 cell = point + mod(start, 2.0);
    vec2 pixel = max(fwidth(cell), vec2(1.0e-5));
    vec2 cover = 2.0 * (abs(fract((cell - 0.5 * pixel) * 0.5) - 0.5) - abs(fract((cell + 0.5 * pixel) * 0.5) - 0.5)) / pixel;
    return 0.5 - 0.5 * cover.x * cover.y;
}

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    float top = smoothstep(0.6, 0.9, s.normal.y);
    vec2 point = f.world_position.xz;
    vec2 start = haylen_world_start().xz;
    float dark = max(ground_board(point, start) * ground_square, ground_lines(point, start, 5.0) * ground_line);
    s.base_color = ground_color.rgb * (1.0 - dark * top) * mix(ground_side, 1.0, top);
    s.roughness = 0.9;
}
@end

// The plinth reads the normals of its mesh alone, in the views, the G-buffer, the shadow maps and the outline of a test that picks it, and takes the shadows of every filter, the soft ones of PCSS and the moments of the variance filters included. The lines of `stereo` draw both eyes of a headset in one pass.
@variants surface3d (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (outline) (normal) [logdepth]
@variants surface3d (caster)
@variants surface3d (stereo) (lit) (normal) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (stereo) (gbuffer) (normal) [motion] [logdepth]
@variants surface3d (stereo) (outline) (normal) [logdepth]
@variants surface3d (stereo) (caster)
