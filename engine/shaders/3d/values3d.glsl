// The values of a standard material that the debug views of 3D show in place of its light, on the surface contract of `haylen/3d/surface3d.glsl`: a checker along the coordinates of its base color texture, the mip level that each pixel reads of that texture, its metallic share and its occlusion. The renderer draws it over the depth that the surface itself wrote, so the points that the alpha of the surface cuts away stay cut.
@include haylen/3d/surface3d.glsl
@include haylen/3d/palette3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
    // The value of the material shows alone, without the tint of its instance.
    v.tint = vec4(1.0);
}
@end

@block surface_fragment
// The settings: the value, 0 for the checker, 1 for the mip level, 2 for the metallic share and 3 for the occlusion. For a mip level, the last level that the image of the texture holds and the level of the texture that its first one is, which a streamed texture raises while its finer levels load. For the metallic share, that of the material and 1 where the texture scales it. For the occlusion, its strength in the third number, 0 without a texture. Then the two rows of the transform of the coordinates of the texture, whose last number picks the second coordinates with its lowest bit.
layout(binding=6) uniform values3d_material {
    vec4 value_settings;
    vec4 value_across;
    vec4 value_down;
};

layout(binding=0) uniform texture2D value_texture;
layout(binding=0) uniform sampler value_sampler;

@include_block haylen_palette3d

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    int kind = int(value_settings.x + 0.5);
    vec4 texel = vec4(1.0);
    vec3 shown = vec3(0.0);
#ifdef HAYLEN_UV
    vec3 coordinates = vec3(mod(value_down.w, 2.0) > 0.5 ? f.uv1 : f.uv, 1.0);
    vec2 place = vec2(dot(value_across.xyz, coordinates), dot(value_down.xyz, coordinates));
    vec2 size = vec2(textureSize(sampler2D(value_texture, value_sampler), 0));
    vec2 across = dFdx(place) * size;
    vec2 down = dFdy(place) * size;
    float level = min(0.5 * log2(max(max(dot(across, across), dot(down, down)), 1.0)), value_settings.y) + value_settings.z;
    texel = texture(sampler2D(value_texture, value_sampler), place);

    // Eight cells span the image, with red along the first coordinate and green along the second.
    vec2 cell = floor(place * 8.0);
    float light = mod(cell.x + cell.y, 2.0) < 0.5 ? 1.0 : 0.5;
    shown = kind == 0 ? haylen_decode_srgb(vec3(fract(place), 0.25) * light) : haylen_palette_step(int(floor(level + 0.5)));
#endif
    if (kind == 2) {
        shown = haylen_decode_srgb(vec3(value_settings.y * mix(1.0, texel.b, value_settings.z)));
    } else if (kind == 3) {
        shown = haylen_decode_srgb(vec3(1.0 + value_settings.z * (texel.r - 1.0)));
    }
    s.base_color = shown;
    s.alpha = 1.0;
}
@end

@variants surface3d [uv] [logdepth] [skin] [morph]
