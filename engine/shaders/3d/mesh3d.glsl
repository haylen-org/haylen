// The forward program of the meshes of 3D, which draws a surface in the base color of its material in linear light, times the exposure of its view, into the color image of the view. The renderer compiles it with `HAYLEN_UV` for a base color texture, `HAYLEN_COLOR` for the colors of the vertices and `HAYLEN_MASK` for a surface that draws only where its alpha reaches the cutoff of its material.
@vs mesh3d_vs
layout(binding=0) uniform mesh3d_view {
    // The projection by the view of the camera, and the exposure of the view in its first number.
    mat4 view_projection;
    vec4 view_settings;
};

// The block of the instance, which the renderer keeps for every instance of a world in a uniform buffer and binds at the place of the instance. Its tint is in linear light.
layout(binding=1) uniform mesh3d_instance {
    mat4 model;
    vec4 tint;
};

in vec3 position;
#ifdef HAYLEN_UV
in vec2 uv0;
out vec2 uv;
#endif
#ifdef HAYLEN_COLOR
in vec4 color;
out vec4 vertex_color;
#endif
flat out vec4 instance_tint;

void main() {
    gl_Position = view_projection * (model * vec4(position, 1.0));
#ifdef HAYLEN_UV
    uv = uv0;
#endif
#ifdef HAYLEN_COLOR
    vertex_color = color;
#endif
    instance_tint = vec4(tint.rgb * view_settings.x, tint.a);
}
@end

@fs mesh3d_fs
// The base color in linear light, which the renderer decodes from the sRGB of the material, and the settings: the alpha cutoff, 1 when the base color texture holds sRGB values that the sampler does not decode, and 1 when the surface blends, while every other surface draws with an alpha of 1.
layout(binding=2) uniform mesh3d_material {
    vec4 base_color;
    vec4 material_settings;
};

#ifdef HAYLEN_UV
layout(binding=0) uniform texture2D base_color_texture;
layout(binding=0) uniform sampler base_color_sampler;
in vec2 uv;
#endif
#ifdef HAYLEN_COLOR
in vec4 vertex_color;
#endif
flat in vec4 instance_tint;

out vec4 frag_color;

vec3 decode_srgb(vec3 encoded) {
    vec3 low = encoded / 12.92;
    vec3 high = pow((encoded + 0.055) / 1.055, vec3(2.4));
    return mix(high, low, vec3(lessThanEqual(encoded, vec3(0.04045))));
}

void main() {
    vec4 result = base_color * instance_tint;
#ifdef HAYLEN_UV
    vec4 texel = texture(sampler2D(base_color_texture, base_color_sampler), uv);
    if (material_settings.y > 0.5) {
        texel.rgb = decode_srgb(texel.rgb);
    }
    result *= texel;
#endif
#ifdef HAYLEN_COLOR
    result *= vertex_color;
#endif
#ifdef HAYLEN_MASK
    if (result.a < material_settings.x) {
        discard;
    }
#endif
    if (material_settings.z < 0.5) {
        result.a = 1.0;
    }
    // Blended surfaces draw premultiplied by their alpha, and opaque ones keep an alpha of 1.
    frag_color = vec4(result.rgb * result.a, result.a);
}
@end

@program mesh3d mesh3d_vs mesh3d_fs
