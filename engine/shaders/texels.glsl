// Copies the pixels of one layer of one mip level of a texture of any kind into images of 8 bits that every GPU device reads back, one program for each kind of texture. The programs write formats of 8 bits as their bytes, and the variant `floats` writes the bits of the float of each channel into an image of its own, so every other format reaches the CPU as the GPU samples it. The variant `view` draws the layer as a picture of any size for a person to look at, with the channels and the range of values that it picks, and `depth` with it reads a texture of depths, which show as gray.
@include haylen/screen.glsl
@feature floats HAYLEN_FLOATS
@feature view HAYLEN_VIEW
@feature depth HAYLEN_DEPTH
@variants flat [floats|view|view depth]
@variants array [floats|view|view depth]
@variants volume [floats|view]
@variants cube [floats|view|view depth]
@variants cubeArray [floats|view|view depth]

@block texels_out
// The mip level, the layer, face or slice, the side of the faces of a cube in pixels, and 1 for colors in linear light, which take the curve of sRGB. A picture adds the pixels of the level that one of its own covers with the value that shows black and what brings the range to 1, the weights of the channel that it shows as gray, and 1 for a picture that keeps the alpha, for colors multiplied by their alpha and for one channel alone.
layout(binding=0) uniform haylen_texels_params {
    vec4 texels_place;
#ifdef HAYLEN_VIEW
    vec4 texels_view;
    vec4 texels_channel;
    vec4 texels_picture;
#endif
};

// The pixel of the level that the pixel of the target shows.
ivec2 texels_pixel() {
#ifdef HAYLEN_VIEW
    return ivec2((floor(gl_FragCoord.xy) + 0.5) * texels_view.xy);
#else
    return ivec2(gl_FragCoord.xy);
#endif
}

vec3 texels_encode(vec3 color) {
    return mix(color * 12.92, 1.055 * pow(max(color, vec3(0.0031308)), vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), color));
}

#ifdef HAYLEN_FLOATS
layout(location=0) out vec4 frag_red;
layout(location=1) out vec4 frag_green;
layout(location=2) out vec4 frag_blue;
layout(location=3) out vec4 frag_alpha;

// The four bytes of a float from its lowest one, as the channels of a pixel of 8 bits hold them.
vec4 texels_bytes(float value) {
    uint bits = floatBitsToUint(value);
    return vec4(uvec4(bits, bits >> 8, bits >> 16, bits >> 24) & 255u) / 255.0;
}

void texels_write(vec4 texel) {
    frag_red = texels_bytes(texel.r);
    frag_green = texels_bytes(texel.g);
    frag_blue = texels_bytes(texel.b);
    frag_alpha = texels_bytes(texel.a);
}
#else
layout(location=0) out vec4 frag_color;

#ifdef HAYLEN_VIEW
// The picture is a render target, whose colors are multiplied by their alpha.
void texels_write(vec4 texel) {
#ifdef HAYLEN_DEPTH
    texel = vec4(texel.rrr, 1.0);
#endif
    float alpha = texels_picture.x > 0.5 ? clamp(texel.a, 0.0, 1.0) : 1.0;
    vec3 color = texel.rgb;
    if (texels_picture.z > 0.5) {
        color = vec3(dot(texel, texels_channel));
    } else if (texels_picture.x > 0.5 && texels_picture.y > 0.5) {
        color /= max(texel.a, 0.0001);
    }

    color = clamp((color - texels_view.z) * texels_view.w, 0.0, 1.0);
    if (texels_place.w > 0.5) {
        color = texels_encode(color);
    }
    frag_color = vec4(color * alpha, alpha);
}
#else
void texels_write(vec4 texel) {
    if (texels_place.w > 0.5) {
        texel.rgb = texels_encode(texel.rgb);
    }
    frag_color = texel;
}
#endif
#endif
@end

// The direction of the center of a pixel of a face of a cube, whose faces run in the order +X, -X, +Y, -Y, +Z and -Z with their rows from the top.
@block texels_direction
vec3 texels_direction(int face) {
    vec2 place = (vec2(texels_pixel()) + 0.5) / texels_place.z * 2.0 - 1.0;
    if (face == 0) {
        return vec3(1.0, -place.y, -place.x);
    }
    if (face == 1) {
        return vec3(-1.0, -place.y, place.x);
    }
    if (face == 2) {
        return vec3(place.x, 1.0, place.y);
    }
    if (face == 3) {
        return vec3(place.x, -1.0, -place.y);
    }
    if (face == 4) {
        return vec3(place.x, -place.y, 1.0);
    }
    return vec3(-place.x, -place.y, -1.0);
}
@end

// The texture that a program of depths reads as well, which takes a name for each sample type.
@block texels_input
#ifdef HAYLEN_DEPTH
@sample_type texels_depths depth
#define texels_source texels_depths
#else
@sample_type texels_colors unfilterable_float
#define texels_source texels_colors
#endif
@sampler_type texels_sampler nonfiltering
@end

@fs texels_flat_fs
@include_block texels_out
@include_block texels_input
layout(binding=0) uniform texture2D texels_source;
layout(binding=0) uniform sampler texels_sampler;

void main() {
    texels_write(texelFetch(sampler2D(texels_source, texels_sampler), texels_pixel(), int(texels_place.x)));
}
@end

@fs texels_array_fs
@include_block texels_out
@include_block texels_input
layout(binding=0) uniform texture2DArray texels_source;
layout(binding=0) uniform sampler texels_sampler;

void main() {
    texels_write(texelFetch(sampler2DArray(texels_source, texels_sampler), ivec3(texels_pixel(), texels_place.y), int(texels_place.x)));
}
@end

@fs texels_volume_fs
@include_block texels_out
@sample_type texels_colors unfilterable_float
@sampler_type texels_sampler nonfiltering
layout(binding=0) uniform texture3D texels_colors;
layout(binding=0) uniform sampler texels_sampler;

void main() {
    texels_write(texelFetch(sampler3D(texels_colors, texels_sampler), ivec3(texels_pixel(), texels_place.y), int(texels_place.x)));
}
@end

@fs texels_cube_fs
@include_block texels_out
@include_block texels_input
@include_block texels_direction
layout(binding=0) uniform textureCube texels_source;
layout(binding=0) uniform sampler texels_sampler;

void main() {
    texels_write(textureLod(samplerCube(texels_source, texels_sampler), texels_direction(int(texels_place.y)), texels_place.x));
}
@end

@fs texels_cube_array_fs
@include_block texels_out
@include_block texels_input
@include_block texels_direction
layout(binding=0) uniform textureCubeArray texels_source;
layout(binding=0) uniform sampler texels_sampler;

void main() {
    int layer = int(texels_place.y);
    texels_write(textureLod(samplerCubeArray(texels_source, texels_sampler), vec4(texels_direction(layer % 6), float(layer / 6)), texels_place.x));
}
@end

@program flat screen_vs texels_flat_fs
@program array screen_vs texels_array_fs
@program volume screen_vs texels_volume_fs
@program cube screen_vs texels_cube_fs
@program cubeArray screen_vs texels_cube_array_fs
