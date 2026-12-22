// The sky queue of a 3D view, which draws behind its surfaces at the farthest depth, so only the pixels that no surface covers take it. The program `sky3d_image` shows the background image of the camera as light, fitted to the view, over the clear color, and the program `sky3d_environment` shows the background of the environment of the view, its sky blurred by the roughness levels of its reflection cube.
@include haylen/tone3d.glsl

@vs sky3d_vs
layout(binding=1) uniform sky3d_vs_params {
    // The farthest depth of the graphics API in its first number.
    vec4 far_depth;
};

void main() {
    // A single triangle covers the view at the farthest depth.
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, far_depth.x, 1.0);
}
@end

@fs sky3d_image_fs
// The rows of the 2D affine transform that takes a point of the view, from 0 at the top-left to 1 at the bottom-right, to the texture coordinates of the image, which holds the fit and the transform of the background. The settings: the factor of the light, which holds the intensity and the exposure, 1 for a view of 8 bits, which keeps its light compressed, 1 for an image that the fit contains, whose texture coordinates outside the image show nothing, and 1 for an image of sRGB values that the sampler does not decode. The pixels: the size of the view and, in the fourth number, 1 for a view whose format holds no light below 0.
layout(binding=0) uniform sky3d_image_params {
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
};
layout(binding=0) uniform texture2D background_image;
layout(binding=0) uniform sampler background_sampler;

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_srgb

void main() {
    vec2 point = gl_FragCoord.xy / pixels.xy;

    // The image is read before the bars of a contained image discard their pixels, so its lookup keeps the slopes of its texture coordinates in every pixel.
    vec2 uv = vec2(dot(across.xyz, vec3(point, 1.0)), dot(down.xyz, vec3(point, 1.0)));
    vec4 texel = texture(sampler2D(background_image, background_sampler), uv);
    if (settings.z > 0.5 && (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))) {
        discard;
    }

    vec3 light = settings.w > 0.5 ? haylen_decode_srgb(texel.rgb) : texel.rgb;
    light *= settings.x;
    if (pixels.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }

    // The image draws premultiplied by its alpha over the clear color.
    frag_color = vec4(light * texel.a, texel.a);
}
@end

@fs sky3d_environment_fs
// The matrix that takes a point of the image of the view in clip space, whose depth it sets to the near plane, to the point of the world of a camera that stands at the origin and turns as the view turns, the scale and offset that take a pixel of the view to that point, the settings: the factor of the light, which holds the intensity of the background and the exposure, 1 for a view of 8 bits, which keeps its light compressed, the mip level of the cube that gives the blur, and 1 for a view whose format holds no light below 0, and the cosine and the sine of the turn of the background around the up axis.
layout(binding=0) uniform sky3d_environment_params {
    mat4 to_world;
    vec4 place;
    vec4 settings;
    vec4 turn;
};
layout(binding=0) uniform textureCube environment_cube;
layout(binding=0) uniform sampler environment_sampler;

out vec4 frag_color;

@include_block haylen_gamut3d

void main() {
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    // The camera of the matrix stands at the origin, so the point on the near plane gives the direction of the pixel.
    vec4 near = to_world * vec4(point, 1.0, 1.0);
    vec3 direction = normalize(near.xyz / near.w);
    vec3 turned = vec3(turn.x * direction.x + turn.y * direction.z, direction.y, -turn.y * direction.x + turn.x * direction.z);
    vec3 light = textureLod(samplerCube(environment_cube, environment_sampler), turned, settings.z).rgb * settings.x;
    if (settings.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    frag_color = vec4(light, 1.0);
}
@end

@program sky3d_image sky3d_vs sky3d_image_fs
@program sky3d_environment sky3d_vs sky3d_environment_fs
