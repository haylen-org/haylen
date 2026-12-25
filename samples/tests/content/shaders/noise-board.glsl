// A surface of 3D for test PRC-003: a board that computes the noise of `procedural3d.texturePattern` for every pixel, on the surface contract of the engine, beside a board that reads it from a texture.
@include haylen/3d/surface3d.glsl
@include haylen/noise.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
@include_block haylen_noise

// The features across the board, the octaves, the gain and the seed of the noise.
layout(binding=6) uniform noise_board {
    vec4 board_noise;
};

// The gray runs from black at 0.2 to white at 0.8 as the one of the texture does, in sRGB, which becomes linear light here.
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    int features = int(board_noise.x);
    float number = haylen_fractal2d(f.uv * board_noise.x, ivec2(features), int(board_noise.y), board_noise.z, int(board_noise.w)) * 0.5 + 0.5;
    float gray = clamp((number - 0.2) / 0.6, 0.0, 1.0);
    s.base_color = vec3(gray <= 0.04045 ? gray / 12.92 : pow((gray + 0.055) / 1.055, 2.4));
}
@end

// The board takes the normals and the texture coordinates of its mesh in the views and the G-buffer.
@variants surface3d (lit) (normal) (uv) [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (gbuffer) (normal) (uv) [motion] [logdepth]
@variants surface3d (caster)
