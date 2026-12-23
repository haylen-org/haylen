// The programs that copy a texture and a layer of a texture array into the array from which rays read the materials of a world of 3D.
@include haylen/screen.glsl
@include haylen/tone.glsl

@block tracetextures3d_copy
// The mip level that a lookup reads, the lookups along each side of the texels that a pixel covers, 1 over the side of the layer in pixels, and whether the sampler decodes the colors, which the layer keeps with the curve of sRGB, with the layer of an array.
layout(binding=0) uniform tracetextures3d_copy_params {
    vec4 copy_settings;
    vec4 copy_source;
};

in vec2 uv;
out vec4 frag_color;

vec4 copy_read(vec2 place);

void main() {
    int lookups = int(copy_settings.y + 0.5);
    vec4 sum = vec4(0.0);
    for (int row = 0; row < 16; ++row) {
        if (row >= lookups) {
            break;
        }
        for (int column = 0; column < 16; ++column) {
            if (column >= lookups) {
                break;
            }
            vec2 share = (vec2(column, row) + 0.5) / float(lookups) - 0.5;
            sum += copy_read(uv + share * copy_settings.z);
        }
    }
    vec4 value = sum / float(lookups * lookups);
    frag_color = copy_settings.w > 0.5 ? vec4(haylen_encode_srgb(value.rgb), value.a) : value;
}
@end

@fs tracetextures3d_texture_fs
layout(binding=0) uniform texture2D copy_image;
layout(binding=0) uniform sampler copy_sampler;
@include_block haylen_encode
@include_block tracetextures3d_copy

vec4 copy_read(vec2 place) {
    return textureLod(sampler2D(copy_image, copy_sampler), place, copy_settings.x);
}
@end

@program tracetextures3d_texture screen_vs tracetextures3d_texture_fs

@fs tracetextures3d_layer_fs
layout(binding=0) uniform texture2DArray copy_image;
layout(binding=0) uniform sampler copy_sampler;
@include_block haylen_encode
@include_block tracetextures3d_copy

vec4 copy_read(vec2 place) {
    return textureLod(sampler2DArray(copy_image, copy_sampler), vec3(place, copy_source.x), copy_settings.x);
}
@end

@program tracetextures3d_layer screen_vs tracetextures3d_layer_fs
