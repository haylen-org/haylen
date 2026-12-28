// The surface of grass, bushes and trees on the surface contract of `haylen/3d/surface3d.glsl`, which bends in the wind of the scene: each vertex sways along the wind by the square of its height over the bend height of its material, as a stem bends more toward its tip, with gusts that roll across the world and a flutter of the leaves, so a batch of copies moves as a field does, and it leans away from the benders of the wind, such as characters that walk through the grass. Its color is its base color times its texture and the colors of its vertices, and the alpha of the texture cuts its leaves.
@include haylen/3d/surface3d.glsl
@include haylen/3d/wind3d.glsl

@block surface_vertex
@include_block haylen_wind3d

// How the plant answers the wind: its bend height, the height in meters of its mesh where it bends in full, then the shares it takes of the sway, of the flutter and of the push of the benders.
layout(binding=7) uniform foliage3d_bend {
    vec4 foliage_bend;
};

void haylen_vertex(inout HaylenVertex v) {
    float share = clamp(v.object_position.y / max(foliage_bend.x, 1e-3), 0.0, 1.0);
    float height = foliage_bend.x * length(v.model[1].xyz);

    // Each copy, placed by its own matrix, takes the gust where its root stands, so a field sways in waves and no plant tears apart.
    vec3 root = v.model[3].xyz;
    vec4 wind = haylen_wind_direction(v);
    float strength = wind.w * foliage_bend.y;
    vec2 lean = wind.xz * (strength * haylen_wind_gust(v, root));

    // A bender pushes the plant away from its center over the ground, by how near the center comes to the stem between its root and its top, and a plant that takes no push skips them all.
    int benders = foliage_bend.w > 0.0 ? haylen_wind_bender_count(v) : 0;
    for (int index = 0; index < benders; ++index) {
        vec4 bender = haylen_wind_bender(v, index);
        vec2 away = root.xz - bender.xz;
        float above = bender.y - clamp(bender.y, root.y, root.y + height);
        float push = clamp(1.0 - length(vec3(away, above)) / bender.w, 0.0, 1.0) * foliage_bend.w;
        lean += away * (push / max(length(away), 1e-4));
    }

    // A stem never lies lower than a full lean, and its top comes down as it leans, since a stem keeps its length.
    lean /= max(length(lean), 1.0);
    float bend = share * share * height;
    float flutter = haylen_wind_flutter(v, v.world_position, 1.0) * strength * foliage_bend.z * bend * 0.25;
    v.world_position += vec3(lean.x, -0.5 * dot(lean, lean), lean.y) * bend + (vec3(0.0, 1.0, 0.0) + v.world_normal) * flutter;
}
@end

@block surface_fragment
// The material of the surface: its base color in linear light, and its roughness with 1 in its second number when its base color texture holds sRGB values that the sampler does not decode.
layout(binding=6) uniform foliage3d_material {
    vec4 foliage_color;
    vec4 foliage_settings;
};

#ifdef HAYLEN_UV
layout(binding=0) uniform texture2D foliage_texture;
layout(binding=0) uniform sampler foliage_sampler;
#endif

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    vec4 color = foliage_color * f.color;
#ifdef HAYLEN_UV
    vec4 texel = texture(sampler2D(foliage_texture, foliage_sampler), f.uv);
    if (foliage_settings.y > 0.5) {
        texel.rgb = haylen_decode_srgb(texel.rgb);
    }
    color *= texel;
#endif
    s.base_color = color.rgb;
    s.alpha = color.a;
    s.roughness = foliage_settings.x;
}
@end

// Foliage is lit or unlit, with or without normals, texture coordinates and vertex colors, cut by its mask or drawn whole, in the views with the soft filters of the shadows of their lights, the G-buffer, the mask of outlines and the shadow maps with the moments of the variance filters, and casts into the transmittance map of the shadows when it blends, and blended foliage draws with the variants of `additive` in a view whose camera clears only its depth. Foliage in the views of two eyes that a pass of two views draws at once takes every variant of the views, `additive` ones among them, of the G-buffer of their depth prepass, of the mask of their outlines and of the casters of their planar shadows again with `stereo`.
@variants surface3d (lit) [normal] [uv] [color] [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (lit) [normal] [uv] [color] [mask] (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d [uv] [color] [mask] [logdepth] [worldeffects]
@variants surface3d (additive) (lit) [normal] [uv] [color] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (additive) [uv] [color] [logdepth]
@variants surface3d (gbuffer) [normal] [uv] [color] [mask] [motion] [logdepth]
@variants surface3d (caster) [uv] [color] [mask] [depthmoments]
@variants surface3d (caster) (transmittance) [uv] [color]
@variants surface3d (outline) [normal] [uv] [color] [mask] [logdepth]
@variants surface3d (stereo) (lit) [normal] [uv] [color] [mask] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth] [worldeffects]
@variants surface3d (stereo) (lit) [normal] [uv] [color] [mask] (shadows) [pcss] [moments] [occlusion] [logdepth] (lampshadows)
@variants surface3d (stereo) [uv] [color] [mask] [logdepth] [worldeffects]
@variants surface3d (stereo) (gbuffer) [normal] [uv] [color] [mask] [motion] [logdepth]
@variants surface3d (stereo) (caster) [uv] [color] [mask]
@variants surface3d (stereo) (outline) [normal] [uv] [color] [mask] [logdepth]
@variants surface3d (stereo) (additive) (lit) [normal] [uv] [color] [shadows|shadows pcss|shadows moments|shadows pcss moments] [occlusion] [logdepth]
@variants surface3d (stereo) (additive) [uv] [color] [logdepth]
